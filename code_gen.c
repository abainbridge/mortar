// Own header
#include "code_gen.h"

// This project's headers
#include "assembler.h"
#include "common.h"
#include "lexical_scope.h"
#include "parser.h"
#include "runner.h"
#include "stack_frame.h"
#include "types.h"

// Standard headers
#include <stdio.h>


// Expression evaluation is done in the most brain-dead way possible. The
// result is ultimately always written to rax. Unary operations read input 
// from rax. Binary operations read inputs from rax and rcx.
//
// Code gen for array subscripts puts the address of the item in rdx.
//
// Everything is promoted to u64 before use in the expression evaluation.


// We need to keep track of the number of bytes we've allocated on the stack
// because the stack pointer needs to be 16 byte aligned.
static unsigned g_stack_num_bytes;

static void gen_node(ast_node_t *node);
static type_info_t *gen_get_array_subscript_addr(ast_node_t *node);


// *********************************************
// Helper functions
// *********************************************

static void gen_push_reg(asm_reg_t reg) {
    asm_emit_push_reg(reg);
    g_stack_num_bytes += 8;
}

static void gen_pop_reg(asm_reg_t reg) {
    asm_emit_pop_reg(reg);
    g_stack_num_bytes -= 8;
}

static void gen_func_call_helper(u64 func_addr) {
    unsigned stack_padding_needed = (8 - g_stack_num_bytes) & 15;
#ifdef _WIN32
    stack_padding_needed += 32;
#endif

    // Move the stack pointer to give required alignment and shadow space (on Windows).
    if (stack_padding_needed)
        asm_emit_stack_alloc(stack_padding_needed);

    // Put address of func to call in rax
    asm_emit_mov_imm_64(REG_RAX, func_addr);

    // call rax
    asm_emit_call_rax();

    // Deallocate the stack shadow space
    if (stack_padding_needed) {
        asm_emit_stack_dealloc(stack_padding_needed);
    }
}

static void gen_function_call_member_expr(ast_node_t *fc) {
    ast_node_t *me = fc->member_expr.target;
    ASSERT(me->member_expr.target->type == NODE_IDENTIFIER);
    strview_t target_name = me->member_expr.target->identifier.name;
    type_info_t *target_type = lscope_get_variable(&target_name);
    ASSERT(target_type->is_array);

    if (strview_cmp_cstr(&me->member_expr.member_name, "append")) {
        ASSERT(fc->func_call.parameters.num_items == 1);

        // Call darray_append(darray_struct, fc->parameters[0])
        // darray_struct goes in param reg 0
        // result of parameter eval needs to be copied to the stack, then we
        //   pass its address in param reg 1
        // size of item we're appending goes in param reg 2

        // First eval the param expression
        gen_node(fc->func_call.parameters.data[0]);

        // Before we push the param to the stack, put the address of the darray
        // in param reg 0. If we do it after the push, we'll calculate the
        // address wrong.
        unsigned darray_offset = sframe_get_variable_offset(&target_name);
        asm_emit_lea(g_assembler.param_regs[0], REG_RBP, -(darray_offset + sizeof(darray_t)));

        // Now put the param on the stack and get its address in param reg 1
        gen_push_reg(REG_RAX);
        asm_emit_mov_reg_reg(g_assembler.param_regs[1], REG_RSP);

        // Put size of item in param reg 2.
        asm_emit_mov_imm_64(g_assembler.param_regs[2], target_type->num_bytes);

        gen_func_call_helper((u64)darray_append);

        gen_pop_reg(REG_RAX);
    }
}


// *********************************************
// Main generation functions - one per node type
// *********************************************

static void gen_assignment(ast_node_t *node) {
    // Evaluate RHS into rax.
    ast_node_t *right = node->assignment.right;
    gen_node(right);

    ast_node_t *left = node->assignment.left;
    if (left->type == NODE_IDENTIFIER) {
        // Get address of LHS.
        unsigned offset = sframe_get_variable_offset(&left->identifier.name);

        // Get type of LHS.
        type_info_t *type = lscope_get_variable(&left->identifier.name);
        ASSERT(type);

        // Copy RAX to that address on the stack.
        asm_emit_mov_reg_to_stack(REG_RAX, offset, type->num_bytes);
    }
    else if (left->type == NODE_ARRAY_SUBSCRIPT) {
        gen_push_reg(REG_RAX);

        // Get array base in param reg 0 and index in param reg 1.
        type_info_t *type = gen_get_array_subscript_addr(left);

        gen_pop_reg(REG_RAX);

        // Store rax in the array item.
        asm_emit_indexed_store(REG_RAX, g_assembler.param_regs[0],
            g_assembler.param_regs[1], type->num_bytes);
    }
    else {
        ABORT("LHS of assignment must be either an identifier or an array subscript.");
    }
}

static void gen_binary_op(ast_node_t *node) {
    gen_node(node->binary_op.left);
    asm_emit_mov_reg_reg(g_assembler.param_regs[0], REG_RAX);
    gen_node(node->binary_op.right);

    switch (node->binary_op.op) {
    case TOKEN_PLUS:
        asm_emit_arithmetic(REG_RAX, g_assembler.param_regs[0], node->binary_op.op);
        break;
    default:
        ABORT("Unknown binary op.");
    }
}

// This function is only used to read from an identifier.
static void gen_identifier(ast_node_t *node) {
    type_info_t *type = lscope_get_variable(&node->identifier.name);
    ASSERT(type);
    unsigned offset = sframe_get_variable_offset(&node->identifier.name);
    asm_emit_mov_stack_to_reg(REG_RAX, offset, type->num_bytes);
}

static void gen_compare(ast_node_t *node) {
    gen_node(node->compare_op.left);
    asm_emit_mov_reg_reg(g_assembler.param_regs[0], REG_RAX);
    gen_node(node->compare_op.right);
    asm_emit_arithmetic(REG_RAX, g_assembler.param_regs[0], TOKEN_MINUS);
}

static void gen_block(ast_node_t *node) {
    for (unsigned i = 0; i < node->block.statements.num_items; i++) {
        gen_node(node->block.statements.data[i]);
    }
}

static void gen_string_literal(ast_node_t *node) {
    // Put string_addr in rax
    asm_emit_mov_imm_64(REG_RAX, (u64)"Hello");// node->string_literal.val.data);
}

static void gen_function_call(ast_node_t *node) {
    ASSERT(node->type == NODE_FUNCTION_CALL);

    // Visit each child node. Each visit will result in an integer/pointer on the stack.
    ASSERT(node->func_call.parameters.num_items <= 4);
    for (unsigned i = 0; i < node->func_call.parameters.num_items; i++) {
        gen_node(node->func_call.parameters.data[i]);
        // todo
        // Get parameters from the stack and into registers RCX, RDX, R8, R9.
        asm_reg_t dst_reg = g_assembler.param_regs[i];
        asm_emit_mov_reg_reg(dst_reg, REG_RAX);
    }

    switch (node->func_call.callee->type) {
    case NODE_IDENTIFIER:
        gen_func_call_helper((u64)puts);
        break;
    case NODE_MEMBER_EXPR:
        gen_function_call_member_expr(node);
        break;
    default:
        ABORT("Bad callee type");
    }
}

static void gen_variable_declaration(ast_node_t *node) {
    unsigned num_bytes;
    if (node->var_decl.type_info.is_array)
        num_bytes = sizeof(darray_t);
    else
        num_bytes = node->var_decl.type_info.num_bytes;

    unsigned offset = sframe_add_variable(&node->var_decl.identifier_name, num_bytes);
    asm_emit_zero_stack_range(offset, num_bytes);
}

static void gen_while_loop(ast_node_t *node) {
    unsigned start_of_condition = g_assembler.binary_size;

    gen_node(node->while_loop.condition_expr);

    // Expression eval will leave result in RAX, so we need to test if RAX is zero.
    asm_emit_test_reg_is_zero(REG_RAX);

    unsigned jeq_end_offset = g_assembler.binary_size;
    asm_emit_je(0);

    gen_block(node->while_loop.block);

    asm_emit_jmp_imm(start_of_condition);

    asm_patch_je(jeq_end_offset, g_assembler.binary_size);
}

// Gets array base address in param reg 0 and index in param reg 1.
static type_info_t *gen_get_array_subscript_addr(ast_node_t *node) {
    ast_node_t *target = node->array_subscript.target;
    ASSERT(target->type == NODE_IDENTIFIER);
    type_info_t *target_type = lscope_get_variable(&target->identifier.name);
    ASSERT(target_type->is_array);
    unsigned target_stack_offset = sframe_get_variable_offset(&target->identifier.name);

    // Get the index we're targeting into param reg 1.
    gen_node(node->array_subscript.index_expr);
    asm_emit_mov_reg_reg(g_assembler.param_regs[1], REG_RAX);

    // Bounds checking
    asm_emit_cmp_reg_stack_value(g_assembler.param_regs[1], target_stack_offset + 8);
    asm_emit_jae_imm(g_assembler.out_of_bounds_thunk_offset);

    // Get the array's data pointer into rcx.
    asm_emit_mov_stack_to_reg(g_assembler.param_regs[0], target_stack_offset + 8, sizeof(u64));

    return target_type;
}

static void gen_array_subscript_read(ast_node_t *node) {
    type_info_t *target_type = gen_get_array_subscript_addr(node);

    // Do rax = mem[param reg 0 + rax * num_bytes]
    asm_emit_indexed_load(REG_RAX, g_assembler.param_regs[0], REG_RAX, target_type->num_bytes);
}

static void gen_node(ast_node_t *node) {
    switch (node->type) {
    case NODE_NUMBER:
        asm_emit_mov_imm_64(REG_RAX, node->number.int_value);
        break;
    case NODE_IDENTIFIER:
        gen_identifier(node);
        break;
    case NODE_ASSIGNMENT:
        gen_assignment(node);
        break;
    case NODE_BINARY_OP:
        gen_binary_op(node);
        break;
    case NODE_COMPARE:
        gen_compare(node);
        break;
    case NODE_BLOCK:
        gen_block(node);
        break;
    case NODE_STRING_LITERAL:
        gen_string_literal(node);
        break;
    case NODE_FUNCTION_CALL:
        gen_function_call(node);
        break;
    case NODE_VARIABLE_DECLARATION:
        gen_variable_declaration(node);
        break;
    case NODE_WHILE:
        gen_while_loop(node);
        break;
    case NODE_EMPTY:
        break;
    case NODE_ARRAY_SUBSCRIPT:
        gen_array_subscript_read(node);
        break;
    default:
        ABORT("gen_node() unknown type");
    }
}

void code_gen(ast_node_t *ast) {
    asm_init();
    sframe_init();

    // First output the bounds check failure thunk. The bounds check failure 
    // handling routine is implemented in runner_asm.asm. As a result, it is
    // put at an address (by the linker/loader) that is typically a long way
    // from the JIT generated code. This is a problem because it might be too
    // far away to be representable in a 32-bit immediate. x64 doesn't support
    // jumps to a 64-bit immediate. So, we put a long jump to the bounds check
    // fail handler at the start of the JIT code and then make the JIT code
    // jump there instead.
    g_assembler.out_of_bounds_thunk_offset = g_assembler.binary_size;
    asm_emit_mov_imm_64(REG_RAX, (u64)runner_handle_bounds_check_fail);
    asm_emit_jmp_rax();

    // Generate code from the AST. This will appear directly after the above
    // thunk in memory.
    g_assembler.entry_point = g_assembler.all_the_code + g_assembler.binary_size;
    unsigned entry_point_offset = g_assembler.binary_size;
    asm_emit_func_entry();
    gen_node(ast);
    asm_patch_func_entry(entry_point_offset, sframe_get_size());
    asm_emit_func_exit();
}
