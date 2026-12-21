// Own header
#include "types.h"

#include "common.h"
#include "darray.h"
#include "hash_table.h"


type_info_t g_type_integer_literal = { sizeof(u64) };
type_info_t g_string_literal_type;
type_info_t g_type_void;
type_info_t g_type_u8 = { sizeof(u8) };
static hashtab_t g_types;
static hashtab_t g_func_types;


type_info_t types_array_of(type_info_t const *element_type) {
    type_info_t array_type = { sizeof(darray_t), element_type };
    return array_type;
}


void types_init(void) {
    if (g_types.count != 0) return;

    // Variable / expression types
    g_string_literal_type = types_array_of(&g_type_u8);

    g_types = hashtab_create();

    static strview_t sv;

    static type_info_t u8 = { 1, NULL };
    sv = strview_create_from_cstr("u8");
    hashtab_put(&g_types, &sv, &u8);

    static type_info_t u64 = { 8, NULL };
    sv = strview_create_from_cstr("u64");
    hashtab_put(&g_types, &sv, &u64);

    static type_info_t string;
    string = types_array_of(&u8);
    sv = strview_create_from_cstr("string");
    hashtab_put(&g_types, &sv, &string);

    // Functions
    g_func_types = hashtab_create();
    type_info_func_t *fi;

    sv = strview_create_from_cstr("printf");
    fi = malloc(sizeof(type_info_func_t));
    fi->params[0] = &g_string_literal_type;
    fi->num_params = 1;
    fi->return_type = &g_type_u8;
    fi->is_var_args = 1;
    hashtab_put(&g_func_types, &sv, fi);

    sv = strview_create_from_cstr("string.append");
    fi = malloc(sizeof(type_info_func_t));
    fi->params[0] = &g_string_literal_type;
    fi->num_params = 1;
    fi->return_type = &g_type_void;
    fi->is_var_args = 0;
    hashtab_put(&g_func_types, &sv, fi);
}

void types_free(void) {
}

type_info_t *types_get_obj_type(strview_t const *type_name) {
    return hashtab_get(&g_types, type_name);
}

type_info_func_t *types_get_func_type(strview_t const *func_name) {
    return hashtab_get(&g_func_types, func_name);
}

int types_are_compatible(type_info_t const *left, type_info_t const *right) {
    if (left->element_type == NULL && right->element_type == NULL) return true;
    if (left->element_type == NULL || right->element_type == NULL) return false;
    if (left->num_bytes != right->num_bytes) return false;
    return types_are_compatible(left->element_type, right->element_type);
}
