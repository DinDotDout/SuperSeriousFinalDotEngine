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

// Engine functions the game calls. The game is built into the engine image
#define DOT_ENGINE_API internal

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

// Lives at the start of the core arena, which also holds the settings and reflection registries
typedef struct DOT_Engine
{
    String8 engine_name;
    RN_RenderCtx *renderer;
    DOT_RenderModules render_modules;
    DOT_Scene scene;
    DOT_Window window;
    DOT_UI ui;
    DOT_ModelImporter model_importer;
    DOT_ModelStore model_store;
    DOT_AppState app;
    // DOT_AssetDB *asset_db;

    Arena *core_arena;
    Arena *permanent_arena;

    DOT_Settings settings;

    u64 fps_window_start_ns;
    u32 fps_frame_count;
    u64 last_frame_ns;
}DOT_Engine;

BASE_STATE(DOT_Engine, g_engine);

// create returns NULL when nothing is left to run (help, tests)
internal DOT_Engine *dot_engine_create(i32 arg_count, String8 arg_values[]);
internal b32         dot_engine_tick(DOT_Engine *engine);
internal void        dot_engine_ui(DOT_Engine *engine);
internal void        dot_engine_destroy(DOT_Engine *engine);

DOT_ENGINE_API DOT_Model dot_model_load(String8 gltf_path);
DOT_ENGINE_API void      dot_model_destroy(DOT_Model *model);

#endif // !DOT_ENGINE_H
