#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>

typedef struct OS_StacktraceSymbol
{
    SYMBOL_INFO info;
    char        name[OS_STACKTRACE_NAME_SIZE];
}OS_StacktraceSymbol;

typedef struct OS_Symbolizer
{
    HANDLE process;
}OS_Symbolizer;

typedef struct OS_MutexEntry OS_MutexEntry;
struct OS_MutexEntry
{
    SRWLOCK        lock;
    OS_MutexEntry *next;
};

// Lock protects arena and free_mutexes
typedef struct OS_Ctx
{
    SRWLOCK        lock;
    Arena         *arena;
    OS_MutexEntry *free_mutexes;

    SRWLOCK stacktrace_lock;
    b8      stacktrace_symbols_initialized;
}OS_Ctx;

BASE_STATE_REGISTER(OS_Ctx, g_os);

////////////////////////////////////////////////////////////////
//
// Setup
//
internal OS_Ctx *
os_ctx_create(void)
{
    Arena  *arena  = arena_create(.name = str8("OS"));
    OS_Ctx *os_ctx = push_struct(arena, OS_Ctx);
    os_ctx->arena  = arena;
    InitializeSRWLock(&os_ctx->lock);
    InitializeSRWLock(&os_ctx->stacktrace_lock);
    return(os_ctx);
}

internal LONG WINAPI
os_exception_handler(EXCEPTION_POINTERS *exception_info)
{
    local_persist volatile u32 handler_entered = 0;
    u32 previous_entered         = ins_atomic_u32_eval_cond_assign(&handler_entered, 1, 0);
    b32 other_exception_handling = previous_entered != 0;
    if(other_exception_handling){
        for(;;){
            Sleep(INFINITE);
        }
    }
    log_error("A fatal exception was received: 0x{0>8X}. The process is terminating.", fmt_uint(exception_info->ExceptionRecord->ExceptionCode));
    log_stacktrace();
    fflush(stdout);
    return(EXCEPTION_CONTINUE_SEARCH);
}

internal void
os_install_handlers(void)
{
    SetUnhandledExceptionFilter(os_exception_handler);
}

internal _Noreturn void
os_abort(void)
{
    fflush(stdout);
    abort();
}

internal String8
os_executable_path(u8 *memory, i64 capacity)
{
    String8 result = {0};
    u32     size = GetModuleFileNameA(NULL, cast(char*)memory, cast(u32)capacity);
    if(size == 0 || size == capacity){
        log_warning("Could not resolve executable path (error={})", fmt_uint(GetLastError()));
        return(result);
    }
    result = str8_make(memory, size);
    return(result);
}

internal b32
os_working_directory_set(String8 path)
{
    Scratch scratch   = scratch_begin(0, 0);
    char   *path_cstr = cstr_from_string8(scratch.arena, path);
    b32     res       = SetCurrentDirectoryA(path_cstr) != 0;
    scratch_end(scratch);
    return(res);
}

internal b32
os_debugger_attached(void)
{
    return(IsDebuggerPresent() != 0);
}

internal b32
os_stderr_color_enable(void)
{
    HANDLE stderr_handle = GetStdHandle(STD_ERROR_HANDLE);
    DWORD  mode          = 0;
    if(!GetConsoleMode(stderr_handle, &mode)){
        return(false);
    }
    return(SetConsoleMode(stderr_handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0);
}

internal b32
os_stdout_color_enable(void)
{
    HANDLE stdout_handle = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD  mode          = 0;
    if(!GetConsoleMode(stdout_handle, &mode)){
        return(false);
    }
    return(SetConsoleMode(stdout_handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0);
}

////////////////////////////////////////////////////////////////
//
// Stacktrace
//
no_inline internal u32
os_stacktrace_capture(void **frames, u32 capacity)
{
    return(CaptureStackBackTrace(2, capacity, frames, NULL));
}

internal void
os_symbolizer_begin(OS_Symbolizer *symbolizer)
{
    AcquireSRWLockExclusive(&g_os->stacktrace_lock);
    symbolizer->process = GetCurrentProcess();
    if(!g_os->stacktrace_symbols_initialized){
        SymSetOptions(SymGetOptions() | SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        SymInitialize(symbolizer->process, NULL, TRUE);
        g_os->stacktrace_symbols_initialized = true;
    }else{
        SymRefreshModuleList(symbolizer->process);
    }
}

internal void
os_symbolizer_push_entry(OS_Symbolizer *symbolizer, OS_StacktraceFrame *frame, u64 lookup, u32 inline_context, b32 inlined)
{
    OS_StacktraceSymbol symbol = {0};
    symbol.info.SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol.info.MaxNameLen   = OS_STACKTRACE_NAME_SIZE;

    IMAGEHLP_LINE64 line_info = {0};
    line_info.SizeOfStruct = sizeof(IMAGEHLP_LINE64);

    u64   symbol_displacement = 0;
    DWORD line_displacement   = 0;
    b32 have_symbol = false;
    b32 have_line   = false;
    if(inlined){
        have_symbol = SymFromInlineContext(symbolizer->process, lookup, inline_context, &symbol_displacement, &symbol.info);
        have_line   = SymGetLineFromInlineContext(symbolizer->process, lookup, inline_context, 0, &line_displacement, &line_info);
    }else{
        have_symbol = SymFromAddr(symbolizer->process, lookup, &symbol_displacement, &symbol.info);
        have_line   = SymGetLineFromAddr64(symbolizer->process, lookup, &line_displacement, &line_info);
    }

    String8 symbol_func =have_symbol ? str8_make(cast(u8*)symbol.info.Name, symbol.info.NameLen) : str8();
    String8 line_file   = have_line ? str8_from_cstring(cast(char*)line_info.FileName) : str8();
    String8 func        = os_stacktrace_frame_push_string8(frame, symbol_func);
    String8 file        = os_stacktrace_frame_push_string8(frame, line_file);
    u32     line        = have_line ? cast(u32)line_info.LineNumber : 0;
    os_stacktrace_frame_push_entry(frame, func, file, line);
}

internal void
os_symbolizer_resolve(OS_Symbolizer *symbolizer, u64 address, OS_StacktraceFrame *frame)
{
    u64 lookup = address - 1;

    HMODULE module_handle = NULL;
    if(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, cast(LPCSTR)address, &module_handle)){
        char    binary_path_memory[OS_PATH_MAX];
        u32     binary_path_size = GetModuleFileNameA(module_handle, binary_path_memory, OS_PATH_MAX);
        String8 binary_path      = str8_make(cast(u8*)binary_path_memory, binary_path_size);
        frame->binary_path = os_stacktrace_frame_push_string8(frame, binary_path);
    }

    u32   inline_count   = SymAddrIncludeInlineTrace(symbolizer->process, lookup);
    DWORD inline_context = 0;
    DWORD frame_index    = 0;
    if(inline_count > 0 && SymQueryInlineTrace(symbolizer->process, lookup, 0, lookup, lookup, &inline_context, &frame_index)){
        for(u32 inline_index = 0; inline_index < inline_count; inline_index += 1){
            os_symbolizer_push_entry(symbolizer, frame, lookup, inline_context + inline_index, true);
        }
    }
    os_symbolizer_push_entry(symbolizer, frame, lookup, 0, false);
}

internal void
os_symbolizer_end(OS_Symbolizer *symbolizer)
{
    DOT_UNUSED(symbolizer);
    ReleaseSRWLockExclusive(&g_os->stacktrace_lock);
}

////////////////////////////////////////////////////////////////
//
// Memory
//
internal void*
os_reserve(u64 size)
{
    return(VirtualAlloc(NULL, size, MEM_RESERVE, PAGE_NOACCESS));
}

// Large pages require SeLockMemoryPrivilege which is not typically
// available in user space, so this falls back to regular reserve.
internal void*
os_reserve_large(u64 size)
{
    return(os_reserve(size));
}

internal b32
os_commit(void *ptr, u64 size)
{
    void *result = VirtualAlloc(ptr, size, MEM_COMMIT, PAGE_READWRITE);
    if(DOT_UNLIKELY(result == NULL)){
        FatalError("Failed to commit memory (error={})", fmt_uint(GetLastError()));
    }
    return(true);
}

// See os_reserve_large
internal b32
os_commit_large(void *ptr, u64 size)
{
    return(os_commit(ptr, size));
}

internal void
os_release(void *ptr, u64 size)
{
    DOT_UNUSED(size);
    VirtualFree(ptr, 0, MEM_RELEASE);
}

////////////////////////////////////////////////////////////////
//
// Files
//
internal OS_File
os_file_open(String8 path, OS_FileAccessFlags flags)
{
    OS_File result = {0};
    u32 access = 0;
    if(flags & OS_FileAccessFlag_Read){
        access |= GENERIC_READ;
    }
    if(flags & OS_FileAccessFlag_Write){
        access |= GENERIC_WRITE;
    }
    b32 create   = (flags & OS_FileAccessFlag_Create) != 0;
    b32 truncate = (flags & OS_FileAccessFlag_Truncate) != 0;
    u32 disposition = OPEN_EXISTING;
    if(create && truncate){
        disposition = CREATE_ALWAYS;
    }else if(create){
        disposition = OPEN_ALWAYS;
    }else if(truncate){
        disposition = TRUNCATE_EXISTING;
    }

    Scratch scratch    = scratch_begin(0, 0);
    char   *path_cstr  = cstr_from_string8(scratch.arena, path);
    HANDLE  handle     = CreateFileA(path_cstr, access, FILE_SHARE_READ, NULL, disposition, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD   open_error = GetLastError();
    if(handle == INVALID_HANDLE_VALUE){
        log_warning("Could not open file {} (error={})", fmt_str8(path), fmt_uint(open_error));
    }else{
        result.handle = cast(u64)handle;
    }
    scratch_end(scratch);
    return(result);
}

internal void
os_file_close(OS_File file)
{
    if(os_file_is_open(file)){
        CloseHandle(cast(HANDLE)file.handle);
    }
}

internal b32
os_file_is_open(OS_File file)
{
    return(file.handle != 0);
}

internal u64
os_file_size(OS_File file)
{
    Assert(os_file_is_open(file));
    LARGE_INTEGER size = {0};
    if(!GetFileSizeEx(cast(HANDLE)file.handle, &size)){
        return(0);
    }
    return(cast(u64)size.QuadPart);
}

internal String8
os_file_read_at(OS_File file, u64 offset, void *dst, u64 size)
{
    Assert(os_file_is_open(file));
    HANDLE handle = cast(HANDLE)file.handle;
    u8 *cursor = dst;
    u64 remaining = size;
    while(remaining > 0){
        u32 chunk = cast(u32)DOT_MIN(remaining, cast(u64)UINT32_MAX);
        OVERLAPPED overlapped = {0};
        overlapped.Offset     = cast(u32)offset;
        overlapped.OffsetHigh = cast(u32)(offset >> 32);
        DWORD read_size = 0;
        if(!ReadFile(handle, cursor, chunk, &read_size, &overlapped) || read_size == 0){
            break;
        }
        cursor    += read_size;
        offset    += read_size;
        remaining -= read_size;
    }
    String8 result = str8_make(dst, size - remaining);
    return(result);
}

internal i64
os_file_write_at(OS_File file, u64 offset, const void *src, u64 size)
{
    Assert(os_file_is_open(file));
    HANDLE handle = cast(HANDLE)file.handle;
    const u8 *cursor = src;
    u64 remaining = size;
    while(remaining > 0){
        u32 chunk = cast(u32)DOT_MIN(remaining, cast(u64)UINT32_MAX);
        OVERLAPPED overlapped = {0};
        overlapped.Offset     = cast(u32)offset;
        overlapped.OffsetHigh = cast(u32)(offset >> 32);
        DWORD write_size = 0;
        if(!WriteFile(handle, cursor, chunk, &write_size, &overlapped) || write_size == 0){
            return(-1);
        }
        cursor    += write_size;
        offset    += write_size;
        remaining -= write_size;
    }
    return(cast(i64)size);
}

internal OS_FileProperties
os_file_properties(String8 path)
{
    OS_FileProperties         result    = {0};
    WIN32_FILE_ATTRIBUTE_DATA data      = {0};
    Scratch                   scratch   = scratch_begin(0, 0);
    char                     *path_cstr = cstr_from_string8(scratch.arena, path);
    b32                       is_found  = GetFileAttributesExA(path_cstr, GetFileExInfoStandard, &data) != 0;
    if(is_found){
        u64 filetime = (cast(u64)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
        result.exists      = true;
        result.size        = (cast(u64)data.nFileSizeHigh << 32) | data.nFileSizeLow;
        result.modified_ns = filetime * 100;
    }
    scratch_end(scratch);
    return(result);
}

internal b32
os_file_delete(String8 path)
{
    Scratch scratch   = scratch_begin(0, 0);
    char   *path_cstr = cstr_from_string8(scratch.arena, path);
    b32     res       = DeleteFileA(path_cstr) != 0;
    scratch_end(scratch);
    return(res);
}

internal b32
os_file_move(String8 src, String8 dst)
{
    Scratch scratch    = scratch_begin(0, 0);
    char   *src_cstr   = cstr_from_string8(scratch.arena, src);
    char   *dst_cstr   = cstr_from_string8(scratch.arena, dst);
    b32     res        = MoveFileExA(src_cstr, dst_cstr, MOVEFILE_REPLACE_EXISTING) != 0;
    DWORD   move_error = GetLastError();
    if(!res){
        log_warning("Could not move {} to {} (error={})", fmt_str8(src), fmt_str8(dst), fmt_uint(move_error));
    }
    scratch_end(scratch);
    return(res);
}

internal b32
os_directory_create_if_not_exists(String8 path)
{
    Scratch scratch      = scratch_begin(0, 0);
    char   *path_cstr    = cstr_from_string8(scratch.arena, path);
    b32     is_created   = CreateDirectoryA(path_cstr, NULL) != 0;
    DWORD   create_error = GetLastError();
    b32     res          = is_created || create_error == ERROR_ALREADY_EXISTS;
    if(!res){
        log_warning("Failed to create directory {} (error={})", fmt_str8(path), fmt_uint(create_error));
    }
    scratch_end(scratch);
    return(res);
}

////////////////////////////////////////////////////////////////
//
// Time
//
internal u64
os_time_ns_from_counter(u64 counter)
{
    local_persist u64 freq = 0;
    if(freq == 0){
        LARGE_INTEGER value;
        QueryPerformanceFrequency(&value);
        freq = cast(u64)value.QuadPart;
    }
    return((counter / freq) * SEC_TO_NS(1) + (counter % freq) * SEC_TO_NS(1) / freq);
}

internal u64
os_time_ns(void)
{
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    u64 ticks = cast(u64)counter.QuadPart;
    return(os_time_ns_from_counter(ticks));
}

////////////////////////////////////////////////////////////////
//
// Process
//
internal FILE*
os_popen(String8 cmd, OS_FileAccessFlags flags)
{
    Assert(flags == OS_FileAccessFlag_Read || flags == OS_FileAccessFlag_Write, "popen pipes are read only or write only");
    Scratch scratch  = scratch_begin(0, 0);
    char   *cmd_cstr = cstr_from_string8(scratch.arena, cmd);
    FILE   *res      = _popen(cmd_cstr, flags == OS_FileAccessFlag_Write ? "w" : "r");
    scratch_end(scratch);
    return(res);
}

internal i32
os_pclose(FILE *stream)
{
    return(_pclose(stream));
}

////////////////////////////////////////////////////////////////
//
// Dynamic library
//
internal void*
os_library_open(String8 path)
{
    Scratch scratch   = scratch_begin(0, 0);
    char   *path_cstr = cstr_from_string8(scratch.arena, path);
    void   *library   = cast(void*)LoadLibraryA(path_cstr);
    scratch_end(scratch);
    return(library);
}

internal void*
os_library_symbol(void *library, String8 name)
{
    Scratch scratch   = scratch_begin(0, 0);
    char   *name_cstr = cstr_from_string8(scratch.arena, name);
    void   *symbol    = cast(void*)GetProcAddress(cast(HMODULE)library, name_cstr);
    scratch_end(scratch);
    return(symbol);
}

internal void
os_library_close(void *library)
{
    FreeLibrary(cast(HMODULE)library);
}

internal b32
os_library_is_loaded(String8 name)
{
    Scratch scratch   = scratch_begin(0, 0);
    char   *name_cstr = cstr_from_string8(scratch.arena, name);
    b32     res       = GetModuleHandleA(name_cstr) != NULL;
    scratch_end(scratch);
    return(res);
}

////////////////////////////////////////////////////////////////
//
// Mutex
//
internal Mutex
mutex_alloc(void)
{
    AcquireSRWLockExclusive(&g_os->lock);
    OS_MutexEntry *entry = g_os->free_mutexes;
    if(entry){
        g_os->free_mutexes = entry->next;
    }else{
        entry = push_struct(g_os->arena, OS_MutexEntry);
    }
    ReleaseSRWLockExclusive(&g_os->lock);

    MemoryZeroStruct(entry);
    InitializeSRWLock(&entry->lock);
    Mutex result = { .handle = cast(u64)entry };
    return(result);
}

internal void
mutex_release(Mutex mutex)
{
    OS_MutexEntry *entry = cast(OS_MutexEntry*)mutex.handle;
    AcquireSRWLockExclusive(&g_os->lock);
    entry->next = g_os->free_mutexes;
    g_os->free_mutexes = entry;
    ReleaseSRWLockExclusive(&g_os->lock);
}

internal void
mutex_lock(Mutex mutex)
{
    OS_MutexEntry *entry = cast(OS_MutexEntry*)mutex.handle;
    AcquireSRWLockExclusive(&entry->lock);
}

internal void
mutex_unlock(Mutex mutex)
{
    OS_MutexEntry *entry = cast(OS_MutexEntry*)mutex.handle;
    ReleaseSRWLockExclusive(&entry->lock);
}

////////////////////////////////////////////////////////////////
//
// RWMutex
//
internal RWMutex
rw_mutex_alloc(void)
{
    Mutex   mutex  = mutex_alloc();
    RWMutex result = { .handle = mutex.handle };
    return(result);
}

internal void
rw_mutex_release(RWMutex mutex)
{
    Mutex exclusive_mutex = { .handle = mutex.handle };
    mutex_release(exclusive_mutex);
}

internal void
rw_mutex_lock(RWMutex mutex, RW_Mode mode)
{
    OS_MutexEntry *entry = cast(OS_MutexEntry*)mutex.handle;
    if(mode == RW_Mode_Write){
        AcquireSRWLockExclusive(&entry->lock);
    }else{
        AcquireSRWLockShared(&entry->lock);
    }
}

internal void
rw_mutex_unlock(RWMutex mutex, RW_Mode mode)
{
    OS_MutexEntry *entry = cast(OS_MutexEntry*)mutex.handle;
    if(mode == RW_Mode_Write){
        ReleaseSRWLockExclusive(&entry->lock);
    }else{
        ReleaseSRWLockShared(&entry->lock);
    }
}
