#pragma once

#include "common.h"

typedef struct _strview_t strview_t;


// The Mortar Standard Library functions are implemented in C. When called from
// a C context they start with "msl_". That prefix is not used when called from
// a Mortar context.


// Look-up the address of the C function from the Mortar name.
u64 msl_get_func_addr(strview_t const *mortar_name);

// C prototypes for Mortar standard library functions. The names will have the
// msl_ prefix removed when provided to Mortar code.

// Only a max of 3 optional arguments is supported.
unsigned msl_printf(strview_t *fmt, ...);

unsigned msl_print(strview_t *msg);
