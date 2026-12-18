////////////////////////////////////////////////////////////////
/// HOT_RELOAD_TYPES

typedef b32  AppCreateFn(i32 arg_count, String8 arg_values[]);
typedef b32  AppTickFn(void);
typedef void AppDestroyFn(void);

typedef struct AppProcedures
{
    AppCreateFn  *create;
    AppTickFn    *tick;
    AppDestroyFn *destroy;
}AppProcedures;

////////////////////////////////////////////////////////////////
/// HOT_RELOAD_GLOBALS

#if DOT_HOT_RELOAD_HOST
global HotReloadModule hot_reload_g_app_module;
global AppProcedures   hot_reload_g_app;
#endif

////////////////////////////////////////////////////////////////
/// HOT_RELOAD_FUNCTIONS

internal String8
hot_reload_path_from_fmt_buffer(FMT_Buffer *buffer)
{
    String8 res = {0};
    fmt_buffer_write_char(buffer, 0);
    b32 is_truncated = fmt_buffer_truncated(*buffer);
    if(!is_truncated){
        res = str8_make(buffer->data, cast(u64)(buffer->size - 1));
    }
    return(res);
}

internal b32
hot_reload_load(HotReloadModule *module)
{
    b32 res = false;
    OS_FileProperties properties = os_file_properties(module->path);
    if(!properties.exists){
        log_warning("Hot reload module {} does not exist", fmt_str8(module->path));
        return(false);
    }
    module->modified_ns = properties.modified_ns;

    String8 extension = str8_file_extension(module->path);
    String8 stem      = module->path;
    if(extension.size){
        stem.size = module->path.size - extension.size - 1;
    }
    u8         copy_path_memory[OS_PATH_MAX];
    FMT_Buffer copy_path_buffer = fmt_buffer_from_memory(copy_path_memory, sizeof(copy_path_memory));
    fmt_to_buffer(&copy_path_buffer, "{}_{}.{}", fmt_str8(stem), fmt_uint(module->load_count), fmt_str8(extension));
    String8 copy_path = hot_reload_path_from_fmt_buffer(&copy_path_buffer);

    b32 copied = copy_path.size && os_file_copy(module->path, copy_path);

    base_state_publish();
    if(module->library){
        HotReloadPublishFn *publish = cast(HotReloadPublishFn*)os_library_symbol(module->library, str8("hot_reload_module_publish"));
        publish();
    }

    void *library = NULL;
    if(copied){
        library = os_library_open(copy_path);
    }

    HotReloadAttachFn *attach = NULL;
    if(library){
        attach = cast(HotReloadAttachFn*)os_library_symbol(library, str8("hot_reload_module_attach"));
    }

    b32 is_attached = attach && attach(g_base);
    HotReloadEntryFn *entry = NULL;
    if(is_attached && module->entry_point_fn.size){
        entry = cast(HotReloadEntryFn*)os_library_symbol(library, module->entry_point_fn);
    }
    b32 is_entry_found = !module->entry_point_fn.size || entry;

    if(is_attached && is_entry_found){
        if(entry){
            entry(module->api);
        }
        // The previous copy is never closed: BaseState's published defs, function pointers and
        // reflection data still point into it
        module->library    = library;
        module->load_count += 1;
        log_info("Loaded hot reload module {}", fmt_str8(copy_path));
        res = true;
    }else{
        log_warning("Failed to hot load module {}", fmt_str8(copy_path));
        if(library){ os_library_close(library); }
    }

    return(res);
}

internal b32
hot_reload_open(HotReloadModule *module, String8 file_name, String8 entry_point_fn, void *api)
{
    u8      exe_path_memory[OS_PATH_MAX];
    String8 exe_path   = os_executable_path(exe_path_memory, sizeof(exe_path_memory));
    String8 exe_folder = str8_chop_last_slash(exe_path);

    FMT_Buffer path_buffer = fmt_buffer_from_memory(module->path_memory, sizeof(module->path_memory));
    fmt_to_buffer(&path_buffer, "{}/{}", fmt_str8(exe_folder), fmt_str8(file_name));
    module->path           = hot_reload_path_from_fmt_buffer(&path_buffer);
    module->entry_point_fn = entry_point_fn;
    module->api            = api;

    b32 loaded = hot_reload_load(module);
    return(loaded);
}

internal b32
hot_reload_poll(HotReloadModule *module)
{
    OS_FileProperties properties = os_file_properties(module->path);
    b32 module_unchanged = !properties.exists || properties.modified_ns == module->modified_ns;
    if(module_unchanged){
        return(false);
    }
    b32 loaded = hot_reload_load(module);
    return(loaded);
}

////////////////////////////////////////////////////////////////
/// HOT_RELOAD_MODULE_FUNCTIONS

#if DOT_HOT_RELOAD_MODULE
HOT_RELOAD_MODULE_EXPORT void
hot_reload_module_publish(void)
{
    base_state_publish();
}

HOT_RELOAD_MODULE_EXPORT b32
hot_reload_module_attach(BaseState *base_state)
{
    b32 res = base_state_adopt(base_state);
    return(res);
}
#endif

////////////////////////////////////////////////////////////////
/// HOT_RELOAD_HOST_FUNCTIONS

internal AppProcedures
app_procedures_from_module(HotReloadModule *module)
{
    AppProcedures res = {0};
    res.create  = cast(AppCreateFn*)os_library_symbol(module->library, str8("app_create"));
    res.tick    = cast(AppTickFn*)os_library_symbol(module->library, str8("app_tick"));
    res.destroy = cast(AppDestroyFn*)os_library_symbol(module->library, str8("app_destroy"));
    return(res);
}

#if DOT_HOT_RELOAD_HOST
b32
app_create(i32 arg_count, String8 arg_values[])
{
    b32 is_loaded = hot_reload_open(&hot_reload_g_app_module, str8(HOT_RELOAD_MODULE_FILE), str8(), NULL);
    if(!is_loaded){
        log_error("Could not load the app module {}", fmt_str8(hot_reload_g_app_module.path));
        return(false);
    }
    hot_reload_g_app = app_procedures_from_module(&hot_reload_g_app_module);
    b32 res = hot_reload_g_app.create(arg_count, arg_values);
    return(res);
}

b32
app_tick(void)
{
    b32 is_reloaded = hot_reload_poll(&hot_reload_g_app_module);
    if(is_reloaded){
        hot_reload_g_app = app_procedures_from_module(&hot_reload_g_app_module);
    }
    b32 res = hot_reload_g_app.tick();
    return(res);
}

void
app_destroy(void)
{
    hot_reload_g_app.destroy();
}
#endif
