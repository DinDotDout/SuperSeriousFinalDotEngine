#include <link.h>

typedef struct OS_Symbolizer
{
    pid_t    pid;
    FILE    *to_child;
    FILE    *from_child;
    bool     alive;
    sigset_t old_set;
}OS_Symbolizer;

global thread_local char os_linux_exe_path[OS_PATH_MAX];

////////////////////////////////////////////////////////////////
//
// Setup
//
internal String8
os_executable_path(char *buffer, u64 capacity)
{
    i64 len = readlink("/proc/self/exe", buffer, capacity - 1);
    if(len <= 0){
        DOT_WARNING("Could not resolve executable path: %s", strerror(errno));
        return((String8){0});
    }
    buffer[len] = 0;
    return(string8(cast(u8*)buffer, cast(u64)len));
}

////////////////////////////////////////////////////////////////
//
// Memory
//
internal bool
os_commit(void *ptr, u64 size)
{
    if(DOT_UNLIKELY(mprotect(ptr, size, PROT_READ|PROT_WRITE) != 0)){
        DOT_ERROR("Failed to commit memory (errno=%d): %s\n", errno, strerror(errno));
        return(false);
    }
    madvise(ptr, size, MADV_POPULATE_WRITE);
    return(true);
}

// To maximize THP taking effect we must pass in aligned to 2M pages
internal bool
os_commit_large(void *ptr, u64 size)
{
    if(DOT_UNLIKELY(mprotect(ptr, size, PROT_READ|PROT_WRITE) != 0)){
        DOT_ERROR("Failed to commit memory (errno=%d): %s\n", errno, strerror(errno));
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
internal String8
os_symbolizer_line_trim_(char *line)
{
    String8 result = string8_from_cstring(line);
    while(result.size > 0 && (result.str[result.size - 1] == '\n' || result.str[result.size - 1] == '\r')){
        result.size -= 1;
    }
    return(result);
}

internal void
os_symbolizer_location_split_(String8 location, String8 *file, u32 *line)
{
    *file = location;
    *line = 0;
    if(string8_starts_with(location, str8("??"))){
        *file = (String8){0};
        return;
    }
    u64 column_colon = location.size;
    while(column_colon > 0 && location.str[column_colon - 1] != ':'){
        column_colon -= 1;
    }
    if(column_colon == 0){
        return;
    }
    column_colon -= 1;
    u64 line_colon = column_colon;
    while(line_colon > 0 && location.str[line_colon - 1] != ':'){
        line_colon -= 1;
    }
    if(line_colon == 0){
        return;
    }
    line_colon -= 1;
    u32 value = 0;
    for(u64 i = line_colon + 1; i < column_colon; i += 1){
        u8 c = location.str[i];
        if(c < '0' || c > '9'){
            return;
        }
        value = value * 10 + cast(u32)(c - '0');
    }
    *file = string8(location.str, line_colon);
    *line = value;
}

internal void
os_symbolizer_spawn_(OS_Symbolizer *symbolizer)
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

    if(in_pipe[0]  >= 0){ close(in_pipe[0]); }
    if(out_pipe[1] >= 0){ close(out_pipe[1]); }
    if(pid < 0){
        if(in_pipe[1]  >= 0){ close(in_pipe[1]); }
        if(out_pipe[0] >= 0){ close(out_pipe[0]); }
        return;
    }

    symbolizer->pid        = pid;
    symbolizer->to_child   = fdopen(in_pipe[1], "w");
    symbolizer->from_child = fdopen(out_pipe[0], "r");
}

internal void
os_symbolizer_begin_(OS_Symbolizer *symbolizer)
{
    sigset_t pipe_set;
    sigemptyset(&pipe_set);
    sigaddset(&pipe_set, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &pipe_set, &symbolizer->old_set);

    os_symbolizer_spawn_(symbolizer);
    symbolizer->alive = symbolizer->to_child && symbolizer->from_child;
    if(!os_linux_exe_path[0]){
        os_executable_path(os_linux_exe_path, sizeof(os_linux_exe_path));
    }
}

internal void
os_symbolizer_resolve_(OS_Symbolizer *symbolizer, u64 address, OS_StacktraceFrame *frame)
{
    Dl_info info = {0};
    struct link_map *map = NULL;
    if(!dladdr1(cast(void*)address, &info, cast(void**)&map, RTLD_DL_LINKMAP) || !info.dli_fname){
        return;
    }
    char const *module_path = (os_linux_exe_path[0] && map && map->l_name[0] == 0) ? os_linux_exe_path : info.dli_fname;
    os_stacktrace_frame_module_set_(frame, string8_from_cstring(cast(char*)module_path));

    if(symbolizer->alive && map){
        u64 module_address = address - 1 - cast(u64)map->l_addr;
        symbolizer->alive = fprintf(symbolizer->to_child, "\"%s\" 0x%" PRIx64 "\n", module_path, module_address) > 0 && fflush(symbolizer->to_child) == 0;
        char func_line[OS_STACKTRACE_LINE_SIZE];
        char file_line[OS_STACKTRACE_LINE_SIZE];
        while(symbolizer->alive){
            if(!fgets(func_line, sizeof(func_line), symbolizer->from_child)){
                symbolizer->alive = false;
                break;
            }
            if(func_line[0] == '\n'){
                break;
            }
            if(!fgets(file_line, sizeof(file_line), symbolizer->from_child)){
                symbolizer->alive = false;
                break;
            }
            String8 func = os_symbolizer_line_trim_(func_line);
            if(string8_starts_with(func, str8("??"))){
                func = (String8){0};
            }
            String8 file = {0};
            u32     line = 0;
            os_symbolizer_location_split_(os_symbolizer_line_trim_(file_line), &file, &line);
            os_stacktrace_frame_entry_push_(frame, func, file, line);
        }
    }

    if(frame->entry_count == 0 && info.dli_sname){
        os_stacktrace_frame_entry_push_(frame, string8_from_cstring(cast(char*)info.dli_sname), (String8){0}, 0);
    }
}

internal void
os_symbolizer_end_(OS_Symbolizer *symbolizer)
{
    if(symbolizer->to_child){
        fclose(symbolizer->to_child);
    }
    if(symbolizer->from_child){
        fclose(symbolizer->from_child);
    }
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
