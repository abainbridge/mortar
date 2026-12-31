// Own header
#include "stack_frame.h"

// This project's headers
#include "common.h"
#include "darray.h"
#include "strview.h"
#include "types.h"


enum { MAX_SFRAME_ITEMS = 100 };


typedef struct {
    sframe_item_t items[MAX_SFRAME_ITEMS];
    unsigned num_items;
    unsigned current_offset;
} sframe_t;


static sframe_t g_sframe;


void sframe_init(void) {
    g_sframe.num_items = 0;
    g_sframe.current_offset = 0;
}

unsigned sframe_add_variable(strview_t *name, type_info_t const *type_info) {
    if (g_sframe.num_items >= MAX_SFRAME_ITEMS)
        FATAL_ERROR("Too many items in current stack frame. Limit is %d\n", MAX_SFRAME_ITEMS);

    unsigned alignment = 1;
    if (type_info->array_element_type)
        alignment = sizeof(void *);

    unsigned offset = (g_sframe.current_offset + alignment - 1) & ~(alignment - 1);
    g_sframe.items[g_sframe.num_items].name = name;
    g_sframe.items[g_sframe.num_items].type_info = type_info;
    g_sframe.items[g_sframe.num_items].offset = offset;
    g_sframe.num_items++;
    g_sframe.current_offset = offset + type_info->num_bytes;

    return offset;
}

sframe_item_t *sframe_get_variable(strview_t *name) {
    for (unsigned i = 0; i < g_sframe.num_items; i++) {
        if (strview_cmp(g_sframe.items[i].name, name)) {
            return &g_sframe.items[i];
        }
    }

    return NULL;
}

unsigned sframe_get_size(void) {
    return g_sframe.current_offset;
}


// ***********
// Scope block
// ***********

ast_node_t *g_scope_blocks[SCOPE_BLOCKS_MAX_DEPTH];
int g_num_scope_blocks;

bool scope_block_add(ast_node_t *block_node) {
    if (g_num_scope_blocks >= SCOPE_BLOCKS_MAX_DEPTH)
        return false;
    g_scope_blocks[g_num_scope_blocks] = block_node;
    g_num_scope_blocks++;
    return true;
}

void scope_block_remove(void) {
    ASSERT(g_num_scope_blocks > 0);
    g_num_scope_blocks--;
}

ast_node_t *scope_block_find_item(strview_t const *name) {
//     ASSERT(g_num_scope_blocks > 0);
//     for (int block_idx = g_num_scope_blocks - 1; block_idx >= 0; block_idx--) {
//         ast_darray_t *sb = &g_scope_blocks[block_idx];
//         for (int i = 0; i < sb->num_items; i++) {
//             if (strview_cmp(&sb->data[i]->token.text, name)) {
//                 return sb->data[i];
//             }
//         }
//     }

    return NULL;
}
