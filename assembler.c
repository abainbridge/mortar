// Own header
#include "assembler.h"

// This project's headers
#include "common.h"

// Platform headers
#ifndef _WIN32
#include <sys/mman.h>
#endif

// Standard headers
#include <limits.h>
#include <stdbool.h>
#include <string.h>


void *VirtualAlloc(void *address, size_t size, unsigned allocationType, unsigned protect);

enum {
    MEM_COMMIT = 0x1000,
    MEM_RESERVE = 0x2000,
    PAGE_EXECUTE_READWRITE = 0x40
};


assembler_t g_assembler;


static bool fits_in_s8(i64 val) {
    return (val <= INT8_MAX && val >= INT8_MIN);
}

static bool fits_in_s32(i64 val) {
    return (val <= INT32_MAX && val >= INT32_MIN);
}

void asm_init(void) {
    if (!g_assembler.all_the_code) {
        #ifdef _WIN32
            g_assembler.all_the_code = VirtualAlloc(NULL, 0x1000,
                MEM_COMMIT | MEM_RESERVE,
                PAGE_EXECUTE_READWRITE);
        #else
            g_assembler.all_the_code = mmap(NULL, 0x1000,
                PROT_READ | PROT_WRITE | PROT_EXEC,
                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        #endif
    }

    g_assembler.binary_size = 0;

#ifdef _WIN32
    g_assembler.param_regs[0] = REG_RCX;
    g_assembler.param_regs[1] = REG_RDX;
    g_assembler.param_regs[2] = REG_R8;
    g_assembler.param_regs[3] = REG_R9;
#else
    g_assembler.param_regs[0] = REG_RDI;
    g_assembler.param_regs[1] = REG_RSI;
    g_assembler.param_regs[2] = REG_RDX;
    g_assembler.param_regs[3] = REG_RCX;
#endif
}

static void emit_bytes(void *bytes, unsigned num_bytes) {
    u8 *o = g_assembler.all_the_code + g_assembler.binary_size;
    memcpy(o, bytes, num_bytes);
    g_assembler.binary_size += num_bytes;
}

void asm_emit_func_entry(void) {
    u8 c[11] = {
        0x55, // push rbp

        0x48, // move rbp,rsp
        0x89,
        0xe5,

        0x48, // sub rsp,????
        0x81,
        0xec

        // The next 4 bytes store the amount to subtract from rsp. We will leave
        // uninitialized. We will patch them with the correct value once the stack
        // frame size is known.
    };

    emit_bytes(c, 11);
}

void asm_patch_func_entry(unsigned start_of_code, unsigned stack_frame_num_bytes) {
    u32 *c = (u32 *)(g_assembler.all_the_code + start_of_code + 7);
    *c = stack_frame_num_bytes;
}

void asm_emit_func_exit(void) {
    u8 c[] = { 0xc9, 0xc3 }; // emit leave; ret
    emit_bytes(c, 2);
}

void asm_emit_stack_alloc(u8 num_bytes) {
    // Emit sub rsp, num_bytes
    u8 c[] = { 0x48, 0x83, 0xec, num_bytes };
    emit_bytes(c, 4);
}

void asm_emit_stack_dealloc(u8 num_bytes) {
    // Emit add rsp, 0x20
    u8 c[] = { 0x48, 0x83, 0xc4, num_bytes };
    emit_bytes(c, 4);
}

void asm_emit_mov_reg_to_stack(asm_reg_t src_reg, unsigned stack_offset, unsigned num_bytes) {
    if (num_bytes != 1 && num_bytes != 8)
        ABORT("Unsupported reg width.");

    i64 relative_addr = -(i64)stack_offset - (i64)num_bytes;
    if (!fits_in_s8(relative_addr))
        ABORT("Only 8-bit stack offsets are supported.");

    u8 disp8 = (u8)(i8)relative_addr;
    unsigned reg_code = src_reg & 0x7;
    u8 modrm = (u8)(0x45 + (reg_code << 3));
    bool is_ext = (src_reg >= REG_R8);

    if (num_bytes == 8) {
        u8 rex = is_ext ? 0x4c : 0x48; // REX.W=1, REX.R=is_ext
        emit_bytes((u8[]){ rex, 0x89, modrm, disp8 }, 4);
    } else { // num_bytes == 1
        u8 rex = is_ext ? 0x44 : 0x40; // REX.W=0, REX.R=is_ext (enables SPL/BPL/SIL/DIL)
        emit_bytes((u8[]){ rex, 0x88, modrm, disp8 }, 4);
    }
}

void asm_emit_mov_stack_to_reg(asm_reg_t dst_reg, unsigned stack_offset, unsigned num_bytes) {
    ASSERT((unsigned)dst_reg <= REG_R11);
    i64 relative_addr = -(i64)stack_offset - (i64)num_bytes;
    if (!fits_in_s8(relative_addr))
        ABORT("Only 8-bit stack offsets are supported.");

    u8 modrm = 0x45 | ((dst_reg & 7) << 3);
    switch (num_bytes) {
    case 8:
        // eg mov rax, qword ptr [rbp + relative_addr]
        emit_bytes((u8[]){ dst_reg >= REG_R8 ? 0x4c : 0x48, 0x8b, modrm, (i8)relative_addr }, 4);
        break;
    case 4:
        // A 32-bit MOV also clears the upper half of the destination.
        if (dst_reg >= REG_R8)
            emit_bytes((u8[]){ 0x44, 0x8b, modrm, (i8)relative_addr }, 4);
        else
            emit_bytes((u8[]){ 0x8b, modrm, (i8)relative_addr }, 3);
        break;
    case 1:
        // eg movzx eax, byte ptr [rbp + relative_addr]
        if (dst_reg >= REG_R8)
            emit_bytes((u8[]){ 0x44, 0x0f, 0xb6, modrm, (i8)relative_addr }, 5);
        else
            emit_bytes((u8[]){ 0x0f, 0xb6, modrm, (i8)relative_addr }, 4);
        break;
    default:
        ABORT("Unsupported reg width.");
    }
}

void asm_emit_zero_stack_range(unsigned stack_offset, unsigned num_bytes) {
    i64 relative_addr = -(i64)stack_offset - (i64)num_bytes;
    if (!fits_in_s8(relative_addr))
        ABORT("Only 8-bit stack offsets are supported.");

    switch (num_bytes) {
    case 1:
        // xor cl, cl
        emit_bytes((u8[]){ 0x30, 0xc9 }, 2);
        // mov byte ptr [rbp - stack_offset], cl
        emit_bytes((u8[]){ 0x88, 0x4d, (i8)relative_addr }, 3);
        break;
    case 8:
        // xor rcx, rcx
        emit_bytes((u8[]){ 0x48, 0x31, 0xc9 }, 3);
        // mov qword ptr [rbp - stack_offset], rcx
        emit_bytes((u8[]){ 0x48, 0x89, 0x4d, (i8)relative_addr }, 4);
        break;
    case 16:
        // pxor xmm0, xmm0
        emit_bytes((u8[]){ 0x66, 0x0f, 0xef, 0xc0 }, 4);
        // movdqu [rbp - stack_offset], xmm0
        emit_bytes((u8[]){ 0xf3, 0x0f, 0x7f, 0x45, (i8)relative_addr }, 5);
        break;
    default:
        ABORT("Size unsupported.");
    }
}

void asm_emit_push_reg(asm_reg_t reg) {
    ASSERT((unsigned)reg <= REG_R11);
    u8 c[] = { 0x41, 0x50 + (reg & 7) }; // REX.B prefix and PUSH opcode.
    if (reg >= REG_R8)
        emit_bytes(c, 2);
    else
        emit_bytes(c + 1, 1);
}

void asm_emit_pop_reg(asm_reg_t reg) {
    ASSERT((unsigned)reg <= REG_R11);
    u8 c[] = { 0x41, 0x58 + (reg & 7) }; // REX.B prefix and POP opcode.
    if (reg >= REG_R8)
        emit_bytes(c, 2);
    else
        emit_bytes(c + 1, 1);
}

void asm_emit_mov_reg_reg(asm_reg_t dst_reg, asm_reg_t src_reg) {
    ASSERT((unsigned)dst_reg <= REG_R11);
    ASSERT((unsigned)src_reg <= REG_R11);
    u8 c[3] = { 0x48, 0x89 };
    if (src_reg >= REG_R8)
        c[0] |= 0x04; // REX.R extends the ModR/M reg field.
    if (dst_reg >= REG_R8)
        c[0] |= 0x01; // REX.B extends the ModR/M r/m field.
    c[2] = 0xc0 | ((src_reg & 7) << 3) | (dst_reg & 7); // Register-direct ModR/M.
    emit_bytes(c, 3);
}

void asm_emit_mov_imm_64(asm_reg_t dst_reg, u64 val) {
    ASSERT((unsigned)dst_reg <= REG_R11);
    // todo: optimized versions for immediate that fits in 8 bits, etc.

    u8 c[] = { dst_reg >= REG_R8 ? 0x49 : 0x48, 0xb8 + (dst_reg & 7) };
    emit_bytes(c, 2);
    emit_bytes(&val, 8);
}

static void emit_indexed_mov(asm_reg_t reg, asm_reg_t base_reg, asm_reg_t idx_reg, unsigned num_bytes, bool is_load) {
    ASSERT((unsigned)reg <= REG_R11);
    ASSERT((unsigned)base_reg <= REG_R11);
    ASSERT((unsigned)idx_reg <= REG_R11 && idx_reg != REG_RSP);
    ASSERT(num_bytes == 1 || num_bytes == 8);

    u8 c[6];
    bool is_qword = (num_bytes == 8);
    bool needs_disp8 = (base_reg == REG_RBP); // RBP needs an explicit displacement in a SIB address.
    u8 rex = is_qword ? 0x48 : 0x40;
    if (reg >= REG_R8)
        rex |= 0x04; // REX.R extends the ModR/M reg field.
    if (idx_reg >= REG_R8)
        rex |= 0x02; // REX.X extends the SIB index.
    if (base_reg >= REG_R8)
        rex |= 0x01; // REX.B extends the SIB base.

    unsigned size = 0;
    bool needs_low_byte_rex = !is_load && !is_qword && reg >= REG_RSP; // Selects SPL/BPL/SIL/DIL for registers 4–7.
    if (rex != 0x40 || needs_low_byte_rex)
        c[size++] = rex;
    if (is_load) {
        if (!is_qword)
            c[size++] = 0x0f; // MOVZX to a 32-bit destination also clears its upper 32 bits.
        c[size++] = is_qword ? 0x8b : 0xb6;
    } else {
        c[size++] = is_qword ? 0x89 : 0x88;
    }
    c[size++] = (needs_disp8 ? 0x44 : 0x04) | ((reg & 7) << 3); // ModR/M selects SIB addressing.
    c[size++] = (is_qword ? 0xc0 : 0x00) | ((idx_reg & 7) << 3) | (base_reg & 7);
    if (needs_disp8)
        c[size++] = 0;
    emit_bytes(c, size);
}

// Useful for a = b[c]
void asm_emit_indexed_load(asm_reg_t dst_reg, asm_reg_t base_reg, asm_reg_t idx_reg, unsigned num_bytes) {
    emit_indexed_mov(dst_reg, base_reg, idx_reg, num_bytes, true);
}

// Useful for a[b] = c
void asm_emit_indexed_store(asm_reg_t src_reg, asm_reg_t base_reg, asm_reg_t idx_reg, unsigned num_bytes) {
    emit_indexed_mov(src_reg, base_reg, idx_reg, num_bytes, false);
}

void asm_emit_mem_load(asm_reg_t dst_reg, asm_reg_t src_reg, unsigned num_bytes) {
    ASSERT((unsigned)dst_reg <= REG_R11);
    ASSERT((unsigned)src_reg <= REG_R11);
    ASSERT(num_bytes == 1 || num_bytes == 4 || num_bytes == 8);

    u8 c[5];
    u8 rex = num_bytes == 8 ? 0x48 : 0x40;
    if (dst_reg >= REG_R8)
        rex |= 0x04; // REX.R extends the destination register.
    if (src_reg >= REG_R8)
        rex |= 0x01; // REX.B extends the base register.

    unsigned size = 0;
    if (rex != 0x40)
        c[size++] = rex;
    if (num_bytes == 1)
        c[size++] = 0x0f; // MOVZX into a 32-bit register zero-extends the byte.
    c[size++] = num_bytes == 1 ? 0xb6 : 0x8b;

    // RBP needs a zero disp8 because mod=00 with r/m=101 means RIP-relative.
    u8 mod = src_reg == REG_RBP ? 0x40 : 0x00;
    c[size++] = mod | ((dst_reg & 7) << 3) | (src_reg & 7);
    if (src_reg == REG_RSP)
        c[size++] = 0x24; // SIB with RSP as the base and no index.
    if (src_reg == REG_RBP)
        c[size++] = 0;
    emit_bytes(c, size);
}

void asm_emit_call_reg(asm_reg_t reg) {
    ASSERT((unsigned)reg <= REG_R11);
    u8 c[] = { 0x41, 0xff, 0xd0 | (reg & 7) };
    if (reg >= REG_R8)
        emit_bytes(c, 3);
    else
        emit_bytes(c + 1, 2);
}

void asm_emit_ret(void) {
    u8 c[] = { 0xc3 };
    emit_bytes(c, 1);
}

void asm_emit_cmp_reg_stack_value(asm_reg_t reg, unsigned stack_offset) {
    ASSERT((unsigned)reg <= REG_R11);
    if (!fits_in_s8(stack_offset))
        ABORT("Relative offset too big.");
    u8 c[5] = {
        reg >= REG_R8 ? 0x4c : 0x48, // REX.W with REX.R for an extended register
        0x3b // CMP r64, r/m64
    };
    c[2] = 0x44 | ((reg & 7) << 3); // ModR/M byte: mod=01 (displacement), reg=reg, r/m=SIB
    c[3] = 0x24; // SIB byte: scale=0, index=none, base=rsp
    c[4] = stack_offset;
    emit_bytes(c, 5);
}

void asm_emit_test_reg_is_zero(asm_reg_t reg) {
    ASSERT((unsigned)reg <= REG_R11);
    // We use "test reg, reg" rather than "cmp reg, 0" because it is 1 byte shorter.
    u8 reg_code = reg & 7;
    u8 c[3] = {
        reg >= REG_R8 ? 0x4d : 0x48, // REX.W with both REX.R and REX.B for an extended register
        0x85,
        0xc0 | (reg_code << 3) | reg_code
    };
    emit_bytes(c, 3);
}

void asm_emit_set(strview_t comparison) {
    static const struct {
        const char *text;
        u8 opcode;
    } conditions[] = {
        { "==", 0x94 }, // SETE
        { "!=", 0x95 }, // SETNE
        { "<",  0x92 }, // SETB
        { "<=", 0x96 }, // SETBE
        { ">",  0x97 }, // SETA
        { ">=", 0x93 }, // SETAE
    };

    for (unsigned i = 0; i < sizeof(conditions) / sizeof(conditions[0]); ++i) {
        if (strview_cmp_cstr(&comparison, conditions[i].text)) {
            u8 c[] = {
                0x0f, conditions[i].opcode, 0xc0, // SETcc AL
                0x0f, 0xb6, 0xc0                  // MOVZX EAX, AL also clears the upper half of RAX
            };
            emit_bytes(c, sizeof(c));
            return;
        }
    }

    ABORT("Unsupported comparison operation.");
}

void asm_emit_jmp_imm(unsigned target_offset) {
    int32_t rel_offset32; // VS2013 needs this to be here.
    i64 rel_offset = (i64)target_offset - (i64)g_assembler.binary_size - 5;
    if (!fits_in_s32(rel_offset))
        ABORT("Relative offset too big.");

    rel_offset32 = (int32_t)rel_offset;
    u8 c[] = { 0xe9 };
    emit_bytes(c, 1);
    emit_bytes(&rel_offset32, 4);
}

void asm_emit_je(unsigned target_offset) {
    int32_t rel_offset32; // VS2013 needs this to be here.
    i64 rel_offset = (i64)target_offset - (i64)g_assembler.binary_size - 6;
    if (!fits_in_s32(rel_offset))
        ABORT("Relative offset too big.");

    rel_offset32 = (int32_t)rel_offset;
    u8 c[] = { 0x0f, 0x84 };
    emit_bytes(c, 2);
    emit_bytes(&rel_offset32, 4);
}

void asm_patch_je(unsigned offset_to_patch, unsigned target_offset) {
    int32_t rel_offset32; // VS2013 needs this to be here.
    i64 rel_offset = (i64)target_offset - (i64)offset_to_patch - 6;
    u8 *c = g_assembler.all_the_code + offset_to_patch;
    if (!fits_in_s32(rel_offset))
        ABORT("Relative offset too big.");

    rel_offset32 = (int32_t)rel_offset;
    memcpy(&c[2], &rel_offset32, 4);
}

void asm_emit_jae_imm(unsigned target_offset) {
    int32_t rel_offset32; // VS2013 needs this to be here.
    i64 rel_offset = (i64)target_offset - (i64)g_assembler.binary_size - 6;
    if (!fits_in_s32(rel_offset))
        ABORT("Relative offset too big.");

    rel_offset32 = (int32_t)rel_offset;
    u8 c[] = { 0x0f, 0x83 };
    emit_bytes(c, 2);
    emit_bytes(&rel_offset32, 4);
}

void asm_emit_jmp_rax(void) {
    u8 c[2] = { 0xff, 0xe0 };
    emit_bytes(c, 2);
}

void asm_emit_arithmetic(asm_reg_t dst_reg, asm_reg_t src_reg, TokenType operation) {
    ASSERT((unsigned)dst_reg <= REG_R11);
    ASSERT((unsigned)src_reg <= REG_R11);

    if (operation == TOKEN_MULTIPLY) {
        // IMUL r64, r/m64 encodes the destination in the ModR/M reg field.
        u8 c[4] = { 0x48, 0x0f, 0xaf };
        if (dst_reg >= REG_R8)
            c[0] |= 0x04;
        if (src_reg >= REG_R8)
            c[0] |= 0x01;
        c[3] = 0xc0 | ((dst_reg & 7) << 3) | (src_reg & 7);
        emit_bytes(c, sizeof(c));
        return;
    }

    u8 c[3] = { 0x48 };
    if (src_reg >= REG_R8)
        c[0] |= 0x04; // REX.R extends the ModR/M reg field.
    if (dst_reg >= REG_R8)
        c[0] |= 0x01; // REX.B extends the ModR/M r/m field.

    switch (operation) {
    case TOKEN_PLUS:
        c[1] = 0x01; // ADD r/m64, r64
        break;
    case TOKEN_MINUS:
        c[1] = 0x29;
        break;
    default:
        ABORT("Unknown arithmetic operation.");
    }

    c[2] = 0xc0 | ((src_reg & 7) << 3) | (dst_reg & 7); // Register-direct ModR/M.
    emit_bytes(c, 3);
}

void asm_emit_lea(asm_reg_t dst_reg, asm_reg_t src_reg, u8 displacement) {
    ASSERT((unsigned)dst_reg <= REG_R11);
    ASSERT((unsigned)src_reg <= REG_R11);
    u8 c[5] = { 0x48, 0x8d };
    if (dst_reg >= REG_R8)
        c[0] |= 0x04; // REX.R extends the destination.
    if (src_reg >= REG_R8)
        c[0] |= 0x01; // REX.B extends the SIB base.
    c[2] = 0x44 | ((dst_reg & 7) << 3); // ModR/M selects a SIB byte and disp8.
    c[3] = 0x20 | (src_reg & 7); // SIB with no index register.
    c[4] = displacement;
    emit_bytes(c, 5);
}
