#ifndef DOT_H
#define DOT_H

////////////////////////////////////////////////////////////////
//
// Needed headers

#define _GNU_SOURCE
#include <stdlib.h>
//
#include <stdbool.h>
// fprintf, FILE
#include <stdio.h>
// memset
#include <string.h>
// va_start, va_end
#include <stdarg.h>
#include <float.h>
#include <inttypes.h>

#include "base/base_types.h"

////////////////////////////////////////////////////////////////
//
// Nice qualifiers

#define internal        static
#define local_persist   static
#define global          static

#if DOT_COMPILER_MSVC || (DOT_COMPILER_CLANG && DOT_OS_WINDOWS)
#   pragma section(".rdata$", read)
#   define read_only __declspec(allocate(".rdata$"))
#elif DOT_COMPILER_CLANG && DOT_OS_POSIX
// #   define read_only __attribute__((section(".rodata")))
#   define read_only const
#else
#   define read_only
#endif
//
// Keep this around for when using sorting functions
#if DOT_COMPILER_MSVC
#   define force_inline         __forceinline
#   define no_inline            __declspec(noinline)
#   define COMPILER_RESET(ptr)  __assume(ptr)
#elif DOT_COMPILER_GCC || DOT_COMPILER_CLANG
#   define force_inline         inline __attribute__((always_inline))
#   define no_inline            __attribute__((noinline))
#   define COMPILER_RESET(ptr)
#endif

#ifndef thread_local
#   if DOT_COMPILER_MSVC
#       define thread_local __declspec(thread)
#   elif DOT_COMPILER_GCC || DOT_COMPILER_CLANG
#       define thread_local __thread
#   else
#       error "No thread-local storage keyword available for this compiler"
#   endif
#endif

////////////////////////////////////////////////////////////////
//
// Cast for easy grep

#define cast(t) (t)

////////////////////////////////////////////////////////////////
//
// String concat

#define DOT_STR_HELPER(x)   #x
#define DOT_STR(x)          DOT_STR_HELPER(x)

#define DOT_CONCAT_2(x, y)  x ## y
#define DOT_CONCAT(x, y)    DOT_CONCAT_2(x, y)

////////////////////////////////////////////////////////////////
//
// Safe #if without #ifdef
// defined or 1 evaluates to true, undefined or 0 evaluates to false
// Can also be used in regular if statements

#define DOT_ENABLED_PLACEHOLDER_                0,
#define DOT_ENABLED_PLACEHOLDER_1               0,
#define DOT_ENABLED_SECOND(ignored, value, ...) value
#define DOT_ENABLED_PICK(arg_or_junk)           DOT_ENABLED_SECOND(arg_or_junk 1, 0, 0)
#define DOT_ENABLED_EXPAND(value)               DOT_ENABLED_PICK(DOT_ENABLED_PLACEHOLDER_##value)
#define DOT_ENABLED(macro)                      DOT_ENABLED_EXPAND(macro)

////////////////////////////////////////////////////////////////
//
// Unused

// Type checks expr without evaluating it
#define NOOP(expr)  ((void)sizeof(expr))

#define DOT_UNUSED(...) NOOP((__VA_ARGS__, 0))

// Compile error (distinct pointer types) unless a and b point to the same type. Needs no typeof,
// so it checks in every C version. Pointers, since C has no == for structs
#define TYPE_EQUAL(a, b)    NOOP((a) = (b))
#define IS_TYPE(T, x)       TYPE_EQUAL((T*)0, &(x))

// x, diagnosed (pointer type mismatch) unless it points to the same type as ref. Only x is evaluated,
#define TYPE_CHECKED(ref, x) (1 ? (x) : (ref))

////////////////////////////////////////////////////////////////
//
// Language level
//

#if defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#   define DOT_HAS_C11 1
#else
#   define DOT_HAS_C11 0
#endif

// __typeof__ works in every -std mode (C23 included) on GCC/Clang, on TinyCC and on MSVC 19.39+
#if defined(DOT_NO_TYPEOF)
#   define DOT_HAS_TYPEOF 0
#elif DOT_COMPILER_CLANG || DOT_COMPILER_GCC || defined(__TINYC__) || (DOT_COMPILER_MSVC && _MSC_VER >= 1939)
#   define DOT_HAS_TYPEOF 1
#   define DOT__TYPEOF(x)   __typeof__(x)
#else
#   define DOT_HAS_TYPEOF 0
#endif

#if DOT_HAS_TYPEOF
#   define cast_typeof(x) (DOT__TYPEOF(x))
#else
#   define cast_typeof(x)
#endif

////////////////////////////////////////////////////////////////
//
// Static Debug

// (jd) StaticAssertExpression is used as a compile time assert expression. Can be composed with other expressions
#if DOT_HAS_C11
#   define StaticAssert(cond, ...)         _Static_assert(cond, "" __VA_ARGS__)
#   define StaticAssertExpression(cond, ...)    (0 * sizeof(struct { StaticAssert(cond, __VA_ARGS__); char _dummy; }))
#else
#   define StaticAssert(cond, ...)         typedef int DOT_CONCAT(StaticAssert, __COUNTER__) [(cond) ? 1 : -1]
#   define StaticAssertExpression(cond, ...)    (0 * sizeof(char[(cond) ? 1 : -1]))
#endif

// For struct bodies, where only _Static_assert is allowed. Carries its own ';' so the whole
// statement compiles out before C11
#if DOT_HAS_C11
#   define StaticAssertStructBody(cond, ...)   _Static_assert(cond, "" __VA_ARGS__);
#else
#   define StaticAssertStructBody(cond, ...)
#endif

#define StaticAssertStrlen(s, n) StaticAssertExpression(sizeof(s) - 1 == (n), "string literal length is not " #n)

////////////////////////////////////////////////////////////////
//
// Integer limits

#define U64_MAX 0xffffffffffffffffull
#define U32_MAX 0xffffffff
#define U16_MAX 0xffff
#define U8_MAX  0xff

#define I64_MAX (i64)0x7fffffffffffffffll
#define I32_MAX (i32)0x7fffffff
#define I16_MAX (i16)0x7fff
#define I8_MAX  (i8)0x7f

#define I64_MIN (i64)0x8000000000000000ll
#define I32_MIN (i32)0x80000000
#define I16_MIN (i16)0x8000
#define I8_MIN  (i8)0x80

////////////////////////////////////////////////////////////////
//
// B size utils

#define DOT_KB(x) ((x) * (u64)1024)
#define DOT_MB(x) ((DOT_KB(x)) * (u64)1024)
#define DOT_GB(x) ((DOT_MB(x)) * (u64)1024)

////////////////////////////////////////////////////////////////
//
// TIME

#define SEC_TO_NS(seconds) ((seconds)*(u64)1000000000)
#define SEC_TO_US(seconds) ((seconds)*(u64)1000000)
#define SEC_TO_MS(seconds) ((seconds)*(u64)1000)
#define MS_TO_NS(ms)       ((ms)*(u64)1000000)

////////////////////////////////////////////////////////////////
//
// MATH

#define DOT_MAX(a, b)           ((a) > (b) ? (a) : (b))
#define DOT_MAX3(a, b, c)       (DOT_MAX(DOT_MAX(a,b), c))
#define DOT_MIN(a, b)           ((a) < (b) ? (a) : (b))
#define DOT_MIN3(a, b, c)       (DOT_MIN(DOT_MIN(a,b), c))

#define DOT_CLAMP(x, bot, top)  (((x) < (bot)) ? (bot) : ((x) > (top)) ? (top) : (x))
#define DOT_CLAMP_BOT(a, b)     DOT_MAX(a, b)
#define DOT_CLAMP_TOP(a, b)     DOT_MIN(a, b)
#define DOT_CLAMP01(x)          (DOT_CLAMP((x),0,1))

#define DOT_ABS(x)              ((x) < 0 ? -(x) : (x))

////////////////////////////////////////////////////////////////
//
// Enum x Bitfield
//
// This is a way to get some consistency out of enum types in c
// We should probably only care about this if we need to serialize
// the data, otherwise we lose te ability to get warning out of
// unhandled switch statement cases

#define DOT_BIT(x)                  (1 << (x))
#define DOT_BITS_MATCH(flags, mask) (((flags) & (mask)) == (mask))
#define DOT_BITS_ANY(flags, mask)   (((flags) & (mask)) != 0)
#define DOT_BITS_MULTIPLE(flags)    (((flags) & ((flags) - 1)) != 0)

// (jd) NOTE: Should probably use something for code gen but whatever
#define DOT_X_ENUM_ARG(prefix, v)           prefix##_##v,
#define DOT_X_ENUM_STR(prefix, v)           str8_lit(#v),
#define DOT_X_ENUM_VAL_FROM_STR(prefix, v)  if(str8_equal(str8_from_##prefix[prefix##_##v], str)) { return prefix##_##v; }
#define DOT_ENUM_REFLECT(enum_name, x_list) \
    typedef enum enum_name{x_list(DOT_X_ENUM_ARG) }enum_name; \
    static const String8 str8_from_##enum_name[] = { x_list(DOT_X_ENUM_STR) }; \
    static enum_name \
    enum_name##_from_string8(String8 str) \
    { \
        x_list(DOT_X_ENUM_VAL_FROM_STR) \
        FatalError("Invalid enum name"); \
    }

#define DOT_ENUM_REFLECT_TYPED(T, enum_name, x_list) \
    typedef T enum_name; \
    enum {x_list(DOT_X_ENUM_ARG) }; \
    static const String8 str8_from_##enum_name[] = { x_list(DOT_X_ENUM_STR) }; \
    static enum_name \
    enum_name##_from_string8(String8 str) \
    { \
        x_list(DOT_X_ENUM_VAL_FROM_STR) \
        FatalError("Invalid enum name"); \
    }

////////////////////////////////////////////////////////////////
//
// Switch

#if DOT_COMPILER_CLANG || (DOT_COMPILER_GCC && __GNUC__ >= 7)
#   define DOT_FALLTHROUGH __attribute__((fallthrough))
#else
#   define DOT_FALLTHROUGH /* fallthrough */
#endif

#if DOT_COMPILER_CLANG
#   define DOT_ALLOW_PARTIAL_SWITCH \
        _Pragma("clang diagnostic push") \
        _Pragma("clang diagnostic ignored \"-Wswitch-enum\"") \
        _Pragma("clang diagnostic ignored \"-Wswitch\"")
#   define DOT_RESTORE_PARTIAL_SWITCH   _Pragma("clang diagnostic pop")
#elif DOT_COMPILER_GCC
#   define DOT_ALLOW_PARTIAL_SWITCH \
        _Pragma("GCC diagnostic push") \
        _Pragma("GCC diagnostic ignored \"-Wswitch-enum\"")
        // _Pragma("GCC diagnostic ignored \"-Wswitch\"")
#   define DOT_RESTORE_PARTIAL_SWITCH   _Pragma("GCC diagnostic pop")
#elif DOT_COMPILER_MSVC
// 4061: enumerator not handled by a case label (switch has default)
// 4062: enumerator not handled by a case label (switch has no default)
#   define DOT_ALLOW_PARTIAL_SWITCH \
        __pragma(warning(push)) \
        __pragma(warning(disable: 4061 4062))
#   define DOT_RESTORE_PARTIAL_SWITCH   __pragma(warning(pop))
#else
    // MSVC or unknown compiler
#   define DOT_ALLOW_PARTIAL_SWITCH
#   define DOT_RESTORE_PARTIAL_SWITCH
#endif

#define partial_switch_begin(cond)  DOT_ALLOW_PARTIAL_SWITCH; switch(cond)
#define partial_switch_end          DOT_RESTORE_PARTIAL_SWITCH

////////////////////////////////////////////////////////////////
//
// Processor hints

#if defined(__GNUC__) || defined(__clang__)
#   define DOT_LIKELY(x)    __builtin_expect(!!(x), 1)
#   define DOT_UNLIKELY(x)  __builtin_expect(!!(x), 0)
#else
#   define DOT_LIKELY(x)    (x)
#   define DOT_UNLIKELY(x)  (x)
#endif

////////////////////////////////////////////////////////////////
//
// Array

#define ArrayCount(arr)     ((i64)(sizeof(arr) / sizeof(arr[0])))
#define CountOfArgs(T, ...) ((i64)sizeof((T[]){__VA_ARGS__}) / sizeof(T))
#define ArraySpread(T, ...) CountOfArgs(T, __VA_ARGS__), (T[]){__VA_ARGS__}

////////////////////////////////////////////////////////////////
//
// Useful it from raddebugger

#define EACH_INDEX(it, count)               (u64 it = 0; it < (count); ++it)
#define EACH_ELEMENT(it, array)             (u64 it = 0; it < ArrayCount(array); ++it)
#define EACH_ENUM_VAL(type, it)             (type it = (type)0; it < type##_Count; it = (type)(it + 1))
#define EACH_NON_ZERO_ENUM_VAL(type, it)    (type it = (type)1; it < type##_Count; it = (type)(it + 1))
#define EACH_IN_RANGE(it, range)            (u64 it = (range).min; it < (range).max; it += 1)
#define EACH_NODE(T, it, first)             (T *it = first; it != 0; it = it->next)

////////////////////////////////////////////////////////////////
//
// Defer for profile blocks, lock/unlock...
// This accepts expressions that will run before and after a scope block once

#define DEFER_LOOP(before, after) \
    for(int _once_defer_ = 0; _once_defer_ == 0;) \
        for(before; _once_defer_++ == 0; after)

#define DEFER_LOOP_COND(before, cond, after) \
    for(int _once_cond_defer_ = 0; _once_cond_defer_ == 0;) \
        for(before; _once_cond_defer_++ == 0 && (cond); after)

////////////////////////////////////////////////////////////////
//
// Memory

// _Alignof
#if DOT_COMPILER_MSVC
#   define DOT_ALIGNOF(T) __alignof(T)
#elif DOT_COMPILER_CLANG || DOT_COMPILER_GCC
#   define DOT_ALIGNOF(T) __alignof__(T)
#else
#   error alignof not defined for this compiler.
#endif

#if (DOT_COMPILER_GCC && __GNUC__ >= 4) || DOT_COMPILER_CLANG
#   define DOT_OFFSETOF(T,member)   (__builtin_offsetof(T,member))
#else
#   define DOT_OFFSETOF(T, member)  ((usize)&(((T*)0)->member))
#endif

// DOT_ALIGNOF / DOT_OFFSETOF from an expression (ptr points at the struct) instead of a type name.
// Without typeof: (1 ? 0 : ptr) is a null pointer of ptr's type, and the alignment of a size is at
// most its lowest set bit, which over-aligns but never under-aligns
#if DOT_HAS_TYPEOF
#   define DOT_ALIGNOF_EXPR(x)              DOT_ALIGNOF(DOT__TYPEOF(x))
#   define DOT_OFFSETOF_EXPR(ptr, member)   DOT_OFFSETOF(DOT__TYPEOF(*(ptr)), member)
#else
#   if DOT_COMPILER_CLANG || DOT_COMPILER_GCC
#       define DOT_ALIGNOF_EXPR(x)          __alignof__(x)
#   else
#       define DOT_ALIGNOF_EXPR(x)          (sizeof(x) & (~sizeof(x) + 1))
#   endif
#   define DOT_OFFSETOF_EXPR(ptr, member)   ((usize)&((1 ? 0 : (ptr))->member))
#endif

#define DOT_CONTAINER_OF(ptr, type, member) ((type *)((u8 *)(ptr) - offsetof(type, member)))

#if DOT_COMPILER_CLANG || DOT_COMPILER_GCC
#   define alignas(a)   __attribute((aligned(a)))
#elif DOT_COMPILER_MSVC
#   define alignas(a)   __declspec(align(a))
#endif

#ifndef DOT_SWAP
#define DOT_SWAP(Type, a, b) do { Type tmp = (a); (a) = (b); (b) = tmp; } while (0)
#endif

#define ALIGN_POW2(x, align)        (((x) + (align) - 1) & (~((align) - 1)))
#define ALIGN_DOWN_POW2(x, align)   ((x) & ~((align) - 1))
#define IS_POW2(x)                  (((x) & ((x) - 1)) == 0)
#define MOD_POW2(x, n)              (((x) & ((n) - 1)))

#define MEMORY_ZERO(s, z)           memset((s), 0, (z))
#define MEMORY_ZERO_STRUCT(s)       (cast_typeof(s) MEMORY_ZERO((s), sizeof(*(s))))
#define MEMORY_ZERO_ARRAY(a)        MEMORY_ZERO((a), sizeof(a))
#define MEMORY_ZERO_COUNT(m, c)     (cast_typeof(m) MEMORY_ZERO((m), sizeof(*(m)) * (c)))

#define MEMORY_COMPARE(a, b, size)  memcmp((a), (b), (size))
#define MEMORY_EQUAL(a, b, size)    (MEMORY_COMPARE((a), (b), (size)) == 0)
#define MEMORY_EQUAL_STRUCT(a, b)   (MEMORY_COMPARE((a), (b), sizeof(*(a))) == 0)

// Useful Mem copy from raddebugger
#define MEMORY_COPY_NO_ALIAS(dst, src, size)    memcpy((dst), (src), (size))
#define MEMORY_COPY(dst, src, size)             memmove((dst), (src), (size))
#define MEMORY_COPY_STRUCT(dst,src)             MEMORY_COPY_NO_ALIAS((dst),(src),sizeof(*(dst)))
#define MEMORY_COPY_ARRAY(dst,src)              MEMORY_COPY((dst),(src),sizeof(dst))
// #define MemoryCopyTyped(dst,src,c) MEMORY_COPY((dst),(ssrc),sizeof(*(dst))*(c))

// (jd) the comparisson here isn't doing anything. We just let the compiler validate the types
// Note that the -Wcompare-distinct-pointer-types is needed
#define VALIDATE_TYPE(x, T) ((void)((T*)0 == &(x)))

////////////////////////////////////////////////////////////////
//
// Intrinsics

#if DOT_COMPILER_MSVC
#   include <intrin.h>
#elif (DOT_COMPILER_CLANG || DOT_COMPILER_GCC) && (DOT_ARCH_X86 || DOT_ARCH_X64)
#   include <x86intrin.h>
#endif

internal inline u32
u64_highest_set_bit(u64 x)
{
#if DOT_COMPILER_MSVC
    unsigned long index = 0;
    _BitScanReverse64(&index, x);
    return(cast(u32)index);
#elif DOT_COMPILER_CLANG || DOT_COMPILER_GCC
    return(63 - cast(u32)__builtin_clzll(x));
#else
#   error "Bit scan not defined for this compiler."
#endif
}

internal inline u32
u64_lowest_set_bit(u64 x)
{
#if DOT_COMPILER_MSVC
    unsigned long index = 0;
    _BitScanForward64(&index, x);
    return(cast(u32)index);
#elif DOT_COMPILER_CLANG || DOT_COMPILER_GCC
    return(cast(u32)__builtin_ctzll(x));
#else
#   error "Bit scan not defined for this compiler."
#endif
}

internal inline u64
u64_next_pow2(u64 x)
{
    return(x <= 1 ? 1 : 1ull << (u64_highest_set_bit(x - 1) + 1));
}

////////////////////////////////////////////////////////////////
//
// Atomics

// NOTE: revisit atomics, also grabbed this from raddbg for the stacktrace thing for now
#if DOT_COMPILER_MSVC
#   if DOT_ARCH_X64
#       define ins_atomic_u32_eval_cond_assign(x,k,c)   _InterlockedCompareExchange((long *)(x), (k), (c))
#       define ins_atomic_u32_add_eval(x,c)             ((u32)_InterlockedExchangeAdd((long *)(x), (long)(c)) + (c))
#       define ins_atomic_u64_add_eval(x,c)             ((u64)_InterlockedExchangeAdd64((__int64 *)(x), (__int64)(c)) + (c))
#       define ins_atomic_i64_add_eval(x,c)             ((i64)_InterlockedExchangeAdd64((__int64 *)(x), (__int64)(c)) + (c))
#   else
#       error "Atomic intrinsics not defined for this compiler / architecture combination."
#   endif
#elif DOT_COMPILER_CLANG || DOT_COMPILER_GCC
#   define ins_atomic_u32_eval_cond_assign(x,k,c)   ({ u32 _new = (c); __atomic_compare_exchange_n((u32 *)(x),&_new,(k),0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST); _new; })
#   define ins_atomic_u32_add_eval(x,c)             __atomic_add_fetch((u32 *)(x), (c), __ATOMIC_SEQ_CST)
#   define ins_atomic_u64_add_eval(x,c)             __atomic_add_fetch((u64 *)(x), (c), __ATOMIC_SEQ_CST)
#   define ins_atomic_i64_add_eval(x,c)             __atomic_add_fetch((i64 *)(x), (c), __ATOMIC_SEQ_CST)
#else
#    error "Atomic intrinsics not defined for this compiler / architecture."
#endif

////////////////////////////////////////////////////////////////
//
// C static init

#if DOT_COMPILER_MSVC
#   pragma section(".CRT$XCU",read)
#   define DOT_CONSTRUCTOR2_(fn, p) \
        static void fn(void); \
        __declspec(allocate(".CRT$XCU")) void (*fn##_)(void) = fn; \
        __pragma(comment(linker,"/include:" p #fn "_")) \
        static void fn(void)
#   define DOT_CONSTRUCTOR(fn)  DOT_CONSTRUCTOR2_(fn,"")
#else
#   define DOT_CONSTRUCTOR(fn)  __attribute__((constructor)) static void fn(void)
#endif

////////////////////////////////////////////////////////////////
//
// Sections: one linker section per registered type, named dot_sec_<T>
//
// Windows (MSVC link.exe) needs /INCREMENTAL:NO: incremental linking pads the $a/$m/$z
// contributions with zeros, which breaks iteration. nob passes it, lld-link never links
// incrementally. Debug builds check for the padding on every SECTION_FOREACH

#define LINKER_SECTION_NAME(T) DOT_CONCAT(dot_sec_, T)
#define LINKER_SECTION_SUFIX(T, sufix)  DOT_STR(DOT_CONCAT(LINKER_SECTION_NAME(T), sufix))

#if DOT_OS_WINDOWS
#   define LINKER_SECTION_DECLARE(T) \
        StaticAssert(sizeof(T) % 16 == 0, "T must be 16-byte sized for section iteration to stay aligned, add alignas(16) to T"); \
        __pragma(data_seg(LINKER_SECTION_SUFIX(T, $a))) \
        __pragma(data_seg(LINKER_SECTION_SUFIX(T, $m))) \
        __pragma(data_seg(LINKER_SECTION_SUFIX(T, $z))) \
        __pragma(data_seg()) \
        __pragma(comment(linker, "/merge:" LINKER_SECTION_SUFIX(T, ) "=.data")) \
        __declspec(selectany) __declspec(allocate(LINKER_SECTION_SUFIX(T, $a))) T DOT_CONCAT(dot_sec_begin_, T) = {0}; \
        __declspec(selectany) __declspec(allocate(LINKER_SECTION_SUFIX(T, $z))) T DOT_CONCAT(dot_sec_end_,   T) = {0}

#   define LINKER_SECTION_BEGIN(T)  (&DOT_CONCAT(dot_sec_begin_, T) + 1)
#   define LINKER_SECTION_END(T)    (&DOT_CONCAT(dot_sec_end_, T))

#   if DOT_COMPILER_MSVC
#       define LINKER_SECTION_ITEM(T)  __declspec(allocate(LINKER_SECTION_SUFIX(T, $m))) static T
#   else
#       define LINKER_SECTION_ITEM(T)  __declspec(allocate(LINKER_SECTION_SUFIX(T, $m))) __attribute__((no_sanitize("address"), used)) static T
#   endif
#else
#   define LINKER_SECTION_DECLARE(T) \
        StaticAssert(sizeof(T) % 16 == 0, "T must be 16-byte sized for section iteration to stay aligned, add alignas(16) to T"); \
        extern T DOT_CONCAT(__start_, LINKER_SECTION_NAME(T))[] __attribute__((weak)), DOT_CONCAT(__stop_, LINKER_SECTION_NAME(T))[] __attribute__((weak))

#   define LINKER_SECTION_BEGIN(T)  DOT_CONCAT(__start_, LINKER_SECTION_NAME(T))
#   define LINKER_SECTION_END(T)    DOT_CONCAT(__stop_,  LINKER_SECTION_NAME(T))

#   define LINKER_SECTION_ITEM(T)  __attribute__((no_sanitize("address"), used, retain, section(LINKER_SECTION_SUFIX(T, )))) static T
#endif

#if DOT_OS_WINDOWS && DOT_DEBUG
internal void *dot__section_padding_check(void *begin, void *end, u64 item_size, char const *section_name);
#   define LINKER_SECTION_BEGIN_CHECKED(T)  (cast(T*)dot__section_padding_check(LINKER_SECTION_BEGIN(T), LINKER_SECTION_END(T), sizeof(T), LINKER_SECTION_SUFIX(T, )))
#else
#   define LINKER_SECTION_BEGIN_CHECKED(T)  LINKER_SECTION_BEGIN(T)
#endif

#define EACH_LINKER_SECTION_ITEM(T, it)  (T *it = LINKER_SECTION_BEGIN_CHECKED(T); it < LINKER_SECTION_END(T); ++it)
#define LINKER_SECTION_COUNT(T)        cast(u64)(LINKER_SECTION_END(T) - LINKER_SECTION_BEGIN(T))

#endif // !DOT_H
