// This module implements a lookup table for variables that are currently in
// scope.

#pragma once


// *********
// Variables
// *********

typedef struct _strview_t strview_t;
typedef struct _type_info_t type_info_t;

void lscope_init(void);
void lscope_free(void);

// The AST owns the data passed in. This module only stores the pointers.
void lscope_add_variable(strview_t *identifier, type_info_t *type);

type_info_t *lscope_get_variable(strview_t const *identifier);
