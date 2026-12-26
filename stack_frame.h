// This module records info about variables in a stack frame.
// TODO: support more than one stack frame!

#pragma once


typedef struct _strview_t strview_t;
typedef struct _type_info_t type_info_t;

typedef struct {
    strview_t *name;              // \ These two point
    type_info_t const *type_info; // / into an AST node
    unsigned offset;
} sframe_item_t;


void sframe_init(void);
unsigned sframe_add_variable(strview_t *name, type_info_t const *type);
sframe_item_t *sframe_get_variable(strview_t *name);
unsigned sframe_get_size(void);
