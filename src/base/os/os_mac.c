#include <mach-o/dyld.h>

////////////////////////////////////////////////////////////////
//
// Setup
//
internal String8
os_executable_path(char *buffer, u64 capacity)
{
    u32 size = cast(u32)capacity;
    if(_NSGetExecutablePath(buffer, &size) != 0){
        DOT_WARNING("Could not resolve executable path, it needs %u bytes", size);
        return((String8){0});
    }
    return(string8_from_cstring(buffer));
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
os_symbolizer_resolve_(u64 address, OS_StacktraceFrame *frame)
{
    Dl_info info = {0};
    if(!dladdr(cast(void*)address, &info)){
        return;
    }
    if(info.dli_fname){
        os_stacktrace_frame_module_set_(frame, string8_from_cstring(cast(char*)info.dli_fname));
    }
    if(info.dli_sname){
        os_stacktrace_frame_entry_push_(frame, string8_from_cstring(cast(char*)info.dli_sname), (String8){0}, 0);
    }
}
