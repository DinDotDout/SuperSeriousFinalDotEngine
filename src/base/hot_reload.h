#ifndef HOT_RELOAD_H
#define HOT_RELOAD_H

#ifndef DOT_HOT_RELOAD
#   define DOT_HOT_RELOAD 0
#endif

// Set when this image is a reloadable module loaded by a host, which owns the program entry point
#ifndef DOT_HOT_RELOAD_MODULE
#   define DOT_HOT_RELOAD_MODULE 0
#endif

#if DOT_HOT_RELOAD_MODULE && DOT_OS_WINDOWS
#   define HOT_RELOAD_MODULE_EXPORT __declspec(dllexport)
#elif DOT_HOT_RELOAD_MODULE
#   define HOT_RELOAD_MODULE_EXPORT __attribute__((visibility("default")))
#endif

////////////////////////////////////////////////////////////////
/// HOT_RELOAD_TYPES

// What a module's own copy of base takes over from the host on every load. Base globals that a
// module has to share with its host go here, and hot_reload_module_attach applies them
typedef struct HotReloadHost
{
    struct ThreadCtx *thread_ctx;
    String8           exit_point_target;
}HotReloadHost;

typedef void HotReloadAttachFn(HotReloadHost const *host);

// The module's entry point, it fills the host's api struct with the module's functions
typedef void HotReloadEntryFn(void *api);

// A shared library that is reopened whenever the file on disk changes. Every load copies it to
// a fresh name so the build can overwrite the original, and old copies stay loaded so pointers
// into them stay valid. After every load the entry refills api
typedef struct HotReloadModule
{
    String8       path;
    String8       entry_point_fn;
    void         *api;
    HotReloadHost host;
    void         *library;
    u64           modified_ns;
    u32           load_count;
}HotReloadModule;

////////////////////////////////////////////////////////////////
/// HOT_RELOAD_FUNCTIONS

// file_name sits next to the executable
internal b32 hot_reload_open(Arena *arena, HotReloadModule *module, String8 file_name, String8 entry_point_fn, void *api);
internal b32 hot_reload_load(Arena *arena, HotReloadModule *module);
internal b32 hot_reload_poll(Arena *arena, HotReloadModule *module);

#if DOT_HOT_RELOAD_MODULE
// Defined by base inside every module, called by the host right after it opens the module
HOT_RELOAD_MODULE_EXPORT void hot_reload_module_attach(HotReloadHost const *host);
#endif

#endif // !HOT_RELOAD_H
