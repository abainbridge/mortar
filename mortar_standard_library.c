#include "mortar_standard_library.h"

#include "hash_table.h"
#include "strview.h"
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>


static hashtab_t g_func_addrs;


static void init_func_addrs(void) {
    g_func_addrs = hashtab_create();
    strview_t sv;
    hashtab_put(&g_func_addrs, &SV("printf"), msl_printf);
    hashtab_put(&g_func_addrs, &SV("print"), msl_print);
};

u64 msl_get_func_addr(strview_t const *mortar_name) {
    if (!g_func_addrs.count)
        init_func_addrs();

    return (u64)hashtab_get(&g_func_addrs, mortar_name);
}

unsigned msl_printf(strview_t *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    unsigned written = 0;
    unsigned num_args = 0;

    for (unsigned i = 0; i < fmt->len; i++) {
        char c = fmt->data[i];
        char d = '\0';
        if (i + 1 < fmt->len)
            d = fmt->data[i + 1];

        if (c == '%' && d == '%')
            i++;
        else if (c == '\\' && d == 'n') {
            c = '\n';
            i++;
        }
        else if (c == '%' && num_args < 3) {
            if (d == 'c') {
                int digits = printf("%c", (char)va_arg(args, u64));
                if (digits > 0) {
                    written += digits;
                }
            }
            else if (d == 'd') {
                int digits = printf("%" PRIu64, va_arg(args, u64));
                if (digits > 0) {
                    written += digits;
                }
            }
            else if (d == 's') {
                strview_t *text = va_arg(args, strview_t *);
                if (text->len) {
                    written += fwrite(text->data, 1, text->len, stdout);
                }
            }
            num_args++;
            i++;
            continue;
        }

        if (fputc(c, stdout) != EOF) {
            written++;
        }
    }

    va_end(args);
    return written;
}

unsigned msl_print(strview_t *msg) {
    return fwrite(msg->data, 1, msg->len, stdout);
}