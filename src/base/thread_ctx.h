#ifndef THREAD_CTX_H
#define THREAD_CTX_H

typedef struct ThreadCtx
{
  u32 thread_id;

  u32 temp_arena_count;
  Arena **temp_arenas;

  i32 log_nesting_depth;
}ThreadCtx;

// Thread state every loaded image shares through BaseState
typedef struct ThreadCtxShared
{
  u32          thread_id_counter;
  ThreadCtx *(*thread_ctx_get)(void);
}ThreadCtxShared;

BASE_STATE(ThreadCtxShared, g_thread_ctx_shared);

// Only the image that ran base_init uses its storage. Every image caches a pointer to it per
// thread, resolved through ThreadCtxShared.thread_ctx_get on first use
internal thread_local ThreadCtx  t_thread_ctx_storage;
internal thread_local ThreadCtx *t_thread_ctx;

internal ThreadCtx *threadctx_storage_get(void);
internal ThreadCtx *threadctx_current(void);
internal void   threadctx_init(u32 arena_count, u64 arena_size);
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

// Handle to a pthread_rwlock_t / SRWLOCK allocated by os_posix.c / os_windows.c. Any number of
// readers hold it at once, a writer holds it alone
typedef struct RWMutex
{
  u64 handle;
}RWMutex;

// Read is 0 and Write is 1 so a b32 is_write can be passed directly
typedef enum RW_Mode
{
  RW_Mode_Read  = 0,
  RW_Mode_Write = 1,
}RW_Mode;

internal RWMutex rw_mutex_alloc(void);
internal void    rw_mutex_release(RWMutex mutex);
internal void    rw_mutex_lock(RWMutex mutex, RW_Mode mode);
internal void    rw_mutex_unlock(RWMutex mutex, RW_Mode mode);

internal RangeI64 lange_range_from_count(i64 lane_idx, i64 lane_count, i64 total_work);

#define MutexScope(mutex)         DeferLoop(mutex_lock(mutex), mutex_unlock(mutex))
#define RWMutexScope(mutex, mode) DeferLoop(rw_mutex_lock((mutex), (mode)), rw_mutex_unlock((mutex), (mode)))
#endif // !THREAD_CTX_H
