#!/bin/bash

set -e

srcs="
    assembler.c
    code_gen.c
    darray.c
    hash_table.c
    lexical_scope.c
    main.c
    mortar_standard_library.c
    parser.c
    runner.c
    runner_asm.s
    stack_frame.c
    strview.c
    time.c
    tokenizer.c
    types.c
"

gcc $srcs -o tests -g
