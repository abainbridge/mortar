#pragma once

typedef struct _ast_node_t ast_node_t;
typedef struct _type_info_t type_info_t;

type_info_t const *check_types(ast_node_t *node);
