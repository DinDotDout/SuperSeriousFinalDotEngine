#ifndef BASE_STATE_H
#define BASE_STATE_H

////////////////////////////////////////////////////////////////
/// BASE_STATE_TYPES

// Every runtime global of base. The program allocates one and base_init points this image at it;
// a hot reloaded module gets the same pointer on attach, so all copies of base share it
typedef struct BaseState
{
    LOG_Ctx        log;
    ExitPointCtx   exit_point;
    struct OS_Ctx *os;

    u32          thread_id_counter;
    ThreadCtx *(*thread_ctx_get)(void);
}BaseState;

////////////////////////////////////////////////////////////////
/// BASE_STATE_GLOBALS

global BaseState *g_base;

////////////////////////////////////////////////////////////////
/// BASE_STATE_FUNCTIONS

internal void base_init(BaseState *state);

#endif // !BASE_STATE_H
