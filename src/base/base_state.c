////////////////////////////////////////////////////////////////
/// BASE_STATE_FUNCTIONS

internal void
base_init(BaseState *state)
{
    g_base                 = state;
    g_base->thread_ctx_get = threadctx_storage_get;
}
