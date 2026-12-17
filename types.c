// Own header
#include "types.h"

#include "darray.h"
#include "hash_table.h"


static hashtab_t g_types;


type_info_t types_array_of(type_info_t const *element_type) {
    type_info_t array_type = { sizeof(darray_t), element_type };
    return array_type;
}


void types_init(void) {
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
}

void types_free(void) {
    hashtab_destroy(&g_types);
}

type_info_t *types_get_obj_type(strview_t *type_name) {
    return hashtab_get(&g_types, type_name);
}
