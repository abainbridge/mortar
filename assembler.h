#pragma once

// This project's headers
#include "common.h"
#include "tokenizer.h"


typedef enum {
    REG_RAX,
    REG_RCX,
    REG_RDX,
    REG_RBX,
    REG_RSP,
    REG_RBP,
    REG_RSI,
    REG_RDI,

    REG_R8 = 8,
    REG_R9,
    REG_R10,
    REG_R11,
} asm_reg_t;


typedef struct {
    u8 *all_the_code;
    u32 out_of_bounds_thunk_offset; // Index into all_the_code
    u8 *entry_point;
    unsigned binary_size;
    u8 param_regs[4]; // Specifies which register is used for Nth function parameter in the current ABI.
} assembler_t;



extern assembler_t g_assembler;

void asm_init(void);

// Function entry/exit
void asm_emit_func_entry(void);
void asm_patch_func_entry(unsigned func_entry_offset, unsigned stack_frame_num_bytes);
void asm_emit_func_exit(void);

// Stack instructions
void asm_emit_stack_alloc(u8 num_bytes);
void asm_emit_stack_dealloc(u8 num_bytes);
void asm_emit_mov_reg_to_stack(asm_reg_t src_reg, unsigned stack_offset, unsigned num_bytes);
void asm_emit_mov_stack_to_reg(asm_reg_t dst_reg, unsigned stack_offset, unsigned num_bytes);
void asm_emit_zero_stack_range(unsigned stack_offset, unsigned num_bytes);
void asm_emit_push_reg(asm_reg_t reg);
void asm_emit_pop_reg(asm_reg_t reg);

// Non stack moves
void asm_emit_mov_reg_reg(asm_reg_t dst_reg, asm_reg_t src_reg);
void asm_emit_mov_imm_64(asm_reg_t dst_reg, u64 val);
void asm_emit_indexed_load(asm_reg_t dst_reg, asm_reg_t base_reg, asm_reg_t idx_reg, unsigned num_bytes);
void asm_emit_indexed_store(asm_reg_t src_reg, asm_reg_t base_reg, asm_reg_t idx_reg, unsigned num_bytes);
void asm_emit_mem_load(asm_reg_t dst_reg, asm_reg_t src_reg, unsigned num_bytes);
void asm_emit_load_from_base_plus_offset(asm_reg_t dst_reg, asm_reg_t src_reg, unsigned offset, unsigned num_bytes);

// Function calls
void asm_emit_call_reg(asm_reg_t reg);

// Comparisons
void asm_emit_test_reg_is_zero(asm_reg_t reg);
// Sets RAX to 0 or 1 using flags from lhs - rhs, with unsigned ordering.
void asm_emit_set(strview_t comparison);

// Jumps
void asm_emit_jmp_imm(unsigned target_offset);
void asm_emit_je(unsigned target_offset);
void asm_patch_je(unsigned offset_to_patch, unsigned target_offset);
void asm_emit_jae_imm(unsigned target_offset);
void asm_emit_jmp_rax(void);

// Arithmetic/logic
void asm_emit_arithmetic(asm_reg_t dst_reg, asm_reg_t src_reg, TokenType operation);
void asm_emit_lea(asm_reg_t dst_reg, asm_reg_t src_reg, u8 displacement);
