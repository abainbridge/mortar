#pragma once

#include "common.h"

typedef struct _strview_t strview_t;


// ***************************
// Variable / expression types
// ***************************

typedef enum {
    TY_VOID = 0,
    TY_INT,
    TY_STRING, // Distinct from array of u8
    TY_ARRAY,
} type_kind_t;

typedef enum {
    TYF_NONE      = 0,
    TYF_IMMUTABLE = 1 << 0,
} type_flags_t;

typedef struct _type_info_t type_info_t;

// typedef struct {
//     type_info_t *type;
//     u32 offset; // Valid when layout is static/known
// } type_struct_field_t;
//
// typedef struct {
//     SymId name;             // Nominal identity
//     u32 struct_id;     // Unique per declaration (handles shadowing/modules)
//     type_struct_field_t *fields;
//     u32 field_count;
//     //bool is_complete;       // Guards against recursive value cycles
// } struct_type_t;

struct _type_info_t {
    strview_t const *name;
    u8 kind;
    u8 flags;
    u8 byte_alignment;
    u32 num_bytes;

    union {
        type_info_t *array_element_type;
//        struct_type_t record;
    };
};


// **************
// Function types
// **************

typedef struct {
    type_info_t *params[4];
    type_info_t *return_type;
    u8 num_params;
    u8 is_var_args;
} type_info_func_t;


extern type_info_t g_type_integer_literal;
extern type_info_t g_type_string_literal;
extern type_info_t g_type_void;
extern type_info_t g_type_u8;
extern type_info_t g_type_u64;
extern type_info_t g_type_string_array;
extern type_info_t g_type_u8_array;
extern type_info_t g_type_u64_array;


void types_init(void);
void types_free(void);
type_info_t *types_get_obj_type(strview_t const *name);
type_info_t *types_get_array_type(strview_t const *name); // Name doesn't include the []
type_info_func_t *types_get_func_type(strview_t const *type_name);
int types_are_compatible(type_info_t const *left, type_info_t const *right);

