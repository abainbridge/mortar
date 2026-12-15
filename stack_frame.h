// This module is use during code gen to keep track of variables that are in
// scope. It provides information like the size, type and stack location of
// each variable.

// TODO: support more than one stack frame!

#pragma once


typedef struct _strview_t strview_t;


void sframe_init(void);
unsigned sframe_add_variable(strview_t *name, unsigned num_bytes, unsigned alignment); // Returns offset
unsigned sframe_get_variable_offset(strview_t *name);
unsigned sframe_get_size(void);
