#include "mortar_standard_library.h"

#include "hash_table.h"
#include "strview.h"
#include <stdio.h>


static hashtab_t g_func_addrs;


static void init_func_addrs(void) {
    g_func_addrs = hashtab_create();
    strview_t sv;
    sv = strview_create_from_cstring("print"); hashtab_put(&g_func_addrs, &sv, msl_print);
    sv = strview_create_from_cstring("println"); hashtab_put(&g_func_addrs, &sv, msl_println);
};


u64 msl_get_func_addr(strview_t const *mortar_name) {
    if (!g_func_addrs.count)
        init_func_addrs();

    printf("looking for " SV_FMT "\n", SV_ARG(*mortar_name));
    return (u64)hashtab_get(&g_func_addrs, mortar_name);
}

unsigned msl_print(strview_t *fmt) {
    return fwrite(fmt->data, 1, fmt->len, stdout);
}

unsigned msl_println(strview_t *fmt) {
    unsigned rv = fwrite(fmt->data, 1, fmt->len, stdout);
    rv != fwrite("\n", 1, 1, stdout);
    return rv;
}
