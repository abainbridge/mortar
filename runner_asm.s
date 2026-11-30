# Linux ABI runner, written in GNU assembly.

.intel_syntax noprefix

.extern g_unwind_state
.extern g_runtime_exception_code

.text

# Entry point into JIT-compiled code
.globl runner_enter_jit
.type runner_enter_jit, @function
runner_enter_jit:
    mov     rdx, [rip + g_unwind_state]   # Load pointer to unwind state struct
    mov     [rdx], rsp                     # Save host RSP -> g_unwind_state->host_rsp
    mov     [rdx + 8], rbp                 # Save host RBP -> g_unwind_state->host_rbp

    sub     rsp, 8
    call    rdi
    add     rsp, 8
    ret
.size runner_enter_jit, .-runner_enter_jit


# Called directly when any bounds check fails in JIT code
.globl runner_bailout
.type runner_bailout, @function
runner_bailout:
    # Restore saved host RSP and RBP, discarding intermediate JIT frames
    mov     rcx, [rip + g_unwind_state]
    mov     rsp, [rcx]
    mov     rbp, [rcx + 8]

    ret
.size runner_bailout, .-runner_bailout


.globl runner_handle_bounds_check_fail
.type runner_handle_bounds_check_fail, @function
runner_handle_bounds_check_fail:
    mov     byte ptr [rip + g_runtime_exception_code], 1
    jmp     runner_bailout
.size runner_handle_bounds_check_fail, .-runner_handle_bounds_check_fail

.section .note.GNU-stack,"",@progbits
