#ifndef THREAD_CTX_H
#define THREAD_CTX_H

#ifndef THREAD_CTX_DEFAULT_ARENA_COUNT
#   define THREAD_CTX_DEFAULT_ARENA_COUNT 2
#endif
#ifndef THREAD_CTX_FALLBACK_ARENA_SIZE
#   define THREAD_CTX_FALLBACK_ARENA_SIZE DOT_MB(64)
#endif

typedef struct ThreadCtx
{
    u32 thread_id;

    u32 temp_arena_count;
    Arena **temp_arenas;
}ThreadCtx;

internal thread_local ThreadCtx t_thread_ctx = {0};
global u32 g_thread_id_counter;

global Arena *g_backing_fallback;

internal void   threadctx_init(Arena *arena, u32 arena_count, u64 arena_size);
internal void   threadctx_attach(struct ThreadCtx const *ctx);
internal void   threadctx_destroy();
internal u32    threadctx_id();
internal u32    threadctx_count();

//////////////////////////////////////////////////////////
// This is supposed to be restored with scratch_end before function exit.
// avoid is a list of arenas we want to compare the thread arenas to in case
// our function recieves a temp as parameter.

typedef TempArena Scratch;
internal Scratch    scratch_begin(u32 count, Arena *avoid_arenas[]);
internal void       scratch_end(TempArena temp);

// Handle to a pthread_mutex_t / SRWLOCK allocated by os_posix.c / os_windows.c
typedef struct Mutex
{
    u64 handle;
}Mutex;

internal Mutex  mutex_alloc(void);
internal void   mutex_release(Mutex mutex);
internal void   mutex_lock(Mutex mutex);
internal void   mutex_unlock(Mutex mutex);

#define MUTEX_SCOPE(mutex) DEFER_LOOP(mutex_lock(mutex), mutex_unlock(mutex))
#endif // !THREAD_CTX_H
