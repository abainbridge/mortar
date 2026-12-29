#!/bin/bash

set -e

srcs="
    assembler.c
    check_program.c
    code_gen.c
    darray.c
    hash_table.c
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

gcc $srcs -o tests -g -Wall -fno-strict-aliasing
