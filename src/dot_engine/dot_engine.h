#ifndef DOT_ENGINE_H
#define DOT_ENGINE_H

#define _GNU_SOURCE
#include "base/build_ctx.h"
#include "base/base_types.h"

//////////////////////////////////////////////////////
/// THIRD PARTY
///
#include "dot_engine/third_party.h"
#if !DOT_SPLIT_THIRD_PARTY
#   include "dot_engine/third_party.c"
#endif

//////////////////////////////////////////////////////
/// DOT

#if DOT_OS_WINDOWS
#  if DOT_ENGINE_IMPORT
#    define DOT_ENGINE_API __declspec(dllimport)
#  else
#    define DOT_ENGINE_API __declspec(dllexport)
#  endif
#else
#   define DOT_ENGINE_API __attribute__((visibility("default")))
#endif

#include "base/base_include.h"
#include "dot_engine/dot_engine_config.h"
#include "dot_engine/window.h"
#include "dot_engine/ui_input.h"

#include "dot_engine/setting.h"
#include "dot_engine/exit_point.h"
#include "dot_engine/plugin.h"
#include "dot_engine/profiler.h"
#include "renderer/renderer_include.h"
#include "dot_engine/reflect_ui.h"
#include "game/shaders/model_shared.h"
#include "dot_engine/model.h"
#include "dot_engine/game.h"

#include "dot_engine/exit_point.c"
#include "dot_engine/window.c"
#include "dot_engine/ui_input.c"
#include "dot_engine/reflect_ui.c"
#include "dot_engine/model.c"
#include "dot_engine/game.c"
#include "game/game_include.h"

typedef struct DOT_Engine
{
    String8 engine_name;
    RN_RenderCtx renderer;
    DOT_Window window;
    struct nk_context ui_ctx;
    UI_Input ui_input;
    UI_Render *ui_render;
    DOT_AssetCache asset_cache;
    DOT_AppState app;
    b32 ui_mode; // F1 toggle; holding Alt also frees the mouse for the UI
    // DOT_AssetDB *asset_db;
    Arena *permanent_arena;
}DOT_Engine;

internal void dot_engine_init(DOT_Engine *engine, b32 headless);
internal void dot_engine_run(DOT_Engine *engine);
internal void dot_engine_shutdown(DOT_Engine *engine);
#endif // !DOT_ENGINE_H
