// Own header
#include "types.h"

#include "common.h"
#include "darray.h"
#include "hash_table.h"


type_info_t g_type_integer_literal = { &SV("integer literal"), TY_INT, TYF_IMMUTABLE, 8, 8 };
type_info_t g_type_string_literal = { &SV("string literal"), TY_STRING, TYF_IMMUTABLE, sizeof(size_t), sizeof(darray_t) };
type_info_t g_type_string = { &SV("string"), TY_STRING, 0, sizeof(size_t), sizeof(darray_t), .array_element_type=&g_type_u8 };
type_info_t g_type_void = { &SV("void"), TY_VOID };
type_info_t g_type_u8 = { &SV("u8"), TY_INT, 0, 1, 1 };
type_info_t g_type_u64 = { &SV("u64"), TY_INT, 0, 8, 8 };
type_info_t g_type_string_array = { &SV("string[]"), TY_ARRAY, 0, sizeof(size_t), sizeof(darray_t), .array_element_type=&g_type_string };
type_info_t g_type_u8_array = { &SV("u8[]"), TY_ARRAY, 0, sizeof(size_t), sizeof(darray_t), .array_element_type=&g_type_u8 };
type_info_t g_type_u64_array = { &SV("u64[]"), TY_ARRAY, 0, sizeof(size_t), sizeof(darray_t), .array_element_type=&g_type_u64 };

static hashtab_t g_types;
static hashtab_t g_array_types;
static hashtab_t g_func_types;


void types_init(void) {
    // Until we have user definable types, we don't need to redo the type
    // tables for each new program.
    if (g_types.count != 0) return;

    // Variable / expression types
    g_types = hashtab_create();
    g_array_types = hashtab_create();

    hashtab_put(&g_types, g_type_u8.name, &g_type_u8);
    hashtab_put(&g_types, g_type_u64.name, &g_type_u64);
    hashtab_put(&g_types, g_type_string.name, &g_type_string);

    hashtab_put(&g_array_types, &SV("u8"), &g_type_u8_array);
    hashtab_put(&g_array_types, &SV("u64"), &g_type_u64_array);
    hashtab_put(&g_array_types, &SV("string"), &g_type_string_array);

    // Functions
    g_func_types = hashtab_create();
    type_info_func_t *fi;

    fi = malloc(sizeof(type_info_func_t));
    fi->params[0] = &g_type_string_literal;
    fi->num_params = 1;
    fi->return_type = &g_type_u8;
    fi->is_var_args = 1;
    hashtab_put(&g_func_types, &SV("printf"), fi);

    fi = malloc(sizeof(type_info_func_t));
    fi->params[0] = &g_type_string_literal;
    fi->num_params = 1;
    fi->return_type = &g_type_string;
    fi->is_var_args = 0;
    hashtab_put(&g_func_types, &SV("print"), fi);

    fi = malloc(sizeof(type_info_func_t));
    fi->params[0] = &g_type_u8;
    fi->num_params = 1;
    fi->return_type = &g_type_void;
    fi->is_var_args = 0;
    hashtab_put(&g_func_types, &SV("string.append"), fi);

    fi = malloc(sizeof(type_info_func_t));
    fi->params[0] = &g_type_string;
    fi->num_params = 1;
    fi->return_type = &g_type_void;
    fi->is_var_args = 0;
    hashtab_put(&g_func_types, &SV("string[].append"), fi);

    fi = malloc(sizeof(type_info_func_t));
    fi->params[0] = &g_type_u8;
    fi->num_params = 1;
    fi->return_type = &g_type_void;
    fi->is_var_args = 0;
    hashtab_put(&g_func_types, &SV("u8[].append"), fi);

    fi = malloc(sizeof(type_info_func_t));
    fi->params[0] = &g_type_u64;
    fi->num_params = 1;
    fi->return_type = &g_type_void;
    fi->is_var_args = 0;
    hashtab_put(&g_func_types, &SV("u64[].append"), fi);
}

void types_free(void) {
}

type_info_t *types_get_obj_type(strview_t const *name) {
    return hashtab_get(&g_types, name);
}

type_info_t *types_get_array_type(strview_t const *name) {
    return hashtab_get(&g_array_types, name);
}

type_info_func_t *types_get_func_type(strview_t const *func_name) {
    return hashtab_get(&g_func_types, func_name);
}

int types_are_compatible(type_info_t const *left, type_info_t const *right) {
    if (left->kind != right->kind) return false;
    if (left->kind == TY_ARRAY)
        return left->array_element_type == right->array_element_type;
//    if (left->flags & TYF_IMMUTABLE) return false;
    return true;
}
