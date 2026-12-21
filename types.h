#pragma once

#include "common.h"

typedef struct _strview_t strview_t;


// Variable / expression type
typedef struct _type_info_t {
    unsigned num_bytes; // Storage size of a value of this type.
    struct _type_info_t const *element_type; // NULL for scalar types.
} type_info_t;

// Function type
typedef struct {
    type_info_t *params[4];
    type_info_t *return_type;
    u8 num_params;
    u8 is_var_args;
} type_info_func_t;


extern type_info_t g_type_integer_literal;
extern type_info_t g_string_literal_type;
extern type_info_t g_type_void;


void types_init(void);
void types_free(void);
type_info_t *types_get_obj_type(strview_t const *type_name);
type_info_func_t *types_get_func_type(strview_t const *type_name);
type_info_t types_array_of(type_info_t const *element_type);
int types_are_compatible(type_info_t const *left, type_info_t const *right);
