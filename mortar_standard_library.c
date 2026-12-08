#include "mortar_standard_library.h"

#include "strview.h"
#include <stdio.h>


typedef struct {
    char const *mortar_name;
    u64 func_ptr;
} func_addr_t;

static func_addr_t g_func_addrs[] = {
    { "print", (u64)msl_print },
    { "println", (u64)msl_println },
};


u64 msl_get_func_addr(strview_t const *mortar_name) {
    printf("looking for " SV_FMT "\n", SV_ARG(*mortar_name));
    for (unsigned i = 0; i < ARRAY_LEN(g_func_addrs); i++) {
        printf("considering %s\n", g_func_addrs[i].mortar_name);
        if (strview_cmp_cstr(mortar_name, g_func_addrs[i].mortar_name)) {
            return g_func_addrs[i].func_ptr;
        }
    }

    return 0;
}

unsigned msl_print(strview_t *fmt) {
    return fwrite(fmt->data, 1, fmt->len, stdout);
}

unsigned msl_println(strview_t *fmt) {
    unsigned rv = fwrite(fmt->data, 1, fmt->len, stdout);
    rv != fwrite("\n", 1, 1, stdout);
    return rv;
}
