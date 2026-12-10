////////////////////////////////////////////////////////////////
/// BASE_STATE_TYPES

enum
{
    BASE_STATE_SLOT_MAX = 128,
    BASE_ARENA_MAX      = DOT_ENABLED(DOT_TRACK_ARENAS) ? 1024 : 1,
};

// The last published value of one BASE_STATE. type is the publishing image's reflection of the
// state's type, NULL unless it was declared with BASE_STATE_REFLECTED
typedef struct BaseStateSlot
{
    String8   name;
    void     *value;
    String8   type_name;
    i64       type_size;
    RFL_Type *type;
}BaseStateSlot;

struct BaseState
{
    LOG_Ctx          log;
    ExitPointCtx     exit_point;
    ThreadCtxShared  thread_ctx_shared;

    BaseStateSlot    slots[BASE_STATE_SLOT_MAX];
    i64              slot_count;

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

internal BaseStateSlot *
base_state_slot_find(String8 name)
{
    BaseStateSlot *res = NULL;
    for(i64 i = 0; i < g_base->slot_count && !res; ++i){
        BaseStateSlot *slot = &g_base->slots[i];
        if(str8_equal(slot->name, name)){
            res = slot;
        }
    }
    return(res);
}

internal void
base_state_publish(void)
{
    for EACH_LINKER_SECTION_ITEM(BaseStateDef, def){
        BaseStateSlot *slot = base_state_slot_find(def->name);
        if(!slot){
            Assert(g_base->slot_count < BASE_STATE_SLOT_MAX, "More than {} BASE_STATEs", fmt_int(BASE_STATE_SLOT_MAX));
            slot       = &g_base->slots[g_base->slot_count];
            slot->name = def->name;
            g_base->slot_count += 1;
        }
        slot->value     = *def->address;
        slot->type_name = def->type_name;
        slot->type_size = def->type_size;
        slot->type      = def->type;
    }
}

internal b32
base_state_same_layout(BaseStateSlot *slot, BaseStateDef *def)
{
    b32 res = str8_equal(slot->type_name, def->type_name) && slot->type_size == def->type_size;
    b32 is_reflected_in_both = res && slot->type && def->type;
    if(is_reflected_in_both){
        res = rfl_type_same_definition(slot->type, def->type);
    }
    return(res);
}

internal b32
base_state_is_layout_changed(BaseStateSlot *slot, BaseStateDef *def)
{
    b32 res = slot && slot->value && !base_state_same_layout(slot, def);
    return(res);
}

internal b32
base_state_is_migratable(BaseStateSlot *slot, BaseStateDef *def)
{
    b32 is_reflected_in_both = slot->type && slot->type->canonical && def->type && rfl_g_registry;
    b32 res = is_reflected_in_both && DOT_ENABLED(DOT_TRACK_ARENAS) &&base_arena_from_address(slot->value);
    return(res);
}

internal void
base_state_migrate(BaseStateSlot *slot, BaseStateDef *def)
{
    Arena    *arena = base_arena_from_address(slot->value);
    RFL_Type *type  = def->type->canonical;
    void     *value = arena_push(arena, type->size, type->align, true);
    RFL_Any   dst   = rfl_any_from_type(type, value);
    RFL_Any   src   = rfl_any_from_type(slot->type, slot->value);
    rfl_any_migrate(dst, src);
    *def->address = value;
    log_info("{} migrated to the new {} layout ({} -> {} bytes) on arena {}",
             fmt_str8(def->name), fmt_str8(def->type_name), fmt_int(slot->type_size), fmt_int(def->type_size), fmt_str8(arena->name));
}

internal b32
base_state_adopt(BaseState *state)
{
    g_base = state;
    for EACH_LINKER_SECTION_ITEM(BaseStateDef, def){
        BaseStateSlot *slot = base_state_slot_find(def->name);
        *def->address = slot ? slot->value : NULL;
    }

    b32 res = true;
    for EACH_LINKER_SECTION_ITEM(BaseStateDef, def){
        BaseStateSlot *slot = base_state_slot_find(def->name);
        b32 is_refused = base_state_is_layout_changed(slot, def) && !base_state_is_migratable(slot, def);
        if(is_refused){
            log_error("{} changed layout ({} {} bytes, now {} {} bytes), restart to load it",
                      fmt_str8(def->name), fmt_str8(slot->type_name), fmt_int(slot->type_size), fmt_str8(def->type_name), fmt_int(def->type_size));
            res = false;
        }
    }

    if(res){
        if(rfl_g_registry){
            rfl_types_register();
        }
        for EACH_LINKER_SECTION_ITEM(BaseStateDef, def){
            BaseStateSlot *slot = base_state_slot_find(def->name);
            if(base_state_is_layout_changed(slot, def)){
                base_state_migrate(slot, def);
            }
        }
        for EACH_LINKER_SECTION_ITEM(BaseStateHook, hook){
            hook->fn();
        }
    }
    return(res);
}
