// This module implements something similar to C++'s std::string_view

#pragma once


#include "common.h"
#include <string.h>


// NOTE: This struct has the same content as darray_t so that we can treat it
// as a read-only darray_t. This allows us to avoid a alloc, copy and free for
// every string literal the compiler sees.
typedef struct _strview_t {
    char const *data;
    unsigned len;
} strview_t;


// Helpers for printing strview_t with printf. eg
//   printf("My string is: " SV_FMT "\n", SV_ARG(my_str))
// Assumes data is a valid pointer and len <= INT_MAX
#define SV_FMT "%.*s"
#define SV_ARG(sv) (int)(sv).len, (sv).data

// Create a streview_t from a string literal.
#define SV(s) ((strview_t){ (s), (unsigned)(sizeof(s "") - 1) })


INLINE strview_t strview_create(char const *data, size_t len) {
    return (strview_t){ data, len };
}

INLINE bool strview_cmp(strview_t const *a, strview_t const *b) {
    if (a->len != b->len)
        return false;
    return memcmp(a->data, b->data, a->len) == 0;
}

bool strview_cmp_cstr(strview_t const *a, char const *b);
bool strview_to_int(strview_t *sv, int *out_value);
