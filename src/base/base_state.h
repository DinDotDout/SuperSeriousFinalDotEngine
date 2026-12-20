#ifndef BASE_STATE_H
#define BASE_STATE_H

////////////////////////////////////////////////////////////////
/// BASE_STATE_TYPES

typedef struct RFL_Type RFL_Type;

typedef struct alignas(16) BaseStateDef
{
    String8           name;
    void            **address;
    String8           type_name;
    i64               type_size;
    RFL_Type         *type;
}BaseStateDef;

typedef struct alignas(16) BaseStateHook
{
    void (*proc)(void);
}BaseStateHook;

LINKER_SECTION_DECLARE(BaseStateDef);
LINKER_SECTION_DECLARE(BaseStateHook);

#define BASE_STATE_REGISTER(T, state_name) \
    LINKER_SECTION_ITEM(BaseStateDef) DOT_CONCAT(base_g_state_def_, state_name) = { \
        .name      = str8_lit(#state_name), \
        .address   = cast(void**)&state_name, \
        .type_name = str8_lit(#T), \
        .type_size = sizeof(T), \
    }

// Survives hot reloads with a fixed layout: changing T needs a restart. Only T's name and size are
// checked on reload
#define BASE_STATE(T, state_name) \
    global T *state_name; \
    BASE_STATE_REGISTER(T, state_name)

// Survives hot reloads and may change layout: T's own memory (fields, structs held by value, fixed
// arrays) is migrated to the new layout on the arena it lives on. Memory behind T's pointers stays
// fixed for the session: a changed reflected pointee refuses the reload, an unreflected one is not
// checked. Migration moves the state, so nothing may keep a pointer into it other than state_name
#define BASE_STATE_REFLECTED(T, state_name) \
    global T *state_name; \
    LINKER_SECTION_ITEM(BaseStateDef) DOT_CONCAT(base_g_state_def_, state_name) = { \
        .name      = str8_lit(#state_name), \
        .address   = cast(void**)&state_name, \
        .type_name = str8_lit(#T), \
        .type_size = sizeof(T), \
        .type      = rfl_type_def(T), \
    }

// Runs on every load, the first included, after all states are adopted and migrated, so a hook
// sees the new layout Hooks run in linker section order (reversed on Windows): a hook can't depend on another one
// Declare the hook and this line in the system's header so the reload entry point is visible
#define BASE_STATE_HOOK(hook_proc) \
    LINKER_SECTION_ITEM(BaseStateHook) DOT_CONCAT(base_g_state_hook_, hook_proc) = { .proc = hook_proc }

typedef struct BaseState BaseState;

////////////////////////////////////////////////////////////////
/// BASE_STATE_GLOBALS

global BaseState *g_base;

////////////////////////////////////////////////////////////////
/// BASE_STATE_FUNCTIONS

internal void base_init(void);

// DOT_TRACK_ARENAS: Memory tracking and infering arenas so we can migrate reflected data on the same
// arena it originally was
internal void   base_arena_tracking_init(void);
internal void   base_arena_track(Arena *arena);
internal void   base_arena_untrack(Arena *arena);
internal Arena *base_arena_from_address(void *address);

// Storing and reresolving state for migration on hot reload
internal void base_state_publish(void);
internal b32  base_state_adopt(BaseState *state);

#endif // !BASE_STATE_H
