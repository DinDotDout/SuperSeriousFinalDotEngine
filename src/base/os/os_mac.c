#include <mach-o/dyld.h>
#include <sys/sysctl.h>

////////////////////////////////////////////////////////////////
//
// Setup
//
internal String8
os_executable_path(Arena *arena)
{
    String8 result = {0};
    char    memory[OS_PATH_MAX];
    u32     size = OS_PATH_MAX;
    if(_NSGetExecutablePath(memory, &size) != 0){
        log_warning("Could not resolve executable path, it needs {} bytes", fmt_uint(size));
        return(result);
    }
    String8 path = str8_from_cstring(memory);
    result = str8_copy(arena, path);
    return(result);
}

internal bool
os_debugger_attached(void)
{
    i32 mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid() };
    struct kinfo_proc info = {0};
    size_t info_size = sizeof(info);
    if(sysctl(mib, ArrayCount(mib), &info, &info_size, NULL, 0) != 0){
        return(false);
    }
    return((info.kp_proc.p_flag & P_TRACED) != 0);
}

////////////////////////////////////////////////////////////////
//
// Memory
//
internal bool
os_commit(void *ptr, u64 size)
{
    if(DOT_UNLIKELY(mprotect(ptr, size, PROT_READ|PROT_WRITE) != 0)){
        FatalError("Failed to commit memory (errno={}): {}", fmt_int(errno), fmt_cstr(strerror(errno)));
        return(false);
    }
    return(true);
}

// macOS has no user space large pages for anonymous memory
internal bool
os_commit_large(void *ptr, u64 size)
{
    return(os_commit(ptr, size));
}

////////////////////////////////////////////////////////////////
//
// Stacktrace
//

internal void
os_symbolizer_begin(OS_Symbolizer *symbolizer)
{
    DOT_UNUSED(symbolizer);
}

internal void
os_symbolizer_end(OS_Symbolizer *symbolizer)
{
    DOT_UNUSED(symbolizer);
}

internal void
os_symbolizer_resolve(OS_Symbolizer *symbolizer, u64 address, OS_StacktraceFrame *frame)
{
    DOT_UNUSED(symbolizer);
    Dl_info info = {0};
    if(!dladdr(cast(void*)address, &info)){
        return;
    }
    if(info.dli_fname){
        frame->binary_path = str8_from_cstring(cast(char*)info.dli_fname);
    }
    if(info.dli_sname){
        String8 symbol_name = str8_from_cstring(cast(char*)info.dli_sname);
        os_stacktrace_frame_push_entry(frame, symbol_name, str8(), 0);
    }
}
