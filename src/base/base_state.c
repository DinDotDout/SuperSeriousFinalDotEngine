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
    RWMutex          arena_rw_mutex;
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
    g_base->arena_rw_mutex = rw_mutex_alloc();
}

internal b32
base_arena_is_tracking(void)
{
    b32 res = g_base && g_base->arena_rw_mutex.handle != 0;
    return(res);
}

internal void
base_arena_track(Arena *arena)
{
    b32 is_tracking = base_arena_is_tracking();
    if(is_tracking){
        RWMutexScope(g_base->arena_rw_mutex, RW_Mode_Write){
            Assert(g_base->arena_count < BASE_ARENA_MAX, "More than {} live arenas", fmt_int(BASE_ARENA_MAX));
            arena->tracked_index = g_base->arena_count;
            g_base->arenas[g_base->arena_count] = arena;
            g_base->arena_count += 1;
        }
    }
}

internal void
base_arena_untrack(Arena *arena)
{
    b32 is_tracking = base_arena_is_tracking();
    b32 is_tracked  = arena->tracked_index >= 0;
    if(is_tracking && is_tracked){
        RWMutexScope(g_base->arena_rw_mutex, RW_Mode_Write){
            i64 index = arena->tracked_index;
            Assert(index < g_base->arena_count && g_base->arenas[index] == arena, "Arena '{}' has a stale tracked index {}", fmt_str8(arena->name), fmt_int(index));
            g_base->arena_count -= 1;
            Arena *moved_arena = g_base->arenas[g_base->arena_count];
            g_base->arenas[index]      = moved_arena;
            moved_arena->tracked_index = index;
            arena->tracked_index       = -1;
        }
    }
}

internal Arena *
base_arena_from_address(void *address)
{
    Arena *res = NULL;
    b32 is_tracking = base_arena_is_tracking();
    if(is_tracking){
        RWMutexScope(g_base->arena_rw_mutex, RW_Mode_Read){
            for(i64 i = 0; i < g_base->arena_count && !res; ++i){
                Arena *arena = g_base->arenas[i];
                b32 is_inside = cast(u8*)address >= arena->base && cast(u8*)address < arena->base + arena->reserved;
                if(is_inside){
                    res = arena;
                }
            }
        }
    }
    return(res);
}

internal i64
base_state_published_index_find(String8 name)
{
    i64 res = -1;
    for(i64 i = 0; i < g_base->published_def_count && res < 0; ++i){
        if(str8_equal(g_base->published_defs[i]->name, name)){
            res = i;
        }
    }
    return(res);
}

internal void
base_state_publish(void)
{
    for EachLinkerSectionItem(BaseStateDef, def){
        i64 published_index = base_state_published_index_find(def->name);
        if(published_index < 0){
            Assert(g_base->published_def_count < BASE_STATE_PUBLISHED_MAX, "More than {} BASE_STATEs", fmt_int(BASE_STATE_PUBLISHED_MAX));
            published_index = g_base->published_def_count;
            g_base->published_def_count += 1;
        }
        g_base->published_defs[published_index] = def;
    }
}

internal b32
base_state_equals(BaseStateDef *old_def, BaseStateDef *new_def)
{
    b32 res = str8_equal(old_def->type_name, new_def->type_name) && old_def->type_size == new_def->type_size;
    b32 is_reflected_in_both = res && old_def->type && new_def->type;
    if(is_reflected_in_both){
        res = rfl_type_same_definition(old_def->type, new_def->type);
    }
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
    RFL_Any   dst   = rfl_any_make(type, value);
    RFL_Any   src   = rfl_any_make(old_def->type, *old_def->address);
    rfl_any_migrate(dst, src);
    *new_def->address = value;
    log_info("{} migrated to the new {} layout ({} -> {} bytes) on arena {}",
             fmt_str8(new_def->name), fmt_str8(new_def->type_name), fmt_int(old_def->type_size), fmt_int(new_def->type_size), fmt_str8(arena->name));
}

internal b32
base_state_adopt(BaseState *old_state)
{
    g_base = old_state;

    i64 def_count = cast(i64)CountOfLinkerSectionItems(BaseStateDef);
    Assert(def_count <= BASE_STATE_PUBLISHED_MAX, "More than {} BASE_STATEs", fmt_int(BASE_STATE_PUBLISHED_MAX));

    i64 old_indices[BASE_STATE_PUBLISHED_MAX];
    i64 def_index = 0;
    for EachLinkerSectionItem(BaseStateDef, def){
        i64           old_index = base_state_published_index_find(def->name);
        BaseStateDef *old_def   = old_index >= 0 ? g_base->published_defs[old_index] : NULL;
        *def->address          = old_def ? *old_def->address : NULL;
        old_indices[def_index] = old_index;
        def_index += 1;
    }

    b32          has_registry    = rfl_g_registry != NULL;
    RFL_Registry registry_before = {0};
    if(has_registry){
        registry_before = rfl_registry_save();
        rfl_types_register();
    }

    Scratch           scratch  = scratch_begin(0, 0);
    RFL_LayoutDiffCtx diff_ctx = rfl_layout_diff_begin(scratch.arena);

    BaseStateDef *migrate_defs[BASE_STATE_PUBLISHED_MAX];
    i64           migrate_old_indices[BASE_STATE_PUBLISHED_MAX];
    i64           migrate_count = 0;
    i64           refused_count = 0;
    def_index = 0;
    for EachLinkerSectionItem(BaseStateDef, def){
        i64           old_index     = old_indices[def_index];
        BaseStateDef *old_def       = old_index >= 0 ? g_base->published_defs[old_index] : NULL;
        b32           has_old_value = old_def && *old_def->address;
        def_index += 1;
        if(has_old_value){
            b32 is_reflected_in_both = has_registry && old_def->type && old_def->type->canonical && def->type;
            RFL_LayoutDiff diff = {0};
            if(is_reflected_in_both){
                diff = rfl_layout_diff(&diff_ctx, old_def->type, def->type, def->name);
            }else{
                diff.is_changed = !base_state_equals(old_def, def);
            }

            for(RFL_LayoutDiffPointee *pointee = diff.first_changed_pointee; pointee; pointee = pointee->next){
                log_error("{} behind {} changed layout, restart to load it", fmt_str8(pointee->type_name), fmt_str8(pointee->path));
            }
            for(RFL_LayoutDiffPointee *pointee = diff.first_unchecked_pointee; pointee; pointee = pointee->next){
                log_info("{} points to {}, which is not reflected, so its layout is not checked on reload", fmt_str8(pointee->path), fmt_str8(pointee->type_name));
            }
            b32 is_migration_refused = diff.is_changed && !base_state_can_migrate(old_def, def);
            if(is_migration_refused){
                log_error("{} changed layout ({} {} bytes, now {} {} bytes), restart to load it",
                          fmt_str8(def->name), fmt_str8(old_def->type_name), fmt_int(old_def->type_size), fmt_str8(def->type_name), fmt_int(def->type_size));
            }
            b32 has_changed_pointee = diff.first_changed_pointee != NULL;
            b32 is_refused          = has_changed_pointee || is_migration_refused;
            if(is_refused){
                refused_count += 1;
            }else if(diff.is_changed){
                migrate_defs[migrate_count]        = def;
                migrate_old_indices[migrate_count] = old_index;
                migrate_count += 1;
            }
        }
    }

    b32 states_compatible = refused_count == 0;
    if(states_compatible){
        for(i64 i = 0; i < migrate_count; ++i){
            BaseStateDef *old_def = g_base->published_defs[migrate_old_indices[i]];
            base_state_migrate(old_def, migrate_defs[i]);
        }
        for EachLinkerSectionItem(BaseStateHook, hook){
            hook->proc();
        }
    }else if(has_registry){
        rfl_registry_restore(registry_before);
    }
    scratch_end(scratch);
    return(states_compatible);
}
