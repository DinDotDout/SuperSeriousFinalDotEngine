////////////////////////////////////////////////////////////////
/// EXIT_POINT_GLOBALS

global ExitPointCtx g_exit_point = {0};

////////////////////////////////////////////////////////////////
/// EXIT_POINT_FUNCTIONS

internal void
exit_point_set_target(String8 name)
{
    g_exit_point.target = name;
}

internal void
exit_point(String8 name)
{
    b32 reached_target = g_exit_point.target.size && !g_exit_point.requested && str8_equal(g_exit_point.target, name);
    if(reached_target){
        log_info("Reached exit point {}, shutting down", fmt_str8(name));
        g_exit_point.requested = true;
    }
}

internal b32
exit_point_requested(void)
{
    return(g_exit_point.requested);
}

internal String8
exit_point_target(void)
{
    return(g_exit_point.target);
}
