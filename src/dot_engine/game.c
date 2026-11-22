DOT_BOOT_SETTING(u32, "Game", g_game_permanent_memory_size_b, DOT_MB(20));
DOT_BOOT_SETTING(u32, "Game", g_game_transient_memory_size_b, DOT_KB(32));

////////////////////////////////////////////////////////////////
/// DOT_GAME_FUNCTIONS

internal void
dot_game_init(DOT_AppState *app, Arena *arena, RN_RenderCtx *renderer, DOT_Window *window, DOT_AssetCache *asset_cache)
{
    u8 *permanent_memory = PUSH_SIZE(arena, g_game_permanent_memory_size_b);
    u8 *transient_memory = PUSH_SIZE(arena, g_game_transient_memory_size_b);

    app->renderer        = renderer;
    app->window          = window;
    app->asset_cache     = asset_cache;
    app->permanent_arena = ARENA_CREATE(.name = "game permanent arena", .buffer = permanent_memory, .reserve_size = g_game_permanent_memory_size_b);
    app->transient_arena = ARENA_CREATE(.name = "game transient arena", .buffer = transient_memory, .reserve_size = g_game_transient_memory_size_b);

    DOT_GameDesc desc = game_desc();
    app->game = cast(DOT_GameState*)ARENA_PUSH(app->permanent_arena, desc.state_size, desc.state_align, true);

    game_init(app);
}

internal void
dot_game_frame(DOT_AppState *app, f32 dt)
{
    app->dt = dt;
    game_frame(app);
}

internal void
dot_game_ui(DOT_AppState *app, struct nk_context *nk)
{
    game_ui(app, nk);
}

internal void
dot_game_shutdown(DOT_AppState *app)
{
    game_shutdown(app);
}
