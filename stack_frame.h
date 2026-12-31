// This module records info about variables in a stack frame.
// TODO: support more than one stack frame!

#pragma once

#include "parser.h"
#include <stdbool.h>


typedef struct {
    strview_t *name;              // \ These two point
    type_info_t const *type_info; // / into an AST node
    unsigned offset;
} sframe_item_t;


void sframe_init(void);
unsigned sframe_add_variable(strview_t *name, type_info_t const *type);
sframe_item_t *sframe_get_variable(strview_t *name);
unsigned sframe_get_size(void);


// Scope blocks
//
// We don't need scope blocks at parse time. We need them at check-program time
// to check if variables are in scope. We also need them at code gen time to
// know when objects are going out of scope and therefore need to be freed.
//
// To check if a variable is in scope at check-program time, we need to know
// which set of scope blocks are active at any given point, so we maintain an
// array of scope blocks that grows and shrinks as we walk the AST.
//
// At code gen time, we don't need the array of scope blocks any more, so
// there's point in keeping the array up to date as we walk the AST. We only
// need to know what variables were declared in a NODE_BLOCK. So, we just store
// a pointer to the scope block in the NODE_BLOCK.

enum { SCOPE_BLOCKS_MAX_DEPTH = 8 };
extern ast_node_t *g_scope_blocks[SCOPE_BLOCKS_MAX_DEPTH];
extern int g_num_scope_blocks;

bool scope_block_add(ast_node_t *block_node);
void scope_block_remove(void);
ast_node_t *scope_block_find_item(strview_t const *name);
