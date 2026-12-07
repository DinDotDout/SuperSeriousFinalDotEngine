#include <link.h>

enum
{
    OS_SYMBOLIZER_READ_SIZE = 4096,
};

typedef struct OS_Symbolizer
{
    pid_t    pid;
    int      to_child;
    int      from_child;
    b8       process_alive;
    sigset_t old_set;

    u8      exe_path_memory[OS_PATH_MAX];
    String8 exe_path;

    u8  read_buffer[OS_SYMBOLIZER_READ_SIZE];
    i64 read_size;
    i64 read_offset;
}OS_Symbolizer;

////////////////////////////////////////////////////////////////
//
// Setup
//
internal String8
os_executable_path_read(u8 *memory, i64 capacity)
{
    String8 result = {0};
    i64 size = readlink("/proc/self/exe", cast(char*)memory, cast(size_t)capacity);
    if(size <= 0 || size >= capacity){
        log_warning("Could not resolve executable path: {}", fmt_cstr(strerror(errno)));
        return(result);
    }
    result = str8_make(memory, cast(u64)size);
    return(result);
}

internal String8
os_executable_path(Arena *arena)
{
    u8      memory[OS_PATH_MAX];
    String8 path   = os_executable_path_read(memory, sizeof(memory));
    String8 result = str8_copy(arena, path);
    return(result);
}

internal b32
os_debugger_attached(void)
{
    b32     result     = false;
    String8 tracer_tag = str8("TracerPid:");
    u8      memory[1024];
    OS_File file = os_file_open(str8("/proc/self/status"), OS_FileAccessFlag_Read);
    if(!os_file_is_open(file)){
        return(result);
    }
    String8 status = os_file_read_at(file, 0, memory, sizeof(memory));
    os_file_close(file);

    i64 tag_index = str8_find(status, tracer_tag);
    if(tag_index >= 0){
        i64     value_start = tag_index + tracer_tag.size;
        String8 after_tag   = str8_make(status.str + value_start, cast(u64)(status.size - value_start));
        String8 value       = str8_trim_whitespace(after_tag);
        result = value.size > 0 && value.str[0] != '0';
    }
    return(result);
}

////////////////////////////////////////////////////////////////
//
// Memory
//
internal b32
os_commit(void *ptr, u64 size)
{
    if(DOT_UNLIKELY(mprotect(ptr, size, PROT_READ|PROT_WRITE) != 0)){
        FatalError("Failed to commit memory (errno={}): {}", fmt_int(errno), fmt_cstr(strerror(errno)));
        return(false);
    }
    madvise(ptr, size, MADV_POPULATE_WRITE);
    return(true);
}

// To maximize THP taking effect we must pass in aligned to 2M pages
internal b32
os_commit_large(void *ptr, u64 size)
{
    if(DOT_UNLIKELY(mprotect(ptr, size, PROT_READ|PROT_WRITE) != 0)){
        FatalError("Failed to commit memory (errno={}): {}", fmt_int(errno), fmt_cstr(strerror(errno)));
        return(false);
    }
    madvise(ptr, size, MADV_HUGEPAGE);
    madvise(ptr, size, MADV_POPULATE_WRITE);
    return(true);
}

////////////////////////////////////////////////////////////////
//
// Stacktrace
//
internal b32
os_symbolizer_line_read(OS_Symbolizer *symbolizer, String8 *out_line)
{
    for(;;){
        String8 pending = str8_make(symbolizer->read_buffer + symbolizer->read_offset, cast(u64)(symbolizer->read_size - symbolizer->read_offset));
        i64 newline_index = str8_find(pending, str8("\n"));
        if(newline_index >= 0){
            *out_line = str8_make(pending.str, cast(u64)newline_index);
            symbolizer->read_offset += newline_index + 1;
            return(true);
        }
        if(symbolizer->read_offset > 0){
            MEMORY_COPY(symbolizer->read_buffer, pending.str, pending.size);
            symbolizer->read_size   = pending.size;
            symbolizer->read_offset = 0;
        }
        if(symbolizer->read_size == OS_SYMBOLIZER_READ_SIZE){
            *out_line = str8_make(symbolizer->read_buffer, OS_SYMBOLIZER_READ_SIZE);
            symbolizer->read_size = 0;
            return(true);
        }
        u8 *read_at   = symbolizer->read_buffer + symbolizer->read_size;
        i64 read_size = read(symbolizer->from_child, read_at, cast(size_t)(OS_SYMBOLIZER_READ_SIZE - symbolizer->read_size));
        if(read_size < 0 && errno == EINTR){
            continue;
        }
        if(read_size <= 0){
            return(false);
        }
        symbolizer->read_size += read_size;
    }
}

internal b32
os_symbolizer_request_write(OS_Symbolizer *symbolizer, String8 binary_path, u64 binary_offset)
{
    u8         memory[OS_PATH_MAX + 64];
    FMT_Buffer request = fmt_buffer_from_memory(memory, sizeof(memory));
    fmt_to_buffer(&request, "\"{}\" 0x{x}\n", fmt_str8(binary_path), fmt_uint(binary_offset));
    if(fmt_buffer_truncated(request)){
        return(false);
    }
    i64 written_size = 0;
    while(written_size < request.size){
        i64 written = write(symbolizer->to_child, request.data + written_size, cast(size_t)(request.size - written_size));
        if(written < 0 && errno == EINTR){
            continue;
        }
        if(written <= 0){
            return(false);
        }
        written_size += written;
    }
    return(true);
}

// llvm-symbolizer location line: <file>:<line>:<column>, <file> may contain ':'
internal SourceLocation
os_symbolizer_location_split(String8 location)
{
    String8 colon         = str8(":");
    i64     column_colon  = str8_find_last(location, colon);
    String8 before_column = str8_prefix(location, column_colon);
    i64     line_colon    = str8_find_last(before_column, colon);

    SourceLocation result = { .file = location, .line = 0 };
    if(line_colon >= 0){
        String8 line_text = str8_skip(before_column, line_colon + 1);
        result.file = str8_prefix(before_column, line_colon);
        result.line = cast(u32)u64_from_string8(line_text);
    }
    return(result);
}

internal void
os_symbolizer_spawn(OS_Symbolizer *symbolizer)
{
    int in_pipe[2]  = { -1, -1 };
    int out_pipe[2] = { -1, -1 };
    pid_t pid = -1;
    if(pipe(in_pipe) == 0 && pipe(out_pipe) == 0){
        pid = fork();
        if(pid == 0){
            dup2(in_pipe[0], STDIN_FILENO);
            dup2(out_pipe[1], STDOUT_FILENO);
            closefrom(3);
            execlp("llvm-symbolizer", "llvm-symbolizer", "--functions=linkage", "--inlines", "--no-debuginfod", (char*)NULL);
            _exit(127);
        }
    }

    close(in_pipe[0]);
    close(out_pipe[1]);
    if(pid < 0){
        close(in_pipe[1]);
        close(out_pipe[0]);
        return;
    }

    symbolizer->pid        = pid;
    symbolizer->to_child   = in_pipe[1];
    symbolizer->from_child = out_pipe[0];
}

internal void
os_symbolizer_begin(OS_Symbolizer *symbolizer)
{
    sigset_t pipe_set;
    sigemptyset(&pipe_set);
    sigaddset(&pipe_set, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &pipe_set, &symbolizer->old_set);

    symbolizer->to_child   = -1;
    symbolizer->from_child = -1;
    os_symbolizer_spawn(symbolizer);
    symbolizer->process_alive    = symbolizer->to_child >= 0 && symbolizer->from_child >= 0;
    symbolizer->exe_path = os_executable_path_read(symbolizer->exe_path_memory, sizeof(symbolizer->exe_path_memory));
}

internal void
os_symbolizer_resolve(OS_Symbolizer *symbolizer, u64 address, OS_StacktraceFrame *frame)
{
    Dl_info info = {0};
    struct link_map *map = NULL;
    if(!dladdr1(cast(void*)address, &info, cast(void**)&map, RTLD_DL_LINKMAP) || !info.dli_fname){
        return;
    }
    b32     is_executable = symbolizer->exe_path.size > 0 && map && map->l_name[0] == 0;
    frame->binary_path    = is_executable ? symbolizer->exe_path : str8_from_cstring(cast(char*)info.dli_fname);

    if(symbolizer->process_alive && map){
        u64     binary_offset = address - 1 - cast(u64)map->l_addr;
        symbolizer->process_alive = cast(b8)os_symbolizer_request_write(symbolizer, frame->binary_path, binary_offset);
        while(symbolizer->process_alive){
            String8 func_line = {0};
            if(!os_symbolizer_line_read(symbolizer, &func_line)){
                symbolizer->process_alive = false;
                break;
            }
            String8 func_trimmed = str8_trim_whitespace(func_line);
            b32 frame_end = func_trimmed.size == 0;
            if(frame_end){
                break;
            }
            String8 func = os_stacktrace_frame_push_string8(frame, func_trimmed);

            String8 file_line = {0};
            if(!os_symbolizer_line_read(symbolizer, &file_line)){
                symbolizer->process_alive = false;
                break;
            }
            String8        location_text   = str8_trim_whitespace(file_line);
            SourceLocation source_location = os_symbolizer_location_split(location_text);
            String8        file            = os_stacktrace_frame_push_string8(frame, source_location.file);
            os_stacktrace_frame_push_entry(frame, func, file, source_location.line);
        }
    }

    if(frame->entry_count == 0 && info.dli_sname){
        String8 symbol_name = str8_from_cstring(cast(char*)info.dli_sname);
        os_stacktrace_frame_push_entry(frame, symbol_name, str8(), 0);
    }
}

internal void
os_symbolizer_end(OS_Symbolizer *symbolizer)
{
    close(symbolizer->to_child);
    close(symbolizer->from_child);
    if(symbolizer->pid > 0){
        int status;
        waitpid(symbolizer->pid, &status, 0);
    }

    struct timespec no_wait = {0};
    sigset_t pipe_set;
    sigemptyset(&pipe_set);
    sigaddset(&pipe_set, SIGPIPE);
    while(sigtimedwait(&pipe_set, NULL, &no_wait) > 0){}
    pthread_sigmask(SIG_SETMASK, &symbolizer->old_set, NULL);
}
