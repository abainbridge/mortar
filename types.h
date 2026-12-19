#pragma once


typedef struct _strview_t strview_t;


typedef struct _type_info_t {
    unsigned num_bytes; // Storage size of a value of this type.
    struct _type_info_t const *element_type; // NULL for scalar types.
} type_info_t;


extern type_info_t g_type_integer_literal;
extern type_info_t g_string_literal_type;
extern type_info_t g_type_void;


void types_init(void);
void types_free(void);
type_info_t *types_get_obj_type(strview_t *type_name);
type_info_t types_array_of(type_info_t const *element_type);
int types_are_compatible(type_info_t const *left, type_info_t const *right);
