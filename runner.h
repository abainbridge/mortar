// This module implements the runtime system. Its responsibilities are:
// 1. Run the code.
// 2. Catch "exceptions" raised by the mortar code. eg out-of-bounds accesses.
//    Then tidy up and return control to the host application.
// 3. (On Windows) Register the Mortar binary with the MS runtime, so that the
//    VS debugger's callstack window continues to work when Mortar stack
//    frames are present.

#pragma once

#include "common.h"


enum {
    RUNNER_EXCEPTION_NONE,
    RUNNER_EXCEPTION_OUT_OF_BOUNDS
};

typedef struct _unwind_state_t unwind_state_t;
extern unwind_state_t *g_unwind_state;
extern u8 g_runtime_exception_code;


int runner_run(u8 *the_binary, unsigned num_bytes);
void runner_handle_bounds_check_fail(void);
