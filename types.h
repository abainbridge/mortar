#pragma once


typedef struct _strview_t strview_t;


typedef struct _type_info_t {
    unsigned num_bytes; // Storage size of a value of this type.
    struct _type_info_t const *element_type; // NULL for scalar types.
} type_info_t;


void types_init(void);
void types_free(void);
type_info_t *types_get_obj_type(strview_t *type_name);
type_info_t types_array_of(type_info_t const *element_type);
