////////////////////////////////////////////////////////////////
/// BASE_STATE_TYPES

enum
{
    BASE_STATE_PUBLISHED_MAX = 128,
    BASE_ARENA_MAX           = DOT_ENABLED(DOT_TRACK_ARENAS) ? 1024 : 1,
};

struct BaseState
{
    LOG_Ctx          log;
    ExitPointCtx     exit_point;
    ThreadCtxShared  thread_ctx_shared;

    // The def of each BASE_STATE in the image that last published it. They point into that image,
    // which relies on old module copies never being unloaded (hot_reload_load)
    BaseStateDef    *published_defs[BASE_STATE_PUBLISHED_MAX];
    i64              published_def_count;

    Arena           *arenas[BASE_ARENA_MAX];
    i64              arena_count;
    Mutex            arena_mutex;
    b8               has_arena_mutex;
};

////////////////////////////////////////////////////////////////
/// BASE_STATE_FUNCTIONS

internal void
base_init(void)
{
    local_persist BaseState state = {0};
    g_base              = &state;
    g_log               = &state.log;
    g_exit_point        = &state.exit_point;
    g_thread_ctx_shared = &state.thread_ctx_shared;
    g_thread_ctx_shared->thread_ctx_get = threadctx_storage_get;
}

internal void
base_arena_tracking_init(void)
{
    if(!g_base){
        return;
    }
    g_base->arena_mutex     = mutex_alloc();
    g_base->has_arena_mutex = true;
}

internal void
base_arena_lock(void)
{
    if(g_base->has_arena_mutex){
        mutex_lock(g_base->arena_mutex);
    }
}

internal void
base_arena_unlock(void)
{
    if(g_base->has_arena_mutex){
        mutex_unlock(g_base->arena_mutex);
    }
}

internal void
base_arena_track(Arena *arena)
{
    if(!g_base){
        return;
    }
    base_arena_lock();
    Assert(g_base->arena_count < BASE_ARENA_MAX, "More than {} live arenas", fmt_int(BASE_ARENA_MAX));
    g_base->arenas[g_base->arena_count] = arena;
    g_base->arena_count += 1;
    base_arena_unlock();
}

internal void
base_arena_untrack(Arena *arena)
{
    if(!g_base){
        return;
    }
    base_arena_lock();
    for(i64 i = 0; i < g_base->arena_count; ++i){
        if(g_base->arenas[i] == arena){
            g_base->arena_count -= 1;
            g_base->arenas[i] = g_base->arenas[g_base->arena_count];
            break;
        }
    }
    base_arena_unlock();
}

internal Arena *
base_arena_from_address(void *address)
{
    Arena *res = NULL;
    if(!g_base){
        return(res);
    }
    base_arena_lock();
    for(i64 i = 0; i < g_base->arena_count && !res; ++i){
        Arena *arena = g_base->arenas[i];
        b32 is_inside = cast(u8*)address >= arena->base && cast(u8*)address < arena->base + arena->reserved;
        if(is_inside){
            res = arena;
        }
    }
    base_arena_unlock();
    return(res);
}

internal BaseStateDef *
base_state_published_def_find(String8 name)
{
    BaseStateDef *res = NULL;
    for(i64 i = 0; i < g_base->published_def_count && !res; ++i){
        BaseStateDef *published_def = g_base->published_defs[i];
        if(str8_equal(published_def->name, name)){
            res = published_def;
        }
    }
    return(res);
}

internal void
base_state_publish(void)
{
    for EACH_LINKER_SECTION_ITEM(BaseStateDef, def){
        b32 is_replaced = false;
        for(i64 i = 0; i < g_base->published_def_count && !is_replaced; ++i){
            if(str8_equal(g_base->published_defs[i]->name, def->name)){
                g_base->published_defs[i] = def;
                is_replaced = true;
            }
        }
        if(!is_replaced){
            Assert(g_base->published_def_count < BASE_STATE_PUBLISHED_MAX, "More than {} BASE_STATEs", fmt_int(BASE_STATE_PUBLISHED_MAX));
            g_base->published_defs[g_base->published_def_count] = def;
            g_base->published_def_count += 1;
        }
    }
}

internal b32
base_state_same_layout(BaseStateDef *old_def, BaseStateDef *new_def)
{
    b32 res = str8_equal(old_def->type_name, new_def->type_name) && old_def->type_size == new_def->type_size;
    b32 is_reflected_in_both = res && old_def->type && new_def->type;
    if(is_reflected_in_both){
        res = rfl_type_same_definition(old_def->type, new_def->type);
    }
    return(res);
}

internal b32
base_state_is_layout_changed(BaseStateDef *old_def, BaseStateDef *new_def)
{
    b32 res = old_def && *old_def->address && !base_state_same_layout(old_def, new_def);
    return(res);
}

internal b32
base_state_can_migrate(BaseStateDef *old_def, BaseStateDef *new_def)
{
    if(!rfl_g_registry){
        return false;
    }
    b32 is_reflected_in_both = old_def->type && old_def->type->canonical && new_def->type;
    b32 res = is_reflected_in_both && DOT_ENABLED(DOT_TRACK_ARENAS) && base_arena_from_address(*old_def->address);
    return(res);
}

internal void
base_state_migrate(BaseStateDef *old_def, BaseStateDef *new_def)
{
    Arena    *arena = base_arena_from_address(*old_def->address);
    RFL_Type *type  = new_def->type->canonical;
    void     *value = arena_push(arena, type->size, type->align, true);
    RFL_Any   dst   = rfl_any_from_type(type, value);
    RFL_Any   src   = rfl_any_from_type(old_def->type, *old_def->address);
    rfl_any_migrate(dst, src);
    *new_def->address = value;
    log_info("{} migrated to the new {} layout ({} -> {} bytes) on arena {}",
             fmt_str8(new_def->name), fmt_str8(new_def->type_name), fmt_int(old_def->type_size), fmt_int(new_def->type_size), fmt_str8(arena->name));
}

internal b32
base_state_adopt(BaseState *state)
{
    g_base = state;
    for EACH_LINKER_SECTION_ITEM(BaseStateDef, def){
        BaseStateDef *old_def = base_state_published_def_find(def->name);
        *def->address = old_def ? *old_def->address : NULL;
    }

    b32 res = true;
    for EACH_LINKER_SECTION_ITEM(BaseStateDef, def){
        BaseStateDef *old_def    = base_state_published_def_find(def->name);
        b32           is_refused = base_state_is_layout_changed(old_def, def) && !base_state_can_migrate(old_def, def);
        if(is_refused){
            log_error("{} changed layout ({} {} bytes, now {} {} bytes), restart to load it",
                      fmt_str8(def->name), fmt_str8(old_def->type_name), fmt_int(old_def->type_size), fmt_str8(def->type_name), fmt_int(def->type_size));
            res = false;
        }
    }

    if(res){
        if(rfl_g_registry){
            rfl_types_register();
        }
        for EACH_LINKER_SECTION_ITEM(BaseStateDef, def){
            BaseStateDef *old_def = base_state_published_def_find(def->name);
            if(base_state_is_layout_changed(old_def, def)){
                base_state_migrate(old_def, def);
            }
        }
        for EACH_LINKER_SECTION_ITEM(BaseStateHook, hook){
            hook->fn();
        }
    }
    return(res);
}
