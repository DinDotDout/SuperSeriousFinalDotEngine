////////////////////////////////////////////////////////////////
/// EXIT_POINT_FUNCTIONS

internal void
exit_point_set_target(String8 name)
{
    g_base->exit_point.target = name;
}

internal void
exit_point(String8 name)
{
    ExitPointCtx *exit_point_ctx = &g_base->exit_point;
    b32 reached_target = exit_point_ctx->target.size && !exit_point_ctx->requested && str8_equal(exit_point_ctx->target, name);
    if(reached_target){
        log_info("Reached exit point {}, shutting down", fmt_str8(name));
        exit_point_ctx->requested = true;
    }
}

internal b32
exit_point_requested(void)
{
    return(g_base->exit_point.requested);
}

internal String8
exit_point_target(void)
{
    return(g_base->exit_point.target);
}
