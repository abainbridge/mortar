#include "darray.h"

#include <stdlib.h>
#include <string.h>


static unsigned round_up_pow2(unsigned x) {
#ifdef _MSC_VER
    unsigned long index;
    if (x <= 1)
        return 1;

    _BitScanReverse(&index, x - 1);
    return 2u << index;
#else
    if (x <= 1)
        return 1;
    return 1u << (32 - __builtin_clz(x - 1));
#endif
}

void darray_set(darray_t *arr, void *items, unsigned num_items, unsigned item_num_bytes) {
    unsigned pow2 = round_up_pow2(num_items);
    arr->data = realloc(arr->data, pow2 * item_num_bytes);
    memcpy(arr->data, items, num_items * item_num_bytes);
    arr->num_items = num_items;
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

void darray_free(darray_t* arr) {
    free(arr->data);
    arr->data = NULL;
    arr->num_items = 0;
}


// *************************
// ast_node_t typed wrappers
// *************************

void ast_darray_append(ast_darray_t *arr, ast_node_t *item) {
    darray_append((darray_t *)arr, &item, sizeof(ast_node_t *));
}

void ast_darray_free(ast_darray_t* arr) {
    darray_free((darray_t *)arr);
}
