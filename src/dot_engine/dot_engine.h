#ifndef DOT_ENGINE_H
#define DOT_ENGINE_H

#define _GNU_SOURCE
#include "base/build_ctx.h"
#include "base/base_types.h"

//////////////////////////////////////////////////////
/// THIRD PARTY
///
#include "dot_engine/third_party.h"

//////////////////////////////////////////////////////
/// DOT

#include "base/base_include.h"

// Engine functions the game calls. Plain internal in unity builds, exported from the engine and
// imported by the game module (DOT_HOT_RELOAD_MODULE) with hot reload on
#if !DOT_HOT_RELOAD
#   define DOT_ENGINE_API internal
#elif DOT_OS_WINDOWS && DOT_HOT_RELOAD_MODULE
#   define DOT_ENGINE_API __declspec(dllimport)
#elif DOT_OS_WINDOWS
#   define DOT_ENGINE_API __declspec(dllexport)
#elif DOT_HOT_RELOAD_MODULE
#   define DOT_ENGINE_API
#else
#   define DOT_ENGINE_API __attribute__((visibility("default")))
#endif

#include "dot_engine/dot_engine_config.h"
#include "dot_engine/window.h"

#include "dot_engine/setting.h"
#include "dot_engine/plugin.h"
#include "dot_engine/profiler.h"
#include "renderer/renderer_include.h"
#include "dot_engine/ui/ui.h"
#include "dot_engine/model.h"
#include "dot_engine/model_bake.h"
#include "dot_engine/scene.h"
#include "dot_engine/render_modules.h"
#include "dot_engine/game.h"

typedef struct DOT_Engine
{
    String8 engine_name;
    RN_RenderCtx *renderer;
    DOT_RenderModules render_modules;
    DOT_Scene scene;
    DOT_Window window;
    DOT_UI ui;
    DOT_ModelBaker model_baker;
    DOT_AssetCache asset_cache;
    DOT_AppState app;
    HotReloadModule game_module;
    // DOT_AssetDB *asset_db;
    Arena *permanent_arena;
}DOT_Engine;

internal void dot_engine_init(DOT_Engine *engine, b32 headless);
internal void dot_engine_run(DOT_Engine *engine);
internal void dot_engine_shutdown(DOT_Engine *engine);
#endif // !DOT_ENGINE_H
