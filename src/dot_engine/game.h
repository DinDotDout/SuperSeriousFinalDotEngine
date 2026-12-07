#ifndef DOT_GAME_H
#define DOT_GAME_H

#define DOT_GAME_ASSET_PATH  DOT_ENGINE_ASSET_PATH

#if DOT_OS_WINDOWS
#   define DOT_GAME_MODULE_FILE "game.dll"
#else
#   define DOT_GAME_MODULE_FILE "libgame.so"
#endif

// Only game_get_api leaves the game module
#if !DOT_HOT_RELOAD
#   define DOT_GAME_API internal
#elif DOT_OS_WINDOWS
#   define DOT_GAME_API __declspec(dllexport)
#else
#   define DOT_GAME_API __attribute__((visibility("default")))
#endif

////////////////////////////////////////////////////////////////
/// DOT_GAME_TYPES

// Defined by the game, allocated by the engine from game_state_size_align
typedef struct DOT_GameState DOT_GameState;

typedef struct DOT_AppState
{
    RN_RenderCtx      *renderer;
    DOT_RenderModules *render_modules;
    DOT_Scene         *scene;
    DOT_Window        *window;
    DOT_UI         *ui;
    DOT_AssetCache *asset_cache;

    Arena *permanent_arena;
    Arena *transient_arena;

    f32 dt;
    f64 fps;
    f64 frame_ms;

    DOT_GameState *game;
}DOT_AppState;

typedef struct DOT_GameProcedures
{
    SizeAlign (*state_size_align)(void);
    b32       (*init)(DOT_AppState *app);
    b32       (*tick)(DOT_AppState *app);
}DOT_GameProcedures;

////////////////////////////////////////////////////////////////
/// DOT_GAME_CONTRACT

// Implemented by the game. tick returns false to stop the app. There is no shutdown: the
// renderer destroys what is left and the game's memory belongs to the engine
internal SizeAlign game_state_size_align(void);
internal b32       game_init(DOT_AppState *app);
internal b32       game_tick(DOT_AppState *app);

// The module's HotReloadEntryFn, api is a DOT_GameProcedures
DOT_GAME_API void game_get_api(void *api);

////////////////////////////////////////////////////////////////
/// DOT_GAME_FUNCTIONS

internal void dot_app_init(DOT_AppState *app, HotReloadModule *game_module, Arena *arena, RN_RenderCtx *renderer, DOT_RenderModules *render_modules, DOT_Scene *scene, DOT_Window *window, DOT_UI *ui, DOT_AssetCache *asset_cache);
internal b32  dot_app_reload(DOT_AppState *app, HotReloadModule *game_module);

#endif // !DOT_GAME_H
