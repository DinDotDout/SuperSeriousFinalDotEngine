DOT_BOOT_SETTING(u32, "Game", g_game_permanent_memory_size_b, DOT_MB(20));
DOT_BOOT_SETTING(u32, "Game", g_game_transient_memory_size_b, DOT_KB(32));

////////////////////////////////////////////////////////////////
/// DOT_GAME_GLOBALS

global read_only DOT_GameProcedures game_api = {
    .state_size_align = game_state_size_align,
    .init             = game_init,
    .tick             = game_tick,
};

////////////////////////////////////////////////////////////////
/// DOT_GAME_FUNCTIONS

internal void
dot_app_init(DOT_AppState *app, RN_RenderCtx *renderer, DOT_RenderModules *render_modules, DOT_Scene *scene, DOT_Window *window, DOT_UI *ui, DOT_AssetCache *asset_cache)
{
    app->renderer       = renderer;
    app->render_modules  = render_modules;
    app->scene           = scene;
    app->window          = window;
    app->ui              = ui;
    app->asset_cache     = asset_cache;
    app->permanent_arena = arena_create(.name = str8("game permanent arena"), .reserve_size = g_game_permanent_memory_size_b);
    app->transient_arena = arena_create(.name = str8("game transient arena"), .reserve_size = g_game_transient_memory_size_b);

    SizeAlign state = game_api.state_size_align();
    app->game = cast(DOT_GameState*)arena_push(app->permanent_arena, cast(u64)state.size, cast(u64)state.align, true);
    game_api.init(app);
}
