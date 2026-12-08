#ifndef HOT_RELOAD_H
#define HOT_RELOAD_H

#if DOT_HOT_RELOAD_MODULE && DOT_OS_WINDOWS
#   define HOT_RELOAD_MODULE_EXPORT __declspec(dllexport)
#elif DOT_HOT_RELOAD_MODULE
#   define HOT_RELOAD_MODULE_EXPORT __attribute__((visibility("default")))
#endif

#if DOT_OS_WINDOWS
#   define HOT_RELOAD_MODULE_FILE DOT_HOT_RELOAD_MODULE_NAME ".dll"
#elif DOT_OS_MAC
#   define HOT_RELOAD_MODULE_FILE "lib" DOT_HOT_RELOAD_MODULE_NAME ".dylib"
#else
#   define HOT_RELOAD_MODULE_FILE "lib" DOT_HOT_RELOAD_MODULE_NAME ".so"
#endif

////////////////////////////////////////////////////////////////
/// HOT_RELOAD_TYPES

// Writes the module's BASE_STATE pointers into the registry
typedef void HotReloadPublishFn(void);

// Points the module's copy of base at the host's BaseState and adopts every BASE_STATE, false
// when the load is refused
typedef b32 HotReloadAttachFn(BaseState *base_state);

// The module's optional entry point, it fills the host's api struct with the module's functions
typedef void HotReloadEntryFn(void *api);

// A shared library that is reopened whenever the file on disk changes. Every load copies it to
// a fresh name so the build can overwrite the original, and old copies stay loaded so pointers
// into them stay valid. Before a load the host and the current module publish their states, the
// new module adopts them. With an entry_point_fn the entry refills api after every load.
// entry_point_fn is kept as given
typedef struct HotReloadModule
{
    u8       path_memory[OS_PATH_MAX];
    String8  path;
    String8  entry_point_fn;
    void    *api;
    void    *library;
    u64      modified_ns;
    u32      load_count;
}HotReloadModule;

////////////////////////////////////////////////////////////////
/// HOT_RELOAD_FUNCTIONS

// file_name sits next to the executable. entry_point_fn may be empty
internal b32 hot_reload_open(HotReloadModule *module, String8 file_name, String8 entry_point_fn, void *api);
internal b32 hot_reload_load(HotReloadModule *module);
internal b32 hot_reload_poll(HotReloadModule *module);

#if DOT_HOT_RELOAD_MODULE
// Defined by base inside every module and called by the host: publish before the next module
// loads, attach right after this one opens
HOT_RELOAD_MODULE_EXPORT void hot_reload_module_publish(void);
HOT_RELOAD_MODULE_EXPORT b32  hot_reload_module_attach(BaseState *base_state);
#endif

#endif // !HOT_RELOAD_H
