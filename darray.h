// Dynamic Array
//
// Automatically grows as more data is added by doubling when full.
//
// Initialize to all zeroes for an empty array.
//
// It uses a trick to know when the array is full without storing a max_items
// field - the data array is always sized to hold a maximum number of items
// that is a power of 2. eg, if there are 6 items in the array, the array will
// be sized to hold 8.

#pragma once

#include "common.h"


// This is the one built-in to the Mortar language. It is used called by the
// generated code.
typedef struct {
    char *data;         // The array. NULL if num_items is 0.
    unsigned num_items;
} darray_t;

void darray_set(darray_t *arr, void const *items, unsigned num_items, unsigned item_num_bytes);
darray_t darray_duplicate(darray_t *arr, unsigned item_num_bytes);
void darray_append(darray_t *arr, void const *item, unsigned item_num_bytes);
void darray_append_multiple(darray_t *arr, void const *items, unsigned num_items, unsigned item_num_bytes);
void darray_free(darray_t *arr);


// Horrible macro to define type safe wrappers.
// eg DARRAY_DEFINE(int_array, int) creates int_array_t type and
// wrapper functions prefixed with int_array_.
// The wrappers rely on matching darray_t's layout and on -fno-strict-aliasing
// in GCC builds.
#define DARRAY_DEFINE(name, T) \
    typedef T name##_item_t; \
    typedef struct { \
        name##_item_t *data; \
        unsigned num_items; \
    } name##_t; \
    \
    INLINE void name##_set(name##_t *arr, name##_item_t const *items, unsigned num_items) { \
        darray_set((darray_t *)arr, items, num_items, sizeof(*items)); \
    } \
    INLINE name##_t name##_duplicate(name##_t *arr) { \
        darray_t copy = darray_duplicate((darray_t *)arr, sizeof(*arr->data)); \
        name##_t result = { (name##_item_t *)copy.data, copy.num_items }; \
        return result; \
    } \
    INLINE void name##_append_multiple(name##_t *arr, name##_item_t const *items, unsigned num_items) { \
        darray_append_multiple((darray_t *)arr, items, num_items, sizeof(*items)); \
    } \
    INLINE void name##_append(name##_t *arr, name##_item_t item) { \
        darray_append((darray_t *)arr, &item, sizeof(item)); \
    } \
    INLINE void name##_free(name##_t *arr) { \
        darray_free((darray_t *)arr); \
    }
