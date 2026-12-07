internal void
threadctx_init_arenas(Arena *arena, u32 arena_count, u64 arena_size)
{
    Assert(t_thread_ctx.temp_arenas == NULL && t_thread_ctx.temp_arenas == 0, "Thread {} ctx was already initialized", fmt_uint(t_thread_ctx.thread_id));
    u64 per_arena_memory = arena_size;
    t_thread_ctx.temp_arena_count = arena_count;
    t_thread_ctx.temp_arenas = push_array(arena, Arena*, arena_count);
    for(u8 i = 0; i < t_thread_ctx.temp_arena_count; ++i){
        t_thread_ctx.temp_arenas[i] = arena_create(
            .parent       = arena,
            .reserve_size = per_arena_memory,
            .name         = str8_fmt(arena, "Thread SubArena {}", fmt_uint(i)),
        );
    }
}

internal void
threadctx_init(Arena *arena, u32 arena_count, u64 arena_size)
{
    threadctx_init_arenas(arena, arena_count, arena_size);
    t_thread_ctx.thread_id = ins_atomic_u32_add_eval(&g_thread_id_counter, 1);
}

// For a hot reloaded module: its copy of base shares the host's arenas on this thread
internal void
threadctx_attach(struct ThreadCtx const *ctx)
{
    t_thread_ctx = *ctx;
}

internal void
threadctx_shutdown()
{
    for(u8 i = 0; i < t_thread_ctx.temp_arena_count; ++i){
        arena_print_debug(t_thread_ctx.temp_arenas[i]);
    }
    if(g_backing_fallback){
        arena_destroy(g_backing_fallback);
    }
}

internal u32
threadctx_id()
{
    Assert(t_thread_ctx.thread_id != 0, "Thread ctx not initialized, call threadctx_init on this thread first");
    return t_thread_ctx.thread_id - 1;
}

internal u32
threadctx_count()
{
    Assert(t_thread_ctx.thread_id != 0, "Thread ctx not initialized, call threadctx_init on this thread first");
    return g_thread_id_counter;
}

internal Scratch
scratch_begin(u32 avoid_count, Arena *avoid_arenas[])
{
    b32 thread_ctx_uninitialized = !t_thread_ctx.temp_arenas || t_thread_ctx.temp_arena_count == 0;
    if(thread_ctx_uninitialized){
        g_backing_fallback = arena_create(.reserve_size = THREAD_CTX_DEFAULT_ARENA_COUNT * THREAD_CTX_FALLBACK_ARENA_SIZE + DOT_MB(1), .name = str8("Thread ctx fallback"));
        threadctx_init_arenas(g_backing_fallback, THREAD_CTX_DEFAULT_ARENA_COUNT, THREAD_CTX_FALLBACK_ARENA_SIZE);
        Assert(t_thread_ctx.temp_arenas && t_thread_ctx.temp_arena_count > 0, "Thread context not initialized");
    }

    // (jd) NOTE: Spread memory load on temp arenas
    local_persist thread_local u32 next = 0;
    for(u8 tries = 0; tries < t_thread_ctx.temp_arena_count; ++tries){
        Arena *candidate_temp = t_thread_ctx.temp_arenas[next];
        next = (next + 1) % t_thread_ctx.temp_arena_count;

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
