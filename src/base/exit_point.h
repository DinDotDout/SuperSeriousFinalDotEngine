#ifndef EXIT_POINT_H
#define EXIT_POINT_H

////////////////////////////////////////////////////////////////
/// EXIT_POINT_TYPES

// A named point the program can be told to stop at (e.g. from a command line flag). Once it is
// reached, exit_point_requested turns true and the main loop shuts down normally
typedef struct ExitPointCtx
{
    String8 target;
    b8      requested;
}ExitPointCtx;

////////////////////////////////////////////////////////////////
/// EXIT_POINT_GLOBALS

BASE_STATE(ExitPointCtx, g_exit_point);

////////////////////////////////////////////////////////////////
/// EXIT_POINT_FUNCTIONS

internal void    exit_point_set_target(String8 name);
internal void    exit_point(String8 name);
internal b32     exit_point_requested(void);
internal String8 exit_point_target(void);

#endif // !EXIT_POINT_H
