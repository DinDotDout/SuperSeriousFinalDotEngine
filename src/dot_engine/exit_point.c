////////////////////////////////////////////////////////////////
/// DOT_EXIT_POINT_GLOBALS

global DOT_ExitPointCtx g_dot_exit_point = {0};

////////////////////////////////////////////////////////////////
/// DOT_EXIT_POINT_FUNCTIONS

internal void
dot_exit_point_set_target(String8 name)
{
    g_dot_exit_point.target = name;
}

internal void
dot_exit_point(String8 name)
{
    if(g_dot_exit_point.target.size && !g_dot_exit_point.requested && string8_equal(g_dot_exit_point.target, name)){
        DOT_LOG("Reached exit point %S, shutting down", name);
        g_dot_exit_point.requested = true;
    }
}

internal b32
dot_exit_requested(void)
{
    return(g_dot_exit_point.requested);
}
