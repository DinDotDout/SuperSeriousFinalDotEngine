DOT_BOOT_SETTING(u32, "Game", g_game_permanent_memory_size_b, DOT_MB(20));
DOT_BOOT_SETTING(u32, "Game", g_game_transient_memory_size_b, DOT_KB(32));

////////////////////////////////////////////////////////////////
/// DOT_GAME_GLOBALS

#if DOT_HOT_RELOAD
global DOT_GameProcedures game_api;
#else
global read_only DOT_GameProcedures game_api = {
    .state_size_align = game_state_size_align,
    .init             = game_init,
    .tick             = game_tick,
};
#endif

////////////////////////////////////////////////////////////////
/// DOT_GAME_FUNCTIONS

internal void
dot_app_init(DOT_AppState *app, HotReloadModule *game_module, Arena *arena, RN_RenderCtx *renderer, DOT_RenderModules *render_modules, DOT_Scene *scene, DOT_Window *window, DOT_UI *ui, DOT_AssetCache *asset_cache)
{
    u8 *permanent_memory = push_array(arena, u8, g_game_permanent_memory_size_b);
    u8 *transient_memory = push_array(arena, u8, g_game_transient_memory_size_b);

    app->renderer        = renderer;
    app->render_modules  = render_modules;
    app->scene           = scene;
    app->window          = window;
    app->ui              = ui;
    app->asset_cache     = asset_cache;
    app->permanent_arena = arena_create(.name = str8("game permanent arena"), .buffer = permanent_memory, .reserve_size = g_game_permanent_memory_size_b);
    app->transient_arena = arena_create(.name = str8("game transient arena"), .buffer = transient_memory, .reserve_size = g_game_transient_memory_size_b);

#if DOT_HOT_RELOAD
    b32 loaded = hot_reload_open(arena, game_module, str8(DOT_GAME_MODULE_FILE), str8("game_get_api"), &game_api);
    Assert(loaded, "Failed to load the game module {}", fmt_str8(game_module->path));
#else
    DOT_UNUSED(game_module);
#endif

    SizeAlign state = game_api.state_size_align();
    app->game = cast(DOT_GameState*)arena_push(app->permanent_arena, cast(u64)state.size, cast(u64)state.align, true);
    game_api.init(app);
}

// Hot reload only: swaps in the game's new code when its module changed on disk
internal b32
dot_app_reload(DOT_AppState *app, HotReloadModule *game_module)
{
#if DOT_HOT_RELOAD
    b32 reloaded = hot_reload_poll(app->permanent_arena, game_module);
    return(reloaded);
#else
    DOT_UNUSED(app, game_module);
    return(false);
#endif
}
