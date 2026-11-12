#ifndef DOT_EXIT_POINT_H
#define DOT_EXIT_POINT_H

////////////////////////////////////////////////////////////////
/// DOT_EXIT_POINT_TYPES

// The point named by -exit-at, and whether the code has reached it. Once requested, the main loop
// stops (or never starts) and the engine shuts down normally
typedef struct DOT_ExitPointCtx
{
    String8 target;
    b32     requested;
}DOT_ExitPointCtx;

////////////////////////////////////////////////////////////////
/// DOT_EXIT_POINT_FUNCTIONS

internal void dot_exit_point_set_target(String8 name);
internal void dot_exit_point(String8 name);
internal b32  dot_exit_requested(void);

#endif // !DOT_EXIT_POINT_H
