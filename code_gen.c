// Own header
#include "code_gen.h"

// This project's headers
#include "assembler.h"
#include "common.h"
#include "mortar_standard_library.h"
#include "parser.h"
#include "runner.h"
#include "stack_frame.h"
#include "types.h"

// Standard headers
#include <stddef.h>
#include <stdio.h>


// Expression evaluation writes its result to RAX. Binary operations save the
// left operand on the stack and restore it to R10 after evaluating the right.
//
// Array subscripts use R10 for the data pointer and R11 for the index.
//
// Everything is promoted to u64 before use in the expression evaluation.


// We need to keep track of the number of bytes we've allocated on the stack
// because the stack pointer needs to be 16 byte aligned.
static unsigned g_stack_num_bytes;

static void gen_node(ast_node_t *node);
static type_info_t const *gen_get_array_subscript_addr(ast_node_t *node);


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
    unsigned stack_padding_needed = -g_stack_num_bytes & 15;
#ifdef _WIN32
    stack_padding_needed += 32;
#else
    // The System V ABI uses AL for the number of vector registers in variadic calls.
	// TODO: Only emit this if the call is variadic.
    asm_emit_mov_imm_64(REG_RAX, 0);
#endif

    // Move the stack pointer to give required alignment and shadow space (on Windows).
    if (stack_padding_needed)
        asm_emit_stack_alloc(stack_padding_needed);

    asm_emit_mov_imm_64(REG_R11, func_addr);
    asm_emit_call_reg(REG_R11);

    // Deallocate the stack shadow space
    if (stack_padding_needed) {
        asm_emit_stack_dealloc(stack_padding_needed);
    }
}

static void gen_function_call_member_expr(ast_node_t *fc) {
    ast_node_t *me = fc->member_expr.target;
    ASSERT(me->member_expr.target->node_type == NODE_IDENTIFIER);
    strview_t target_name = me->member_expr.target->token.text;
    sframe_item_t *target = sframe_get_variable(&target_name);
    type_info_t const *array_element_type = target->type_info->array_element_type;
    ASSERT(array_element_type);

    if (strview_cmp_cstr(&me->token.text, "append")) {
        ASSERT(fc->func_call.parameters.num_items == 1);
        // Call darray_append(darray_struct, fc->parameters[0], array_element_type->num_bytes)
        // darray_struct goes in param reg 0
        // result of parameter eval needs to be copied to the stack, then we
        //   pass its address in param reg 1
        // size of item we're appending goes in param reg 2

        // Put the address of the darray we're appending to in param reg 0.
        asm_emit_lea(g_assembler.param_regs[0], REG_RBP,
            -(target->offset + target->type_info->num_bytes));

        // Eval the param expression
        gen_node(fc->func_call.parameters.data[0]);

        if (!array_element_type->array_element_type) {
            // Put the param on the stack and get its address in param reg 1
            gen_push_reg(REG_RAX);
            asm_emit_mov_reg_reg(g_assembler.param_regs[1], REG_RSP);

            // Put size of item in param reg 2.
            asm_emit_mov_imm_64(g_assembler.param_regs[2], array_element_type->num_bytes);

            gen_func_call_helper((u64)darray_append);

            gen_pop_reg(REG_RAX);
        }
        else {
            // The thing we're appending is itself a darray, so eval'ing the
            // param expression will have returned a pointer to it. This means
            // we don't need to convert it into a pointer like we do for scalar
            // params.
            asm_emit_mov_reg_reg(g_assembler.param_regs[1], REG_RAX);

            // Put size of item in param reg 2.
            asm_emit_mov_imm_64(g_assembler.param_regs[2], array_element_type->num_bytes);

            gen_func_call_helper((u64)darray_append);

            // TODO: We just added a pointer-to-an-object to our darray. If that object
            // goes out of scope and gets deleted, we'll have a pointer to freed memory.
            // We need to clone the object and point to the clone.
        }
    }
}


// *********************************************
// Main generation functions - one per node type
// *********************************************

static void gen_assignment(ast_node_t *node) {
    ASSERT(node->node_type == NODE_ASSIGNMENT);

    // Evaluate RHS into rax.
    gen_node(node->assignment.right);

    ast_node_t *left = node->assignment.left;
    if (left->node_type == NODE_IDENTIFIER) {
        // Get address of LHS.
        sframe_item_t *l_var = sframe_get_variable(&left->token.text);

        if (l_var->type_info->array_element_type) {
            // Emit code to call darray_set().

            // param 0: darray_t *arr
            asm_emit_lea(g_assembler.param_regs[0], REG_RBP,
                -(i64)l_var->offset - l_var->type_info->num_bytes);

            // Param 1: void *items. RAX is a pointer to a strview_t. The first
            // field is the pointer we need to load.
            asm_emit_load_from_base_plus_offset(g_assembler.param_regs[1], REG_RAX, 0, sizeof(void*));

            // Param 2: unsigned num_items - from the second field of strview_t
            asm_emit_load_from_base_plus_offset(g_assembler.param_regs[2], REG_RAX,
                offsetof(darray_t, num_items), sizeof(unsigned));

            // Param 3: unsigned item_num_bytes
            asm_emit_mov_imm_64(g_assembler.param_regs[3], l_var->type_info->array_element_type->num_bytes);

            gen_func_call_helper((u64)darray_set);
        }
        else {
            // Copy RAX to that address on the stack.
            asm_emit_mov_reg_to_stack(REG_RAX, l_var->offset, l_var->type_info->num_bytes);
        }
    }
    else if (left->node_type == NODE_ARRAY_SUBSCRIPT) {
        gen_push_reg(REG_RAX);

        // Get the array data pointer in R10 and the index in R11.
        type_info_t const *array_element_type = gen_get_array_subscript_addr(left);

        gen_pop_reg(REG_RAX);

        // Store rax in the array item.
        asm_emit_indexed_store(REG_RAX, REG_R10, REG_R11, array_element_type->num_bytes);
    }
    else {
        ABORT("LHS of assignment must be either an identifier or an array subscript.");
    }
}

static void gen_binary_op(ast_node_t *node) {
    gen_node(node->binary_op.left);
    gen_push_reg(REG_RAX);
    gen_node(node->binary_op.right);
    gen_pop_reg(REG_R10);

    switch (node->token.tok_type) {
    case TOKEN_PLUS:
        asm_emit_arithmetic(REG_RAX, REG_R10, node->token.tok_type);
        break;
    default:
        ABORT("Unknown binary op.");
    }
}

// This function is only used to read from an identifier.
static void gen_identifier(ast_node_t *node) {
    sframe_item_t *var = sframe_get_variable(&node->token.text);
    int displacement = -(int)var->offset - (int)var->type_info->num_bytes;
    if (var->type_info->array_element_type)
        asm_emit_lea(REG_RAX, REG_RBP, displacement);
    else
        asm_emit_load_from_base_plus_offset(REG_RAX, REG_RBP, displacement, var->type_info->num_bytes);
}

static void gen_compare(ast_node_t *node) {
    gen_node(node->compare_op.left);
    gen_push_reg(REG_RAX);
    gen_node(node->compare_op.right);
    gen_pop_reg(REG_R10);
    asm_emit_arithmetic(REG_R10, REG_RAX, TOKEN_MINUS);
    asm_emit_set(node->token.text);
}

static void gen_block(ast_node_t *node) {
    for (unsigned i = 0; i < node->block.statements.num_items; i++) {
        gen_node(node->block.statements.data[i]);
    }
}

static void gen_string_literal(ast_node_t *node) {
    asm_emit_mov_imm_64(REG_RAX, (u64)&node->token.text);
}

static void gen_function_call(ast_node_t *node) {
    ASSERT(node->node_type == NODE_FUNCTION_CALL);

    switch (node->func_call.callee->node_type) {
    case NODE_IDENTIFIER: {
        unsigned num_args = node->func_call.parameters.num_items;
        ASSERT(num_args <= 4);
        // A call in an argument expression can overwrite argument registers,
		// so we push the the eval results to the stack.
        for (unsigned i = 0; i < num_args; i++) {
            gen_node(node->func_call.parameters.data[i]);
            gen_push_reg(REG_RAX);
        }
        for (unsigned i = num_args; i > 0; i--)
            gen_pop_reg(g_assembler.param_regs[i - 1]);

        u64 func_addr = msl_get_func_addr(&node->func_call.callee->token.text);
        if (!func_addr)
            ABORT("Unknown function.");
        gen_func_call_helper(func_addr);
        break;
    }
    case NODE_MEMBER_EXPR:
        gen_function_call_member_expr(node);
        break;
    default:
        ABORT("Bad callee type");
    }
}

static void gen_variable_declaration(ast_node_t *node) {
    unsigned num_bytes = node->var_decl.type_info->num_bytes;

    unsigned offset = sframe_add_variable(&node->token.text, node->var_decl.type_info);
    if (!node->var_decl.assignment || node->var_decl.type_info->array_element_type)
        asm_emit_zero_stack_range(offset, num_bytes);
    if (node->var_decl.assignment) {
        gen_node(node->var_decl.assignment);
    }
}

static void gen_while_loop(ast_node_t *node) {
    unsigned start_of_condition = g_assembler.binary_size;

    gen_node(node->while_loop.condition_expr);

    // Expression eval will leave result in RAX, so we need to test if RAX is zero.
    asm_emit_test_reg_is_zero(REG_RAX);

    unsigned jeq_end_offset = g_assembler.binary_size;
    asm_emit_jump(ASM_JUMP_EQUAL, 0);

    gen_block(node->while_loop.block);

    asm_emit_jump(ASM_JUMP_ALWAYS, start_of_condition);

    asm_patch_je(jeq_end_offset, g_assembler.binary_size);
}

// Gets the array data pointer in R10 and the index in R11.
static type_info_t const *gen_get_array_subscript_addr(ast_node_t *node) {
    ast_node_t *target = node->array_subscript.target;
    ASSERT(target->node_type == NODE_IDENTIFIER);
    sframe_item_t *var = sframe_get_variable(&target->token.text);
    ASSERT(var->type_info->array_element_type);
    int array_displacement = -(int)var->offset - (int)var->type_info->num_bytes;

    gen_node(node->array_subscript.index_expr);
    asm_emit_mov_reg_reg(REG_R11, REG_RAX);

    // Read the count from its frame slot so expression pushes cannot move it.
    int count_displacement = array_displacement + (int)offsetof(darray_t, num_items);
    asm_emit_load_from_base_plus_offset(REG_R10, REG_RBP, count_displacement, sizeof(unsigned));
    // Use RAX for the subtraction and keep the original index in R11.
    asm_emit_arithmetic(REG_RAX, REG_R10, TOKEN_MINUS);
    asm_emit_jump(ASM_JUMP_ABOVE_OR_EQUAL, g_assembler.out_of_bounds_thunk_offset);

    asm_emit_load_from_base_plus_offset(REG_R10, REG_RBP, array_displacement, sizeof(void *));

    return var->type_info->array_element_type;
}

static void gen_array_subscript_read(ast_node_t *node) {
    type_info_t const *array_element_type = gen_get_array_subscript_addr(node);
    if (array_element_type->array_element_type) {
        // The element we're reading is itself an array. We always handle the
        // reading of an array object by returning a pointer to that array.
        // The value of that pointer is R10 + R11 * array_element_type->num_bytes.
        ASSERT(array_element_type->num_bytes == sizeof(darray_t));
        asm_emit_mov_imm_64(REG_RAX, array_element_type->num_bytes);
        asm_emit_arithmetic(REG_RAX, REG_R11, TOKEN_MULTIPLY);
        asm_emit_arithmetic(REG_RAX, REG_R10, TOKEN_PLUS);
    }
    else {
        asm_emit_indexed_load(REG_RAX, REG_R10, REG_R11, array_element_type->num_bytes);
    }
}

static void gen_node(ast_node_t *node) {
    switch (node->node_type) {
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
	unsigned sframe_size_aligned = (sframe_get_size() + 15) & ~15u;
    asm_patch_func_entry(entry_point_offset, sframe_size_aligned);
    asm_emit_func_exit();
}
