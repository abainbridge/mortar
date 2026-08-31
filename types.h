#pragma once

#include "hash_table.h"

typedef struct _type_info_t {
    unsigned num_bytes;
    bool is_array; // If true, num_bytes is the size of an item in the array.
} type_info_t;

void types_init(void);
type_info_t *types_get_obj_type(strview_t *type_name);
