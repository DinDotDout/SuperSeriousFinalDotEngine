#ifndef BASE_CONFIG_H
#define BASE_CONFIG_H

// Every base toggle with its default. A program sets them before including base, or points
// DOT_BASE_CONFIG at a header that does. Anything that takes over the program defaults to off

#ifdef DOT_BASE_CONFIG
#   include DOT_BASE_CONFIG
#endif

////////////////////////////////////////////////////////////////
/// PROGRAM

// Base defines main: it runs base_init and drives the program's app_create / app_tick / app_destroy
#ifndef DOT_APP_MAIN
#   define DOT_APP_MAIN 0
#endif

// base_init sets the working directory to the folder above the executable
#ifndef DOT_WORKING_DIRECTORY_PROJECT_ROOT
#   define DOT_WORKING_DIRECTORY_PROJECT_ROOT 0
#endif

// base_init installs signal / exception handlers that print a stack trace
#ifndef DOT_CRASH_HANDLERS
#   define DOT_CRASH_HANDLERS 0
#endif

// Scratch arenas main creates for the main thread before the OS layer starts
#ifndef THREAD_CTX_TEMP_ARENA_COUNT
#   define THREAD_CTX_TEMP_ARENA_COUNT 2
#endif

#ifndef THREAD_CTX_TEMP_ARENA_SIZE
#   define THREAD_CTX_TEMP_ARENA_SIZE DOT_MB(64)
#endif

////////////////////////////////////////////////////////////////
/// HOT_RELOAD

// This image is the host: it owns the program entry point and loads the module
#ifndef DOT_HOT_RELOAD_HOST
#   define DOT_HOT_RELOAD_HOST 0
#endif

// This image is a module loaded by the host
#ifndef DOT_HOT_RELOAD_MODULE
#   define DOT_HOT_RELOAD_MODULE 0
#endif

#ifndef DOT_HOT_RELOAD
#   if DOT_ENABLED(DOT_HOT_RELOAD_HOST) || DOT_ENABLED(DOT_HOT_RELOAD_MODULE)
#       define DOT_HOT_RELOAD 1
#   else
#       define DOT_HOT_RELOAD 0
#   endif
#endif

// Base keeps a list of every live arena, so the arena an address belongs to can be found. A hot
// reload needs it to migrate a changed BASE_STATE_REFLECTED onto the arena it lived on
#ifndef DOT_TRACK_ARENAS
#   define DOT_TRACK_ARENAS DOT_HOT_RELOAD
#endif

// The module the host loads, next to the executable: lib<name>.so, <name>.dll, lib<name>.dylib
#ifndef DOT_HOT_RELOAD_MODULE_NAME
#   define DOT_HOT_RELOAD_MODULE_NAME "app"
#endif

////////////////////////////////////////////////////////////////
/// DEBUG

// Test suites are registered and can run, in debug builds only
#if DOT_ENABLED(DOT_TESTS) && !DOT_ENABLED(DOT_DEBUG)
#undef DOT_TESTS
#define DOT_TESTS 0
#endif

#endif // !BASE_CONFIG_H
