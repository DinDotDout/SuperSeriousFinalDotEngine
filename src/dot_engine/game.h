#ifndef DOT_GAME_H
#define DOT_GAME_H

#define DOT_GAME_PATH        "src/game/"
#define DOT_GAME_SHADER_PATH DOT_GAME_PATH"shaders/"
#define DOT_GAME_ASSET_PATH  DOT_ENGINE_ASSET_PATH

////////////////////////////////////////////////////////////////
/// DOT_GAME_TYPES

// Defined by the game, allocated by the engine from game_desc
typedef struct DOT_GameState DOT_GameState;

typedef struct DOT_GameDesc
{
    u64 state_size;
    u64 state_align;
}DOT_GameDesc;

typedef struct DOT_AppState
{
    RN_RenderCtx   *renderer;
    DOT_Window     *window;
    DOT_AssetCache *asset_cache;

    Arena *permanent_arena;
    Arena *transient_arena;

    f32 dt;

    DOT_GameState *game;
}DOT_AppState;

////////////////////////////////////////////////////////////////
/// DOT_GAME_CONTRACT

// Implemented by the game
internal DOT_GameDesc game_desc(void);
internal b32          game_init(DOT_AppState *app);
internal void         game_frame(DOT_AppState *app);
internal void         game_ui(DOT_AppState *app, struct nk_context *ctx);
internal void         game_shutdown(DOT_AppState *app);

////////////////////////////////////////////////////////////////
/// DOT_GAME_FUNCTIONS

internal void dot_game_init(DOT_AppState *app, Arena *arena, RN_RenderCtx *renderer, DOT_Window *window, DOT_AssetCache *asset_cache);
internal void dot_game_frame(DOT_AppState *app, f32 dt);
internal void dot_game_ui(DOT_AppState *app, struct nk_context *nk);
internal void dot_game_shutdown(DOT_AppState *app);

#endif // !DOT_GAME_H
