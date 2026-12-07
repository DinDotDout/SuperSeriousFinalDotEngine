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
#define DOT_FUNC        str8_make((u8 *)__func__, sizeof(__func__) - 1)

struct SourceLocation
{
    String8 file;
    u32     line;
};

#ifndef DOT_SOURCE_LOCATION
#   define DOT_SOURCE_LOCATION DOT_DEBUG
#endif

#if DOT_DEBUG && !DOT_SOURCE_LOCATION
#   error "Debug logs and asserts print source locations: DOT_SOURCE_LOCATION must stay on while DOT_DEBUG is on"
#endif

#if DOT_SOURCE_LOCATION
#   define SourceLocation()            ((SourceLocation){ .file = str8_lit(__FILE__), .line = __LINE__ })
#   define SourceLocationField(field)  SourceLocation field;
#   define SourceLocationInit(field)   .field = { .file = str8_lit(__FILE__), .line = __LINE__ },
#   define SourceLocationGet(field)    (field)
#else
#   define SourceLocation()            ((SourceLocation){ .file = str8_lit(), .line = 0 })
#   define SourceLocationField(field)
#   define SourceLocationInit(field)
#   define SourceLocationGet(field)     SourceLocation()
#endif

internal inline b32
source_location_equal(SourceLocation a, SourceLocation b)
{
    return(a.line == b.line && str8_equal(a.file, b.file));
}

////////////////////////////////////////////////////////////////
//
// Log

typedef i32 LOG_SeverityKind;
enum
{
    LOG_SeverityKind_Debug,
    LOG_SeverityKind_Info,
    LOG_SeverityKind_Warning,
    LOG_SeverityKind_Error,
    LOG_SeverityKind_Fatal,
    LOG_SeverityKind_Assert,
    LOG_SeverityKind_Count,
};

typedef struct LOG_Ctx
{
    b8 initialized;
    b8 stderr_has_color;

    LOG_SeverityKind min_severity;
}LOG_Ctx;

internal void log_init(void);
internal void log_set_min_severity(LOG_SeverityKind min_severity);
internal void log_write_args(LOG_SeverityKind severity, SourceLocation location, String8 condition, char *fmt, FMT_Args args);
internal void log_report_args(char *fmt, FMT_Args args);
internal void log__stacktrace_item(OS_StacktraceItem *item);

#define log_stacktrace() os_stacktrace_walk(0, log__stacktrace_item)

#define log_at(severity, location, condition, fmt, ...) log_write_args((severity), (location), (condition), (fmt), FMT_ARGS(__VA_ARGS__))

#define log_report(fmt, ...)                   log_report_args((fmt), FMT_ARGS(__VA_ARGS__))
#define log_error_at(location, fmt, ...)       log_at(LOG_SeverityKind_Error,   SourceLocationGet(location), str8(), fmt, __VA_ARGS__)
#define log_error(fmt, ...)                    log_error_at(SourceLocation(), fmt, __VA_ARGS__)

#if DOT_DEBUG
#   define log_debug_at(location, fmt, ...)    log_at(LOG_SeverityKind_Debug,   SourceLocationGet(location), str8(), fmt, __VA_ARGS__)
#   define log_info_at(location, fmt, ...)     log_at(LOG_SeverityKind_Info,    SourceLocationGet(location), str8(), fmt, __VA_ARGS__)
#   define log_warning_at(location, fmt, ...)  log_at(LOG_SeverityKind_Warning, SourceLocationGet(location), str8(), fmt, __VA_ARGS__)

#   define log_warning_once(...) \
    do{ \
        local_persist b8 log_once_done_ = false; \
        if(!log_once_done_){ \
            log_once_done_ = true; \
            log_warning(__VA_ARGS__); \
        } \
    }while(0)
#else
#   define log_debug_at(location, ...)         do{ DOT_UNUSED(__VA_ARGS__); }while(0)
#   define log_info_at(location, ...)          do{ DOT_UNUSED(__VA_ARGS__); }while(0)
#   define log_warning_at(location, ...)       do{ DOT_UNUSED(__VA_ARGS__); }while(0)
#   define log_warning_once(...)               do{ DOT_UNUSED(__VA_ARGS__); }while(0)
#endif // !DOT_DEBUG

#define log_debug(...)      log_debug_at(SourceLocation(), __VA_ARGS__)
#define log_info(...)       log_info_at(SourceLocation(), __VA_ARGS__)
#define log_warning(...)    log_warning_at(SourceLocation(), __VA_ARGS__)

////////////////////////////////////////////////////////////////
//
// Assert and fatal error

#define FatalErrorAt(location, fmt, ...) \
do{ \
    log_at(LOG_SeverityKind_Fatal, SourceLocationGet(location), str8(), fmt, __VA_ARGS__); \
    log_stacktrace(); \
    if(os_debugger_attached()){ \
        DEBUG_BREAK; \
    } \
    os_abort(); \
}while(0)

#define FatalError(fmt, ...)    FatalErrorAt(SourceLocation(), fmt, __VA_ARGS__)
#define dot_todo(msg)           FatalError("TODO: " msg)

#if DOT_DEBUG
#   define AssertAt(location, cond, ...) \
    do{ \
        if(!(cond)){ \
            log_at(LOG_SeverityKind_Assert, SourceLocationGet(location), (String8)str8_lit(#cond), "" __VA_ARGS__); \
            log_stacktrace(); \
            if(os_debugger_attached()){ \
                DEBUG_BREAK; \
            } \
        } \
    }while(0)
#else
#   define AssertAt(location, cond, ...)  do{ DOT_UNUSED(cond); }while(0)
#endif // !DOT_DEBUG

#define Assert(cond, ...)       AssertAt(SourceLocation(), cond, __VA_ARGS__)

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
#   define DOT_DebugNameGet(field)          str8_from_cstring((field).buff)
#else
#   define DOT_DebugName32(field)
#   define DOT_DebugName16(field)
#   define DOT_DebugName8(field)
#   define DOT_DebugNameSet(buff, str8)     (void) str8
#   define DOT_DebugNameGet(field)          (str8())
#endif

// (jd) This is mainly used to instrospect into library allocation patterns
#if DOT_DEBUG_ALLOCATORS
internal void *malloc_debug(u64 size, SourceLocation location);
internal void *realloc_debug(void *ptr, u64 new_size, SourceLocation location);
internal void  free_debug(void *ptr, SourceLocation location);
#endif

#endif // !DEBUG_H
