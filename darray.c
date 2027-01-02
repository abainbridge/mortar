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

darray_t darray_duplicate(darray_t *arr, unsigned item_num_bytes) {
    darray_t rv = { 0 };
    if (arr->num_items > 0)
        darray_append_multiple(&rv, arr->data, arr->num_items, item_num_bytes);
    return rv;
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
