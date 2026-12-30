#pragma once

// Platform headers
#ifdef _MSC_VER
  #include <crtdbg.h>
#endif

// Standard headers
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

// TODO: Get rid of this. There should be no fatal errors.
#define FATAL_ERROR(msg, ...) { printf(msg "\n", ##__VA_ARGS__); exit(-1); }

#ifdef _MSC_VER
    #define INLINE static __inline
    #define ABORT(msg, ...) { \
        printf("Abort at %s:%d, because ", __FILE__, __LINE__); \
        printf(msg " Press return.\n", msg, ##__VA_ARGS__); \
        if (!IsDebuggerPresent()) getchar(); \
        __debugbreak(); \
    }

    // The std library assert() function causes VS 21013 to show two dialogs you
    // have to click through in order to get to the debugger. This macro reduces
    // that to one. It also makes asserts work in release builds.
    __declspec(dllimport) int IsDebuggerPresent(void);
    #define ASSERT(x) if (!(x)) { \
        printf("Assert failed. %s:%d. Press return.\n", __FILE__, __LINE__); \
    if (!IsDebuggerPresent()) getchar(); __debugbreak(); }

#else // not _MSC_VER
    #define INLINE static inline

    #define ABORT(msg) { \
        printf("Abort at %s:%d, because %s. Press return.\n", __FILE__, __LINE__, msg); \
        abort(); \
    }

    // The std library assert() function causes VS 21013 to show two dialogs you
    // have to click through in order to get to the debugger. This macro reduces
    // that to one. It also makes asserts work in release builds.
    int IsDebuggerPresent(void);
    #define ASSERT(x) if (!(x)) { \
        printf("Assert failed. %s:%d. Press return.\n", __FILE__, __LINE__); \
        abort(); }
#endif

#define ARRAY_LEN(array) (sizeof(array)/sizeof((array)[0]))

typedef uint8_t u8;
typedef int8_t i8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int64_t i64;
