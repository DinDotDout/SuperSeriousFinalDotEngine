////////////////////////////////////////////////////////////////
/// BASE_STATE_TYPES

enum
{
    BASE_STATE_SLOT_MAX = 128,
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

// Every image shares this one: base_init owns it and a hot reloaded module adopts it
struct BaseState
{
    LOG_Ctx          log;
    ExitPointCtx     exit_point;
    ThreadCtxShared  thread_ctx_shared;

    BaseStateSlot    slots[BASE_STATE_SLOT_MAX];
    i64              slot_count;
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
        b32 is_layout_changed = slot && slot->value && !base_state_same_layout(slot, def);
        if(is_layout_changed){
            log_error("{} changed layout ({} {} bytes, now {} {} bytes), restart to load it",
                      fmt_str8(def->name), fmt_str8(slot->type_name), fmt_int(slot->type_size), fmt_str8(def->type_name), fmt_int(def->type_size));
            res = false;
        }
    }

    if(res){
        if(rfl_g_registry){
            rfl_types_register();
        }
        for EACH_LINKER_SECTION_ITEM(BaseStateHook, hook){
            hook->fn();
        }
    }
    return(res);
}
