#include "darray.h"

#include <stdlib.h>
#include <string.h>


void ast_darray_append(ast_darray_t* arr, ast_node_t* element) {
    // Do we need to grow?
    if (arr->num_items == arr->max_items) {
        if (arr->max_items == 0) {
            arr->max_items = 2;
        }
        else {
            arr->max_items *= 2;
        }
        arr->data = realloc(arr->data, arr->max_items * sizeof(void*));
    }

    arr->data[arr->num_items] = element;
    arr->num_items++;
}

void ast_darray_free(ast_darray_t* arr) {
    free(arr->data);
    arr->data = NULL;
    arr->num_items = arr->max_items = 0;
}


void darray_append(darray_t *arr, void *item, unsigned item_num_bytes) {
    // Is num_items is a power of two?
    if ((arr->num_items & (arr->num_items - 1)) == 0) {
        // Yes. Therefore we need to grow.
        unsigned new_max_items = arr->num_items * 2;
        if (arr->num_items == 0)
            new_max_items = 1;
        arr->data = realloc(arr->data, new_max_items * item_num_bytes);
    }

    memcpy((char*)arr->data + arr->num_items * item_num_bytes, 
        item, 
        item_num_bytes);
    arr->num_items++;
}
