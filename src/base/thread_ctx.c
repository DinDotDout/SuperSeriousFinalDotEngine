internal ThreadCtx *
threadctx_storage_get(void)
{
  return(&t_thread_ctx_storage);
}

internal ThreadCtx *
threadctx_current(void)
{
  if(!t_thread_ctx){
    t_thread_ctx = g_thread_ctx_shared->thread_ctx_get();
  }
  return(t_thread_ctx);
}

internal void
threadctx_init_arenas(u32 arena_count, u64 arena_size)
{
  ThreadCtx *thread_ctx = threadctx_current();
  Assert(thread_ctx->temp_arenas == NULL, "Thread {} ctx was already initialized", fmt_uint(thread_ctx->thread_id));
  Assert(arena_count > 0, "A thread ctx needs at least one temp arena");
  Arena **temp_arenas = NULL;
  for(u32 i = 0; i < arena_count; ++i){
    Arena *temp_arena = arena_create(.reserve_size = arena_size);
    temp_arena->name  = str8_fmt(temp_arena, "Thread temp arena {}", fmt_uint(i));
    if(i == 0){
      temp_arenas = push_array(temp_arena, Arena*, arena_count);
    }
    temp_arenas[i] = temp_arena;
  }
  thread_ctx->temp_arena_count = arena_count;
  thread_ctx->temp_arenas      = temp_arenas;
}

internal void
threadctx_init(u32 arena_count, u64 arena_size)
{
  threadctx_init_arenas(arena_count, arena_size);
  ThreadCtx *thread_ctx = threadctx_current();
  thread_ctx->thread_id = ins_atomic_u32_add_eval(&g_thread_ctx_shared->thread_id_counter, 1);
}

internal void
threadctx_shutdown()
{
  ThreadCtx *thread_ctx = threadctx_current();
  Arena **temp_arenas = thread_ctx->temp_arenas;
  for(u32 i = thread_ctx->temp_arena_count; i > 0; --i){
    arena_print_debug(temp_arenas[i - 1]);
    arena_destroy(temp_arenas[i - 1]);
  }
  thread_ctx->temp_arenas      = NULL;
  thread_ctx->temp_arena_count = 0;
}

internal u32
threadctx_id()
{
  ThreadCtx *thread_ctx = threadctx_current();
  Assert(thread_ctx->thread_id != 0, "Thread ctx not initialized, call threadctx_init on this thread first");
  return thread_ctx->thread_id - 1;
}

internal u32
threadctx_count()
{
  ThreadCtx *thread_ctx = threadctx_current();
  Assert(thread_ctx->thread_id != 0, "Thread ctx not initialized, call threadctx_init on this thread first");
  return g_thread_ctx_shared->thread_id_counter;
}

internal RangeI64
lane_range_from_count(i64 lane_idx, i64 lane_count, i64 total_work)
{
  Assert(lane_count > 0);
  i64 lane_work = total_work / lane_count;
  i64 remainder = total_work % lane_count;

  // Distribute remaining work equally on lanes
  i64 lane_remainder = cast(i64)(lane_idx < remainder);

  // Account for distributted work by adding all the remainders from prev lanes
  RangeI64 rng = {0};
  rng.first = lane_idx * lane_work + Min(lane_idx, remainder);
  rng.opl   = rng.first + lane_work + lane_remainder;
  return(rng);
}

internal Scratch
scratch_begin(u32 avoid_count, Arena *avoid_arenas[])
{
  ThreadCtx *thread_ctx = threadctx_current();
  Assert(thread_ctx->temp_arena_count > 0, "Thread ctx not initialized, call threadctx_init on this thread first");

  // (jd) NOTE: Spread memory load on temp arenas
  local_persist thread_local u32 next = 0;
  for(u8 tries = 0; tries < thread_ctx->temp_arena_count; ++tries){
    Arena *candidate_temp = thread_ctx->temp_arenas[next];
    next = (next + 1) % thread_ctx->temp_arena_count;

    b32 collision = false;
    for(u32 i = 0; i < avoid_count; ++i){
      Arena *arena = avoid_arenas[i];
      if(candidate_temp == arena){
        collision = true;
        break;
      }
    }

    if(!collision){
      return temp_arena_start(candidate_temp);
    }
  }

  FatalError("Could not find non-colliding TempArena. Try increasing temp_arena_count to match max number of arena parameters");
}

internal void
scratch_end(TempArena temp)
{
  temp_arena_restore(temp);
}
