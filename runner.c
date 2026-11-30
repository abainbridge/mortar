// Own header
#include "runner.h"

// This project's headers
#include "common.h"



// ****************************************************************************
// Windows support
// ****************************************************************************

#ifdef _WIN32
#include <windows.h>

typedef union {
    struct {
        u8 CodeOffset;
        u8 UnwindOp : 4;
        u8 OpInfo : 4;
    };
    USHORT FrameOffset;
} unwind_code_t;

// Custom layout for a JIT function using RBP as a frame pointer
typedef struct {
    u8 Version : 3;
    u8 Flags : 5;
    u8 SizeOfProlog;
    u8 CountOfCodes;
    u8 FrameRegister : 4; // Set to 5 for RBP
    u8 FrameOffset : 4; // Offset in 16-byte blocks
    unwind_code_t UnwindCode[2];
} jit_unwind_info_t;

typedef struct {
    RUNTIME_FUNCTION func_entry;
    jit_unwind_info_t unwind_info;
} jit_meta_data_t;

static void register_jit_func_for_debuggers(void* code_address, DWORD code_size) {
    static jit_meta_data_t *s_jit_func_meta = NULL;
    if (s_jit_func_meta) {
        RtlDeleteFunctionTable(&s_jit_func_meta->func_entry);
    }
    else {
        s_jit_func_meta = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(jit_meta_data_t));
        if (!s_jit_func_meta) return;
    }

    // Make sure s_jit_func_meta is within 2GB of cod
    u64 diff = llabs((char*)s_jit_func_meta - (char*)code_address);
    ASSERT(diff < 1LL << 31);

    // Setup Unwind Info for: PUSH RBP (op 0); MOV RBP, RSP (op 3)
    s_jit_func_meta->unwind_info.Version = 1;
    s_jit_func_meta->unwind_info.Flags = 0;
    s_jit_func_meta->unwind_info.SizeOfProlog = 4; // Length of "push rbp; mov rbp, rsp" in bytes
    s_jit_func_meta->unwind_info.CountOfCodes = 2;
    s_jit_func_meta->unwind_info.FrameRegister = 5; // 5 = RBP
    s_jit_func_meta->unwind_info.FrameOffset = 0;

    // Code[0]: Set frame pointer (UWOP_SET_FPREG = 3)
    s_jit_func_meta->unwind_info.UnwindCode[0].CodeOffset = 4; // Offset after 'mov rbp, rsp'
    s_jit_func_meta->unwind_info.UnwindCode[0].UnwindOp = 3;   // UWOP_SET_FPREG
    s_jit_func_meta->unwind_info.UnwindCode[0].OpInfo = 0;

    // Code[1]: Push nonvolatile register RBP (UWOP_PUSH_NONVOL = 0)
    s_jit_func_meta->unwind_info.UnwindCode[1].CodeOffset = 1; // Offset after 'push rbp'
    s_jit_func_meta->unwind_info.UnwindCode[1].UnwindOp = 0;   // UWOP_PUSH_NONVOL
    s_jit_func_meta->unwind_info.UnwindCode[1].OpInfo = 5;     // 5 = RBP

    // Setup RUNTIME_FUNCTION
    s_jit_func_meta->func_entry.BeginAddress = 0;
    s_jit_func_meta->func_entry.EndAddress = code_size;
    s_jit_func_meta->func_entry.UnwindInfoAddress = (DWORD)((ULONG_PTR)&s_jit_func_meta->unwind_info - (ULONG_PTR)code_address);

    // Register with Windows
    RtlAddFunctionTable(&s_jit_func_meta->func_entry, 1, (ULONG_PTR)code_address);
}

#else

// ****************************************************************************
// Linux support
// ****************************************************************************

static void register_jit_func_for_debuggers(void* code_address, unsigned code_size) {}

#endif

// ****************************************************************************
// End of OS specific code
// ****************************************************************************


typedef struct _unwind_state_t {
    void* host_rsp;       // Saved host RSP before entering JIT
    void* host_rbp;       // Saved host RBP before entering JIT
} unwind_state_t;


static unwind_state_t s_unwind_state;
unwind_state_t *g_unwind_state = &s_unwind_state;
u8 g_runtime_exception_code;


int runner_enter_jit(void *binary);



int runner_run(u8 *the_binary, unsigned num_bytes) {
    g_runtime_exception_code = RUNNER_EXCEPTION_NONE;
    register_jit_func_for_debuggers(the_binary, num_bytes);
    return runner_enter_jit(the_binary);
}
