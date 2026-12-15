// Own header
#include "lexical_scope.h"

// This project's headers
#include "hash_table.h"
#include "types.h"


// *********
// Variables
// *********

static hashtab_t g_lscope;


void lscope_init(void) {
    g_lscope = hashtab_create();
}

void lscope_free(void) {
    hashtab_destroy(&g_lscope);
}

void lscope_add_variable(strview_t *identifier, type_info_t *type) {
    hashtab_put(&g_lscope, identifier, type);
}

type_info_t *lscope_get_variable(strview_t const *identifier) {
    return hashtab_get(&g_lscope, identifier);
}
