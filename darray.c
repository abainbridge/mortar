#include "darray.h"

#include <stdlib.h>
#include <string.h>


static unsigned round_up_pow2(unsigned x) {
    if (x <= 1)
        return x;

#ifdef _MSC_VER
    unsigned long index;
    _BitScanReverse(&index, x - 1);
    return 2u << index;
#else
    return 1u << (32 - __builtin_clz(x - 1));
#endif
}

void darray_set(darray_t *arr, void const *items, unsigned num_items, unsigned item_num_bytes) {
    unsigned pow2 = round_up_pow2(num_items);
    arr->data = realloc(arr->data, pow2 * item_num_bytes);
    memcpy(arr->data, items, num_items * item_num_bytes);
    arr->num_items = num_items;
}

void darray_append(darray_t *arr, void const *item, unsigned item_num_bytes) {
    darray_append_multiple(arr, item, 1, item_num_bytes);
}

void darray_append_multiple(darray_t *arr, void const *items, unsigned num_items, unsigned item_num_bytes) {
    unsigned old_pow2 = round_up_pow2(arr->num_items);
    unsigned new_pow2 = round_up_pow2(arr->num_items + num_items);
    if (new_pow2 != old_pow2)
        arr->data = realloc(arr->data, new_pow2 * item_num_bytes);
    memcpy(arr->data + arr->num_items * item_num_bytes, items, num_items * item_num_bytes);
    arr->num_items += num_items;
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
    darray_append((darray_t *)arr, &item, sizeof(item));
}

void ast_darray_free(ast_darray_t* arr) {
    darray_free((darray_t *)arr);
}


// *************************
// string wrappers
// *************************

void string_set(string_t *s, char const *data, unsigned data_len) {
    darray_set((darray_t *)s, data, data_len, sizeof(data[0]));
}

void string_append_multiple(string_t *s, char const *data, unsigned data_len) {
    darray_append_multiple((darray_t *)s, data, data_len, sizeof(data[0]));
}

void string_free(string_t *s) { darray_free((darray_t *)s); }
