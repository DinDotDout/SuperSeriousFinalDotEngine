#include <errno.h>
#include <signal.h>
#include <time.h>
#include <fcntl.h>
#include <execinfo.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <dlfcn.h> // Needs _GNU_SOURCE
#include <unistd.h>
#include <pthread.h>

typedef struct OS_MutexEntry OS_MutexEntry;
struct OS_MutexEntry
{
    pthread_mutex_t mutex;
    OS_MutexEntry  *next;
};

typedef struct OS_RWMutexEntry OS_RWMutexEntry;
struct OS_RWMutexEntry
{
    pthread_rwlock_t rw_lock;
    OS_RWMutexEntry *next;
};

// Lock protects arena, free_mutexes and free_rw_mutexes
typedef struct OS_Ctx
{
    Arena           *arena;
    pthread_mutex_t  lock;
    OS_MutexEntry   *free_mutexes;
    OS_RWMutexEntry *free_rw_mutexes;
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
    pthread_mutex_init(&os_ctx->lock, NULL);
    return(os_ctx);
}

internal void
os_signal_handler(int sig, siginfo_t *_info, void *_arg)
{
    DOT_UNUSED(_info, _arg);
    local_persist volatile u32 handler_entered = 0;
    u32 previous_entered      = ins_atomic_u32_eval_cond_assign(&handler_entered, 1, 0);
    b32 other_signal_handling = previous_entered != 0;
    if(other_signal_handling){
        for(;;){
            sleep(UINT32_MAX);
        }
    }
    log_error("A fatal signal was received: {} ({}). The process is terminating.", fmt_cstr(strsignal(sig)), fmt_int(sig));
    log_stacktrace();
    fflush(stdout);
    raise(sig);
}

internal void
os_install_handlers(void)
{
    struct sigaction handler = { .sa_sigaction = os_signal_handler, .sa_flags = SA_SIGINFO | SA_RESETHAND, };
    sigfillset(&handler.sa_mask);
    sigaction(SIGILL, &handler, NULL);
    sigaction(SIGTRAP, &handler, NULL);
    sigaction(SIGABRT, &handler, NULL);
    sigaction(SIGFPE, &handler, NULL);
    sigaction(SIGBUS, &handler, NULL);
    sigaction(SIGSEGV, &handler, NULL);
    sigaction(SIGQUIT, &handler, NULL);
}

internal _Noreturn void
os_abort(void)
{
    signal(SIGABRT, SIG_DFL);
    fflush(stdout);
    abort();
}

internal b32
os_working_directory_set(String8 path)
{
    Scratch scratch   = scratch_begin(0, 0);
    char   *path_cstr = cstr_from_string8(scratch.arena, path);
    b32     res       = chdir(path_cstr) == 0;
    scratch_end(scratch);
    return(res);
}

internal b32
os_stderr_color_enable(void)
{
    return(isatty(STDERR_FILENO) == 1);
}

internal b32
os_stdout_color_enable(void)
{
    return(isatty(STDOUT_FILENO) == 1);
}

////////////////////////////////////////////////////////////////
//
// Stacktrace

no_inline internal u32
os_stacktrace_capture(void **frames, u32 capacity)
{
    void *all[OS_STACKTRACE_MAX_FRAMES + 2];
    u32 max_count = DOT_MIN(capacity, cast(u32)OS_STACKTRACE_MAX_FRAMES) + 2;
    int count = backtrace(all, cast(int)max_count);
    u32 result = 0;
    for(int i = 2; i < count; i += 1){
        frames[result] = all[i];
        result += 1;
    }
    return(result);
}

////////////////////////////////////////////////////////////////
//
// Memory
//
internal void*
os_reserve(u64 size)
{
    void *result = mmap(NULL, size, PROT_NONE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    if(DOT_UNLIKELY(result == MAP_FAILED)){
        result = NULL;
    }
    return(result);
}

// Large pages in user space only work through THP, so this does the same as os_reserve
internal void*
os_reserve_large(u64 size)
{
    return(os_reserve(size));
}

internal void
os_release(void *ptr, u64 size)
{
    munmap(ptr, size);
}

////////////////////////////////////////////////////////////////
//
// Files
//
internal OS_File
os_file_open(String8 path, OS_FileAccessFlags flags)
{
    OS_File result = {0};
    b32 read  = (flags & OS_FileAccessFlag_Read) != 0;
    b32 write = (flags & OS_FileAccessFlag_Write) != 0;
    int open_flags = O_CLOEXEC;
    if(read && write){
        open_flags |= O_RDWR;
    }else if(write){
        open_flags |= O_WRONLY;
    }else{
        open_flags |= O_RDONLY;
    }
    if(flags & OS_FileAccessFlag_Create){
        open_flags |= O_CREAT;
    }
    if(flags & OS_FileAccessFlag_Truncate){
        open_flags |= O_TRUNC;
    }

    Scratch scratch   = scratch_begin(0, 0);
    char   *path_cstr = cstr_from_string8(scratch.arena, path);
    int     fd        = open(path_cstr, open_flags, 0644);
    if(fd < 0){
        log_warning("Could not open file {}: {}", fmt_str8(path), fmt_cstr(strerror(errno)));
    }
    b32 opened_on_stdin_fd = fd == 0;
    if(opened_on_stdin_fd){
        int moved_fd = fcntl(fd, F_DUPFD_CLOEXEC, 1);
        if(moved_fd < 0){
            log_warning("Could not move file {} off fd 0: {}", fmt_str8(path), fmt_cstr(strerror(errno)));
        }
        close(fd);
        fd = moved_fd;
    }
    if(fd >= 0){
        result.handle = cast(u64)fd;
    }
    scratch_end(scratch);
    return(result);
}

internal void
os_file_close(OS_File file)
{
    if(os_file_is_open(file)){
        close(cast(int)file.handle);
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
    struct stat st;
    if(fstat(cast(int)file.handle, &st) != 0){
        return(0);
    }
    return(cast(u64)st.st_size);
}

internal String8
os_file_read_at(OS_File file, u64 offset, void *dst, u64 size)
{
    Assert(os_file_is_open(file));
    int fd = cast(int)file.handle;
    u8 *cursor = dst;
    u64 remaining = size;
    while(remaining > 0){
        i64 read_size = pread(fd, cursor, remaining, offset);
        if(read_size < 0 && errno == EINTR){
            continue;
        }
        if(read_size <= 0){
            break;
        }
        cursor    += read_size;
        offset    += cast(u64)read_size;
        remaining -= cast(u64)read_size;
    }
    String8 result = str8_make(dst, size - remaining);
    return(result);
}

internal i64
os_file_write_at(OS_File file, u64 offset, const void *src, u64 size)
{
    Assert(os_file_is_open(file));
    int fd = cast(int)file.handle;
    const u8 *cursor = src;
    u64 remaining = size;
    while(remaining > 0){
        i64 write_size = pwrite(fd, cursor, remaining, offset);
        if(write_size < 0 && errno == EINTR){
            continue;
        }
        if(write_size <= 0){
            return(-1);
        }
        cursor    += write_size;
        offset    += cast(u64)write_size;
        remaining -= cast(u64)write_size;
    }
    return(cast(i64)size);
}

internal OS_FileProperties
os_file_properties(String8 path)
{
    OS_FileProperties result = {0};
    struct stat       st;
    Scratch           scratch   = scratch_begin(0, 0);
    char             *path_cstr = cstr_from_string8(scratch.arena, path);
    b32               is_found  = stat(path_cstr, &st) == 0;
    if(is_found){
#if DOT_OS_MAC
        struct timespec modified = st.st_mtimespec;
#else
        struct timespec modified = st.st_mtim;
#endif
        result.exists      = true;
        result.size        = cast(u64)st.st_size;
        result.modified_ns = SEC_TO_NS(cast(u64)modified.tv_sec) + cast(u64)modified.tv_nsec;
    }
    scratch_end(scratch);
    return(result);
}

internal b32
os_file_delete(String8 path)
{
    Scratch scratch   = scratch_begin(0, 0);
    char   *path_cstr = cstr_from_string8(scratch.arena, path);
    b32     res       = unlink(path_cstr) == 0;
    scratch_end(scratch);
    return(res);
}

internal b32
os_file_move(String8 src, String8 dst)
{
    Scratch scratch    = scratch_begin(0, 0);
    char   *src_cstr   = cstr_from_string8(scratch.arena, src);
    char   *dst_cstr   = cstr_from_string8(scratch.arena, dst);
    b32     res        = rename(src_cstr, dst_cstr) == 0;
    int     move_errno = errno;
    if(!res){
        log_warning("Could not move {} to {}: {}", fmt_str8(src), fmt_str8(dst), fmt_cstr(strerror(move_errno)));
    }
    scratch_end(scratch);
    return(res);
}

internal b32
os_directory_create_if_not_exists(String8 path)
{
    Scratch scratch     = scratch_begin(0, 0);
    char   *path_cstr   = cstr_from_string8(scratch.arena, path);
    b32     is_created  = mkdir(path_cstr, 0755) == 0;
    int     mkdir_errno = errno;
    b32 res = is_created || mkdir_errno == EEXIST;
    if(!res){
        log_warning("Failed to create directory {}: {}", fmt_str8(path), fmt_cstr(strerror(mkdir_errno)));
    }
    scratch_end(scratch);
    return(res);
}

////////////////////////////////////////////////////////////////
//
// Time
//
internal u64
os_time_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return(cast(u64)ts.tv_sec * SEC_TO_NS(1) + cast(u64)ts.tv_nsec);
}

internal u64
os_time_ns_from_counter(u64 counter)
{
    return(counter);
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
    FILE   *res      = popen(cmd_cstr, flags == OS_FileAccessFlag_Write ? "w" : "r");
    scratch_end(scratch);
    return(res);
}

internal i32
os_pclose(FILE *stream)
{
    i32 status = pclose(stream);
    if(status == -1){
        return(-1);
    }
    return(WIFEXITED(status) ? WEXITSTATUS(status) : -1);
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
    void   *library   = dlopen(path_cstr, RTLD_LAZY | RTLD_LOCAL);
    scratch_end(scratch);
    return(library);
}

internal void*
os_library_symbol(void *library, String8 name)
{
    Scratch scratch   = scratch_begin(0, 0);
    char   *name_cstr = cstr_from_string8(scratch.arena, name);
    void   *symbol    = dlsym(library, name_cstr);
    scratch_end(scratch);
    return(symbol);
}

internal void
os_library_close(void *library)
{
    dlclose(library);
}

internal b32
os_library_is_loaded(String8 name)
{
    Scratch scratch   = scratch_begin(0, 0);
    char   *name_cstr = cstr_from_string8(scratch.arena, name);
    void   *library   = dlopen(name_cstr, RTLD_NOW | RTLD_NOLOAD);
    if(library){
        dlclose(library);
    }
    scratch_end(scratch);
    return(library != NULL);
}

////////////////////////////////////////////////////////////////
//
// Mutex
//
internal Mutex
mutex_alloc(void)
{
    pthread_mutex_lock(&g_os->lock);
    OS_MutexEntry *entry = g_os->free_mutexes;
    if(entry){
        g_os->free_mutexes = entry->next;
    }else{
        entry = push_struct(g_os->arena, OS_MutexEntry);
    }
    pthread_mutex_unlock(&g_os->lock);

    MemoryZeroStruct(entry);
    pthread_mutex_init(&entry->mutex, NULL);
    Mutex result = { .handle = cast(u64)entry };
    return(result);
}

internal void
mutex_release(Mutex mutex)
{
    OS_MutexEntry *entry = cast(OS_MutexEntry*)mutex.handle;
    pthread_mutex_destroy(&entry->mutex);

    pthread_mutex_lock(&g_os->lock);
    entry->next = g_os->free_mutexes;
    g_os->free_mutexes = entry;
    pthread_mutex_unlock(&g_os->lock);
}

internal void
mutex_lock(Mutex mutex)
{
    OS_MutexEntry *entry = cast(OS_MutexEntry*)mutex.handle;
    pthread_mutex_lock(&entry->mutex);
}

internal void
mutex_unlock(Mutex mutex)
{
    OS_MutexEntry *entry = cast(OS_MutexEntry*)mutex.handle;
    pthread_mutex_unlock(&entry->mutex);
}

////////////////////////////////////////////////////////////////
//
// RWMutex
//
internal RWMutex
rw_mutex_alloc(void)
{
    pthread_mutex_lock(&g_os->lock);
    OS_RWMutexEntry *entry = g_os->free_rw_mutexes;
    if(entry){
        g_os->free_rw_mutexes = entry->next;
    }else{
        entry = push_struct(g_os->arena, OS_RWMutexEntry);
    }
    pthread_mutex_unlock(&g_os->lock);

    MemoryZeroStruct(entry);
    pthread_rwlock_init(&entry->rw_lock, NULL);
    RWMutex result = { .handle = cast(u64)entry };
    return(result);
}

internal void
rw_mutex_release(RWMutex mutex)
{
    OS_RWMutexEntry *entry = cast(OS_RWMutexEntry*)mutex.handle;
    pthread_rwlock_destroy(&entry->rw_lock);

    pthread_mutex_lock(&g_os->lock);
    entry->next = g_os->free_rw_mutexes;
    g_os->free_rw_mutexes = entry;
    pthread_mutex_unlock(&g_os->lock);
}

internal void
rw_mutex_lock(RWMutex mutex, RW_Mode mode)
{
    OS_RWMutexEntry *entry = cast(OS_RWMutexEntry*)mutex.handle;
    if(mode == RW_Mode_Write){
        pthread_rwlock_wrlock(&entry->rw_lock);
    }else{
        pthread_rwlock_rdlock(&entry->rw_lock);
    }
}

internal void
rw_mutex_unlock(RWMutex mutex, RW_Mode mode)
{
    DOT_UNUSED(mode);
    OS_RWMutexEntry *entry = cast(OS_RWMutexEntry*)mutex.handle;
    pthread_rwlock_unlock(&entry->rw_lock);
}
