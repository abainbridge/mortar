#pragma once

// A dynamic arrays
//
// Automatically grow as more data is added.

#include <stdlib.h>

typedef struct _ast_node_t ast_node_t;

// This one is used in the parser.
typedef struct {
    ast_node_t **data;    // The array. NULL if max_items is 0.
    unsigned num_items;   // Number of items currently stored
    unsigned max_items;
} ast_darray_t;


void ast_darray_append(ast_darray_t *arr, ast_node_t *element);
void ast_darray_free(ast_darray_t *arr);


// This is the one built-in to the Mortar language. It is used called by the
// generated code.
typedef struct {
    void *data;
    unsigned item_num_bytes;
    unsigned num_items;
} darray_t;

void darray_append(darray_t *arr, void *item);
