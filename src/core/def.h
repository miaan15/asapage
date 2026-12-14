#ifndef CORE_DEF_H
#define CORE_DEF_H

#include <assert.h>
#include <stdalign.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <float.h>
#include <stdarg.h>
#if defined(_WIN32) || defined(_WIN64)
    #define WIN32_LEAN_AND_MEAN
    #define NOGDI
    #define NOUSER
#endif

//
#define INTERNAL        static
#define INLINE          inline
#define GLOBAL          static
#define LOCAL_PERSIST   static

// Platform
#define PLATFORM_WINDOWS        0
#define PLATFORM_LINUX          0
#define PLATFORM_ANDROID        0
#define PLATFORM_MACOS          0

#if defined(_WIN32) || defined(_WIN64)
    #undef  PLATFORM_WINDOWS
    #define PLATFORM_WINDOWS    1
#endif

#if defined(__linux__) && !defined(__ANDROID__)
    #undef  PLATFORM_LINUX
    #define PLATFORM_LINUX      1
#endif

#if defined(__ANDROID__)
    #undef  PLATFORM_ANDROID
    #define PLATFORM_ANDROID    1
#endif

#if defined(__APPLE__) && defined(__MACH__)
    #undef  PLATFORM_MACOS
    #define PLATFORM_MACOS      1
#endif

#define PLATFORM_POSIX (PLATFORM_LINUX || PLATFORM_ANDROID || PLATFORM_MACOS)

// Alias
typedef int8_t      i8;
typedef int16_t     i16;
typedef int32_t     i32;
typedef int64_t     i64;

typedef uint8_t     u8;
typedef uint16_t    u16;
typedef uint32_t    u32;
typedef uint64_t    u64;

typedef size_t      usize;
typedef ptrdiff_t   isize;
typedef uintptr_t   uptr;
typedef intptr_t    iptr;

typedef float       f32;
typedef double      f64;

// Static Assert
#define _STATIC_ASSERT_CONCAT(a, b) a##b

#define static_assert(condition) \
    typedef char _STATIC_ASSERT_CONCAT(static_assertion_, __LINE__)[(condition) ? 1 : -1]

#endif
