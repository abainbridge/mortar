; Windows ABI runner, written in MASM assembly.

; The main purpose of this module is to catch fatal errors in the JIT'd code,
; if there are any and to tidy up the JIT state and return control to the host
; application.

extern g_unwind_state:QWORD
extern g_runtime_exception_code:BYTE

.code

; rdx = mortar code
public runner_enter_jit
runner_enter_jit proc
    mov rdx, g_unwind_state
    mov [rdx],  rsp       ; Save host RSP into g_unwind_state->host_rsp
    mov [rdx + 8], rbp    ; Save host RBP into g_unwind_state->host_rbp

    sub rsp, 40           ; Align the stack and provide shadow space
    call rcx              ; Execute Mortar code
    add rsp, 40
    ret
runner_enter_jit endp


; Called directly when any bounds check fails in JIT code
public runner_bailout
runner_bailout proc
    ; Restore the saved host RSP and RBP.
    ; This instantly discards ALL Mortar stack frames.
    mov rcx, g_unwind_state
    mov rsp, [rcx]
    mov rbp, [rcx + 8]

    ret
runner_bailout endp


public runner_handle_bounds_check_fail
runner_handle_bounds_check_fail proc
    mov byte ptr [g_runtime_exception_code], 1
    jmp runner_bailout
runner_handle_bounds_check_fail endp

end
