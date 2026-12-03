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

#include <elf.h>
#include <string.h>

typedef enum {
    JIT_NOACTION = 0,
    JIT_REGISTER_FN,
    JIT_UNREGISTER_FN
} jit_actions_t;

struct jit_code_entry {
    struct jit_code_entry *next_entry;
    struct jit_code_entry *prev_entry;
    const char *symfile_addr;
    uint64_t symfile_size;
};

struct jit_descriptor {
    uint32_t version;
    uint32_t action_flag;
    struct jit_code_entry *relevant_entry;
    struct jit_code_entry *first_entry;
};

struct jit_descriptor __jit_debug_descriptor = {
    .version = 1,
    .action_flag = JIT_NOACTION,
    .relevant_entry = NULL,
    .first_entry = NULL
};

void __attribute__((noinline)) __jit_debug_register_code(void) {
    // GDB places a breakpoint here; asm volatile prevents elision/inlining.
    __asm__ __volatile__("" ::: "memory");
}

// Build the in-memory ELF symbol file for GDB's JIT interface.

static uint8_t *build_elf_for_symbol(const char *sym_name,
                                     uintptr_t code_addr,
                                     size_t code_size,
                                     size_t *out_size) {
    const char shstrtab[] =
        "\0"
        ".shstrtab\0"
        ".strtab\0"
        ".symtab\0"
        ".text";
    size_t shstrtab_sz = sizeof(shstrtab);

    char strtab[128];
    size_t name_len = strlen(sym_name);
    if (name_len + 2 >= sizeof(strtab)) {
        return NULL;
    }
    strtab[0] = '\0';
    memcpy(strtab + 1, sym_name, name_len + 1);
    size_t strtab_sz = name_len + 2;

    enum { SEC_NULL, SEC_SHSTRTAB, SEC_STRTAB, SEC_SYMTAB, SEC_TEXT, SEC_COUNT };
    Elf64_Sym syms[2];
    memset(syms, 0, sizeof(syms));
    syms[1].st_name = 1;                 // offset of sym_name in .strtab
    syms[1].st_info = ELF64_ST_INFO(STB_GLOBAL, STT_FUNC);
    syms[1].st_other = STV_DEFAULT;
    syms[1].st_shndx = SEC_TEXT;
    syms[1].st_value = 0;               // offset in .text for ET_REL
    syms[1].st_size = code_size;

    size_t ehdr_sz = sizeof(Elf64_Ehdr);
    size_t off_shstr = ehdr_sz;
    size_t off_str = off_shstr + shstrtab_sz;
    size_t off_sym = (off_str + strtab_sz + 7u) & ~(size_t)7u;
    size_t off_shdr = (off_sym + sizeof(syms) + 7u) & ~(size_t)7u;
    size_t total_sz = off_shdr + SEC_COUNT * sizeof(Elf64_Shdr);

    uint8_t *buf = calloc(1, total_sz);
    if (!buf) {
        return NULL;
    }

    Elf64_Ehdr *eh = (Elf64_Ehdr *)buf;
    eh->e_ident[EI_MAG0] = ELFMAG0;
    eh->e_ident[EI_MAG1] = ELFMAG1;
    eh->e_ident[EI_MAG2] = ELFMAG2;
    eh->e_ident[EI_MAG3] = ELFMAG3;
    eh->e_ident[EI_CLASS] = ELFCLASS64;
    eh->e_ident[EI_DATA] = ELFDATA2LSB;
    eh->e_ident[EI_VERSION] = EV_CURRENT;
    eh->e_ident[EI_OSABI] = ELFOSABI_LINUX;
    eh->e_type = ET_REL;
    eh->e_machine = EM_X86_64;
    eh->e_version = EV_CURRENT;
    eh->e_ehsize = (uint16_t)ehdr_sz;
    eh->e_shentsize = sizeof(Elf64_Shdr);
    eh->e_shnum = SEC_COUNT;
    eh->e_shstrndx = SEC_SHSTRTAB;
    eh->e_shoff = off_shdr;

    memcpy(buf + off_shstr, shstrtab, shstrtab_sz);
    memcpy(buf + off_str, strtab, strtab_sz);
    memcpy(buf + off_sym, syms, sizeof(syms));

    Elf64_Shdr *sh = (Elf64_Shdr *)(buf + off_shdr);
    sh[SEC_SHSTRTAB] = (Elf64_Shdr){
        .sh_name = sizeof(""),
        .sh_type = SHT_STRTAB,
        .sh_offset = off_shstr,
        .sh_size = shstrtab_sz,
        .sh_addralign = 1,
    };
    sh[SEC_STRTAB] = (Elf64_Shdr){
        .sh_name = sizeof("\0.shstrtab"),
        .sh_type = SHT_STRTAB,
        .sh_offset = off_str,
        .sh_size = strtab_sz,
        .sh_addralign = 1,
    };
    sh[SEC_SYMTAB] = (Elf64_Shdr){
        .sh_name = sizeof("\0.shstrtab\0.strtab"),
        .sh_type = SHT_SYMTAB,
        .sh_offset = off_sym,
        .sh_size = sizeof(syms),
        .sh_link = SEC_STRTAB,
        .sh_info = 1, // first non-local symbol index
        .sh_addralign = 8,
        .sh_entsize = sizeof(Elf64_Sym),
    };
    // GDB reads the instructions directly from the inferior's memory.
    sh[SEC_TEXT] = (Elf64_Shdr){
        .sh_name = sizeof("\0.shstrtab\0.strtab\0.symtab"),
        .sh_type = SHT_NOBITS,
        .sh_flags = SHF_ALLOC | SHF_EXECINSTR,
        .sh_addr = code_addr,
        .sh_size = code_size,
        .sh_addralign = 1,
    };

    *out_size = total_sz;
    return buf;
}

static struct jit_code_entry *register_jit_func_for_debuggers(
            const char *sym_name, void *code_addr, size_t code_size) {
    size_t elf_sz = 0;
    uint8_t *elf_img = build_elf_for_symbol(sym_name,
                                            (uintptr_t)code_addr,
                                            code_size,
                                            &elf_sz);
    if (!elf_img) {
        return NULL;
    }

    struct jit_code_entry *entry = calloc(1, sizeof(*entry));
    if (!entry) {
        free(elf_img);
        return NULL;
    }

    entry->symfile_addr = (const char *)elf_img;
    entry->symfile_size = elf_sz;

    // Prepend to __jit_debug_descriptor list
    entry->next_entry = __jit_debug_descriptor.first_entry;
    entry->prev_entry = NULL;
    if (__jit_debug_descriptor.first_entry) {
        __jit_debug_descriptor.first_entry->prev_entry = entry;
    }
    __jit_debug_descriptor.first_entry = entry;

    __jit_debug_descriptor.relevant_entry = entry;
    __jit_debug_descriptor.action_flag = JIT_REGISTER_FN;
    __jit_debug_register_code();
    __jit_debug_descriptor.action_flag = JIT_NOACTION;

    return entry;
}

static void unregister_jit_code(struct jit_code_entry *entry) {
    if (!entry) {
        return;
    }

    if (entry->prev_entry) {
        entry->prev_entry->next_entry = entry->next_entry;
    } else {
        __jit_debug_descriptor.first_entry = entry->next_entry;
    }
    if (entry->next_entry) {
        entry->next_entry->prev_entry = entry->prev_entry;
    }

    __jit_debug_descriptor.relevant_entry = entry;
    __jit_debug_descriptor.action_flag = JIT_UNREGISTER_FN;
    __jit_debug_register_code();
    __jit_debug_descriptor.action_flag = JIT_NOACTION;
    __jit_debug_descriptor.relevant_entry = NULL;

    free((void *)entry->symfile_addr);
    free(entry);
}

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
#ifdef _WIN32
    register_jit_func_for_debuggers(the_binary, num_bytes);
    return runner_enter_jit(the_binary);
#else
    struct jit_code_entry *entry = register_jit_func_for_debuggers(
        "mortar_code", the_binary, num_bytes);
    int rv = runner_enter_jit(the_binary);
    unregister_jit_code(entry);
    return rv;
#endif
}
