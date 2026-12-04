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
#else
    g_assembler.param_regs[0] = REG_RDI;
    g_assembler.param_regs[1] = REG_RSI;
    g_assembler.param_regs[2] = REG_RDX;
#endif
}

static void emit_bytes(void *bytes, unsigned num_bytes) {
    u8 *o = g_assembler.all_the_code + g_assembler.binary_size;
    memcpy(o, bytes, num_bytes);
    g_assembler.binary_size += num_bytes;
}

void asm_emit_func_entry(void) {
    u8 c[] = {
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
    ASSERT(src_reg < REG_R8);
    i64 relative_addr = -(i64)stack_offset - (i64)num_bytes;
    if (!fits_in_s8(relative_addr))
        ABORT("Only 8-bit stack offsets are supported.");

    switch (num_bytes) {
    case 8:
        // eg mov qword ptr [rbp + stack_offset], src_reg
        emit_bytes((u8[]){ 0x48, 0x89, 0x45 + (src_reg << 3), (i8)relative_addr }, 4);
        break;
    case 1:
        // eg mov byte ptr [rbp + stack_offset], al
        emit_bytes((u8[]){ 0x88, 0x45 + (src_reg << 3), (i8)relative_addr }, 3);
        break;
    default:
        ABORT("Unsupported reg width.");
    }
}

void asm_emit_mov_stack_to_reg(asm_reg_t dst_reg, unsigned stack_offset, unsigned num_bytes) {
    ASSERT(dst_reg < REG_R8);
    i64 relative_addr = -(i64)stack_offset - (i64)num_bytes;
    if (!fits_in_s8(relative_addr))
        ABORT("Only 8-bit stack offsets are supported.");

    switch (num_bytes) {
    case 8:
        // eg mov rax, qword ptr [rbp + relative_addr]
        emit_bytes((u8[]){ 0x48, 0x8b, 0x45 + (dst_reg << 3), (i8)relative_addr }, 4);
        break;
    case 1:
        // eg mov al, byte ptr [rbp + relative_addr]
        emit_bytes((u8[]){ 0xf, 0xb6, 0x45 + (dst_reg << 3), (i8)relative_addr }, 4);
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
    ASSERT(reg < REG_R8);
    u8 c[1] = { 0x50 + reg };
    emit_bytes(c, 1);
}

void asm_emit_pop_reg(asm_reg_t reg) {
    ASSERT(reg < REG_R8);
    u8 c[1] = { 0x58 + reg };
    emit_bytes(c, 1);
}

void asm_emit_mov_reg_reg(asm_reg_t dst_reg, asm_reg_t src_reg) {
    ASSERT(dst_reg < REG_R8);
    ASSERT(src_reg < REG_R8);
    u8 c[3] = { 0x48, 0x89 };
    c[2] = 0xc0 | (src_reg << 3) | dst_reg; // 0xc0 = ModR/M byte: register-direct mode
    emit_bytes(c, 3);
}

void asm_emit_mov_imm_64(asm_reg_t dst_reg, u64 val) {
    // todo: optimized versions for immediate that fits in 8 bits, etc.

    u8 c[2];
    if (dst_reg < REG_R8)
        c[0] = 0x48;
    else
        c[0] = 0x49;
    c[1] = 0xb8 + (dst_reg & 7);

    emit_bytes(c, 2);
    emit_bytes(&val, 8);
}

// Useful for a = b[c]
void asm_emit_indexed_load(asm_reg_t dst_reg, asm_reg_t base_reg, asm_reg_t idx_reg, unsigned num_bytes) {
    ASSERT(dst_reg < REG_R8);
    ASSERT(base_reg < REG_R8);
    ASSERT(idx_reg < REG_R8);

    if (num_bytes == 1) {
        // eg movzx eax, byte ptr [rcx + rdx]
        u8 c[4] = {
            0x0f, 0xb6, // Move 8-bit mem to 64-bit reg with zero extension
            0x04,       // ModR/M Byte. 00 (Memory addressing with no displacement), 000 (src reg), 100 (SIB byte follows)
            0x00        // SIB byte. 00 (scale=1), 000 (index reg), 000 (base reg)
        };

        c[2] |= dst_reg << 3;
        c[3] |= (idx_reg << 3) | base_reg;
        emit_bytes(c, 4);
    }
    else {
        ASSERT(num_bytes == 8);
        // eg mov rax, qword ptr [rcx + rdx]
        u8 c[4] = {
            0x48,   // 64-bit operands
            0x8b,   // mov opcode
            0x04,   // ModR/M Byte. 00 (Memory addressing with no displacement), 000 (src reg), 100 (SIB byte follows)
            0xc0    // SIB byte. 11 (scale=8), 000 (index reg), 000 (base reg)
        };

        c[2] |= dst_reg << 3;
        c[3] |= (idx_reg << 3) | base_reg;
        emit_bytes(c, 4);
    }
}

// Useful for a[b] = c
void asm_emit_indexed_store(asm_reg_t src_reg, asm_reg_t base_reg, asm_reg_t idx_reg, unsigned num_bytes) {
    ASSERT(src_reg < REG_R8);
    ASSERT(base_reg < REG_R8);
    ASSERT(idx_reg < REG_R8);

    if (num_bytes == 1) {
        // eg mov byte ptr[rcx + rax], al
        u8 c[3] = {
            0x88,   // Move 8-bit reg to 8-bit reg or mem
            0x04,   // ModR/M Byte. 00 (Memory addressing with no displacement), 000 (src reg), 100 (SIB byte follows)
            0x00    // SIB byte. 00 (scale=1), 000 (index reg), 000 (base reg)
        };

        c[1] |= src_reg << 3;
        c[2] |= (idx_reg << 3) | base_reg;
        emit_bytes(c, 3);
    }
    else {
        ASSERT(num_bytes == 8);

        // eg mov qword ptr[rcx + rax], rax
        u8 c[4] = {
            0x48,   // 64-bit operands
            0x89,   // opcode
            0x04,   // ModR/M Byte. 00 (Memory addressing with no displacement), 000 (src reg), 100 (SIB byte follows)
            0xc0    // SIB byte. 11 (scale=8), 000 (index reg), 000 (base reg)
        };

        c[2] |= src_reg << 3;
        c[3] |= (idx_reg << 3) | base_reg;
        emit_bytes(c, 4);
    }
}

void asm_emit_call_rax(void) {
    u8 c[] = { 0xff, 0xd0 };
    emit_bytes(c, 2);
}

void asm_emit_ret(void) {
    u8 c[] = { 0xc3 };
    emit_bytes(c, 1);
}

void asm_emit_cmp_reg_reg(asm_reg_t lhs_reg, asm_reg_t rhs_reg) {
    ASSERT(lhs_reg < REG_R8);
    ASSERT(rhs_reg < REG_R8);
    u8 c[3] = { 0x48, 0x39, 0xc0 };
    c[2] |= (lhs_reg << 3) | rhs_reg;
    emit_bytes(c, 3);
}

void asm_emit_cmp_reg_stack_value(asm_reg_t reg, unsigned stack_offset) {
    ASSERT(reg < REG_R8);
    if (!fits_in_s8(stack_offset))
        ABORT("Relative offset too big.");
    u8 c[5] = {
        0x48, // 64-bit operand
        0x3b // CMP r64, r/m64
    };
    c[2] = 0x44 | (reg << 3); // ModR/M byte: mod=01 (displacement), reg=reg, r/m=SIB
    c[3] = 0x24; // SIB byte: scale=0, index=none, base=rsp
    c[4] = stack_offset;
    emit_bytes(c, 5);
}

void asm_emit_test_reg_is_zero(asm_reg_t reg) {
    ASSERT(reg < REG_R8);
    // We use "test reg, reg" rather than "cmp reg, 0" because it is 1 byte shorter.
    u8 c[3] = { 0x48, 0x85, 0xc0 };
    c[2] |= (reg << 3) | reg;
    emit_bytes(c, 3);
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
    ASSERT(dst_reg < REG_R8);
    ASSERT(src_reg < REG_R8);
    u8 c[3] = { 0x48 };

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

    c[2] = 0xc0 | // Mod = 11
        (src_reg << 3) |
        dst_reg;
    emit_bytes(c, 3);
}

void asm_emit_lea(asm_reg_t dst_reg, asm_reg_t src_reg, u8 displacement) {
    // Example: lea rdx, [rsp+54h]
    //
    // Byte(Hex)  Field Name      Description
    // 48         REX.W Prefix    Sets 64 - bit operand size(REX.W = 1).
    // 8D         Opcode          Specifies the LEA instruction.
    // 54         ModR / M        Mod = 01 (8 - bit displacement follows), Reg = 010 (rdx), R / M = 100 (Use SIB byte).
    // 24         SIB             Scale = 00 (\D71), Index = 100 (None), Base = 100 (rsp).
    // 54         Displacement    8 - bit immediate value for + 0x54 (84 decimal).
    u8 c[5] = { 0x48, 0x8d };
    c[2] = 0x40 + (dst_reg << 3) + 4;
    c[3] = 0x20 + src_reg;
    c[4] = displacement;
    emit_bytes(c, 5);
}
