#ifndef DEBUG_H
#define DEBUG_H

////////////////////////////////////////////////////////////////
//
// Debug

#if DOT_COMPILER_MSVC
#   define DEBUG_BREAK __debugbreak()
#elif DOT_COMPILER_GCC
#   include <signal.h>
#   define DEBUG_BREAK raise(SIGTRAP)
#elif DOT_COMPILER_CLANG
#   define DEBUG_BREAK __builtin_debugtrap()
#else
#   define DEBUG_BREAK ((void)0) // Fallback: no-op
#endif

////////////////////////////////////////////////////////////////
//
// Source location, kept in debug and release, empty in final (NDEBUG)

// #define DOT_FILE_LINE2   (__FILE__ ": " DOT_STR(__LINE__))
#define DOT_FILE_LINE   str8_lit(__FILE__ ": " DOT_STR(__LINE__))
#define DOT_FUNC string8((u8 *)__func__, sizeof(__func__) - 1)

struct SourceLocation
{
    String8 file;
    u32     line;
};

#if DOT_DEBUG
#   define SourceLocation()              ((SourceLocation){ .file = str8_lit(__FILE__), .line = __LINE__ })
#   define SourceLocationField(field)    SourceLocation field;
#   define SourceLocationInit(field)     .field = { .file = str8_lit(__FILE__), .line = __LINE__ },
#   define SourceLocationGet(field)      (field)
#else
#   define SourceLocation()              ((SourceLocation){ .file = str8_lit(""), .line = 0 })
#   define SourceLocationField(field)
#   define SourceLocationInit(field)
#   define SourceLocationGet(field)      SourceLocation()
#endif

internal inline b32
source_location_equal(SourceLocation a, SourceLocation b)
{
    return(a.line == b.line && string8_equal(a.file, b.file));
}

////////////////////////////////////////////////////////////////
//
// Debug utils

typedef i32 DOT_LogLevelKind;
enum
{
    DOT_LogLevelKind_Log,
    DOT_LogLevelKind_Warning,
    DOT_LogLevelKind_Error,
    DOT_LogLevelKind_Assert,
    DOT_LogLevelKind_Count,
};

global read_only String8 dot_log_level_kind_str[] = {
    [DOT_LogLevelKind_Log]   = str8_lit("Log"),
    [DOT_LogLevelKind_Warning] = str8_lit("Warning"),
    [DOT_LogLevelKind_Assert]  = str8_lit("Assertion failed"),
    [DOT_LogLevelKind_Error]   = str8_lit("Error"),
};
DOT_STATIC_ASSERT(DOT_LogLevelKind_Count == DOT_ARRAY_COUNT(dot_log_level_kind_str));

internal void dot_set_log_level(DOT_LogLevelKind log_level);

#if DOT_COMPILER_MSVC
#   include <sal.h>
#   define DOT_PRINTF_LIKE(fmtpos, argpos)
#   define DOT_PRINTF_STRING                _Printf_format_string_
#elif DOT_COMPILER_GCC || DOT_COMPILER_CLANG
#   define DOT_PRINTF_LIKE(fmtpos, argpos)  __attribute__((format(printf, fmtpos, argpos)))
#   define DOT_PRINTF_STRING
#else
#   define DOT_PRINTF_LIKE(fmtpos, argpos)
#   define DOT_PRINTF_STRING
#endif

// This causes -Wformat to tigger due to custom format specifiers %S %M %m :(
// DOT_PRINTF_LIKE(4,5)
internal void dot_print_debug_(DOT_LogLevelKind log_level, SourceLocation location,  /* DOT_PRINTF_STRING */ const char *fmt, ...);
internal void dot_print(const char *fmt, ...);

#define DOT_ERROR_LOCATION(location, fmt, ...) \
do{ \
    dot_print_debug_(DOT_LogLevelKind_Error, (location), fmt, ##__VA_ARGS__ ); \
    os_print_stacktrace(); \
    DEBUG_BREAK; \
    abort(); \
}while(0)

#define DOT_ERROR(...)  DOT_ERROR_LOCATION(SourceLocation(), __VA_ARGS__)
#define DOT_TODO(msg)   DOT_ERROR("TODO: " msg)

#if DOT_DEBUG
#   define DOT_LOG_LOCATION(location, ...)        dot_print_debug_(DOT_LogLevelKind_Log, (location), __VA_ARGS__)
#   define DOT_WARNING_LOCATION(location, ...)    dot_print_debug_(DOT_LogLevelKind_Warning, (location), __VA_ARGS__)
#   define DOT_ASSERT_LOCATION(cond, location, fmt, ...) \
    do { \
        if(!(cond)){ \
            dot_print_debug_(DOT_LogLevelKind_Assert, (location), "%s " fmt, #cond, ##__VA_ARGS__); \
            os_print_stacktrace(); \
            DEBUG_BREAK; \
        } \
    } while(0)

#   define DOT_LOG(...)             DOT_LOG_LOCATION(SourceLocation(), __VA_ARGS__)
#   define DOT_WARNING(...)         DOT_WARNING_LOCATION(SourceLocation(), __VA_ARGS__)
#   define DOT_ASSERT(cond, ...)    DOT_ASSERT_LOCATION(cond, SourceLocation(), "" __VA_ARGS__)
#else
#   define DOT_LOG_LOCATION(location, ...)            do{ DOT_UNUSED(location); }while(0)
#   define DOT_WARNING_LOCATION(location, ...)        do{ DOT_UNUSED(location); }while(0)
#   define DOT_ASSERT_LOCATION(cond, location, ...)   do{ DOT_UNUSED(cond, location); }while(0)

#   define DOT_LOG(...)                   do{ DOT_UNUSED(__VA_ARGS__); }while(0)
#   define DOT_WARNING(...)                 do{ DOT_UNUSED(__VA_ARGS__); }while(0)
#   define DOT_ASSERT(cond, ...)            do{ DOT_UNUSED(cond); }while(0)
#endif // !DOT_DEBUG

////////////////////////////////////////////////////////////////
//
// Removalble debug field names

internal void dot_debug_name_set(i64 capacity, char *ptr, String8 src);

typedef struct DOT_DebugName16
{
    char buff[16];
}DOT_DebugName16;

typedef struct DOT_DebugName8
{
    char buff[8];
}DOT_DebugName;

#if DOT_DEBUG
#   define DOT_DebugName32(field)           DOT_DebugName32 field;
#   define DOT_DebugName16(field)           DOT_DebugName16 field;
#   define DOT_DebugName8(field)            DOT_DebugName8 field;
#   define DOT_DebugNameSet(field, str8)    dot_debug_name_set(sizeof(field.buff), field.buff, str8)
#   define DOT_DebugNameGet(field)          string8_from_cstring((field).buff)
#else
#   define DOT_DebugName32(field)
#   define DOT_DebugName16(field)
#   define DOT_DebugName8(field)
#   define DOT_DebugNameSet(buff, str8)     (void) str8
#   define DOT_DebugNameGet(field)          ((String8){0})
#endif

// (jd) This is mainly used to instrospect into library allocation patterns
#if DOT_DEBUG_ALLOCATORS
internal void *malloc_debug(u64 size, SourceLocation location);
internal void *realloc_debug(void *ptr, u64 new_size, SourceLocation location);
internal void  free_debug(void *ptr, SourceLocation location);
#endif

#endif // !DEBUG_H
