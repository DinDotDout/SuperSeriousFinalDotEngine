#ifndef BASE_STATE_H
#define BASE_STATE_H

////////////////////////////////////////////////////////////////
/// BASE_STATE_TYPES

// One global state pointer a hot reload carries into the new image by name. type is set only by
// BASE_STATE_REFLECTED
typedef struct alignas(16) BaseStateDef
{
    String8           name;
    void            **address;
    String8           type_name;
    i64               type_size;
    struct RFL_Type  *type;
}BaseStateDef;

// Runs in a newly loaded image after every BASE_STATE is adopted
typedef struct alignas(16) BaseStateHook
{
    void (*fn)(void);
}BaseStateHook;

LINKER_SECTION_DECLARE(BaseStateDef);
LINKER_SECTION_DECLARE(BaseStateHook);

// Registers a state pointer declared elsewhere, for state types only complete in a .c file
#define BASE_STATE_REGISTER(T, state_name) \
    LINKER_SECTION_ITEM(BaseStateDef) DOT_CONCAT(base_g_state_def_, state_name) = { \
        .name      = str8_lit(#state_name), \
        .address   = cast(void**)&state_name, \
        .type_name = str8_lit(#T), \
        .type_size = sizeof(T), \
    }

// A system's state: one global pointer, everything else hangs off it
#define BASE_STATE(T, state_name) \
    global T *state_name; \
    BASE_STATE_REGISTER(T, state_name)

// A state whose type is Reflect'ed: a reload compares the full definition, not just the size,
// and the type is there to migrate a changed state from
#define BASE_STATE_REFLECTED(T, state_name) \
    global T *state_name; \
    LINKER_SECTION_ITEM(BaseStateDef) DOT_CONCAT(base_g_state_def_, state_name) = { \
        .name      = str8_lit(#state_name), \
        .address   = cast(void**)&state_name, \
        .type_name = str8_lit(#T), \
        .type_size = sizeof(T), \
        .type      = rfl_type_def(T), \
    }

#define BASE_STATE_HOOK(hook_fn) \
    LINKER_SECTION_ITEM(BaseStateHook) DOT_CONCAT(base_g_state_hook_, hook_fn) = { .fn = hook_fn }

// Defined in base_state.c: storage for base's own states and the registry of every published one
typedef struct BaseState BaseState;

////////////////////////////////////////////////////////////////
/// BASE_STATE_GLOBALS

global BaseState *g_base;

////////////////////////////////////////////////////////////////
/// BASE_STATE_FUNCTIONS

internal void base_init(void);

// Writes this image's BASE_STATE pointers into the registry
internal void base_state_publish(void);

// Points this image at state and sets its BASE_STATE pointers from the registry. Refused when a
// state's type changed layout since it was published; hooks run only when it isn't
internal b32  base_state_adopt(BaseState *state);

#endif // !BASE_STATE_H
