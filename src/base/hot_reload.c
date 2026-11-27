////////////////////////////////////////////////////////////////
/// HOT_RELOAD_FUNCTIONS

internal String8
hot_reload_copy_path(Arena *arena, String8 path, u32 load_index)
{
    String8 extension = string8_file_extension(path);
    String8 stem = path;
    if(extension.size){
        stem.size = path.size - extension.size - 1;
    }
    return(string8_format(arena, "%S_%u.%S", stem, load_index, extension));
}

internal b32
hot_reload_load(Arena *arena, HotReloadModule *module)
{
    b32 res = false;
    OS_FileProperties properties = os_file_properties(module->path);
    if(!properties.exists){
        DOT_WARNING("Hot reload module %S does not exist", module->path);
        return(false);
    }
    module->modified_ns = properties.modified_ns;

    Scratch s = scratch_begin(1, &arena);

    String8 bytes = os_read_entire_file(s.arena, module->path);
    String8 copy_path = hot_reload_copy_path(arena, module->path, module->load_count);
    b32 copied = bytes.size && os_write_entire_file(copy_path, bytes.str, cast(u64)bytes.size);

    void *library = NULL;
    if(copied){
        library = os_library_open(copy_path);
    }

    HotReloadAttachFn *attach = NULL;
    if(library){
        attach = cast(HotReloadAttachFn*)os_library_symbol(library, str8("hot_reload_module_attach"));
    }

    HotReloadEntryFn *entry = NULL;
    if(attach){
        attach(&module->host);
        entry = cast(HotReloadEntryFn*)os_library_symbol(library, module->entry_point_fn);
    }

    if(entry){ 
        entry(module->api);
        module->library    = library;
        module->load_count += 1;
        DOT_LOG("Loaded hot reload module %S", copy_path);
        res = true;
    }else{
        DOT_WARNING("Failed to hot load module %S", copy_path);
        if(library){ os_library_close(library); }
    }

    scratch_end(s);
    return(res);
}

internal b32
hot_reload_open(Arena *arena, HotReloadModule *module, String8 file_name, String8 entry_point_fn, void *api)
{
    Scratch s = scratch_begin(1, &arena);

    enum { HOT_RELOAD_EXE_PATH_MAX = 4096 };
    String8 exe_path = os_executable_path(PUSH_ARRAY(s.arena, char, HOT_RELOAD_EXE_PATH_MAX), HOT_RELOAD_EXE_PATH_MAX);

    module->path = string8_format(arena, "%S/%S", string8_chop_last_slash(exe_path), file_name);
    module->entry_point_fn = string8_copy(arena, entry_point_fn);
    module->api        = api;
    module->host       = (HotReloadHost){
        .thread_ctx        = &t_thread_ctx,
        .exit_point_target = exit_point_target(),
    };

    scratch_end(s);
    return(hot_reload_load(arena, module));
}

internal b32
hot_reload_poll(Arena *arena, HotReloadModule *module)
{
    OS_FileProperties properties = os_file_properties(module->path);
    if(!properties.exists || properties.modified_ns == module->modified_ns){
        return(false);
    }
    return(hot_reload_load(arena, module));
}

#if DOT_HOT_RELOAD_MODULE
HOT_RELOAD_MODULE_EXPORT void
hot_reload_module_attach(HotReloadHost const *host)
{
    threadctx_attach(host->thread_ctx);
    exit_point_set_target(host->exit_point_target);
    Arena *rfl_arena = ARENA_CREATE(.name = str8("Hot reload module reflection"));
    rfl_init(rfl_arena);
}
#endif
