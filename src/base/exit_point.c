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
    if(g_exit_point.target.size && !g_exit_point.requested && string8_equal(g_exit_point.target, name)){
        DOT_LOG("Reached exit point %S, shutting down", name);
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
