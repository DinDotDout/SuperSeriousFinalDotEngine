internal void
threadctx_init_arenas(u32 arena_count, u64 arena_size)
{
    Assert(t_thread_ctx.temp_arenas == NULL, "Thread {} ctx was already initialized", fmt_uint(t_thread_ctx.thread_id));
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
    t_thread_ctx.temp_arena_count = arena_count;
    t_thread_ctx.temp_arenas      = temp_arenas;
}

internal void
threadctx_init(u32 arena_count, u64 arena_size)
{
    threadctx_init_arenas(arena_count, arena_size);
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
    Arena **temp_arenas = t_thread_ctx.temp_arenas;
    for(u32 i = t_thread_ctx.temp_arena_count; i > 0; --i){
        arena_print_debug(temp_arenas[i - 1]);
        arena_destroy(temp_arenas[i - 1]);
    }
    t_thread_ctx.temp_arenas      = NULL;
    t_thread_ctx.temp_arena_count = 0;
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
        threadctx_init_arenas(THREAD_CTX_DEFAULT_ARENA_COUNT, THREAD_CTX_FALLBACK_ARENA_SIZE);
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
