// Base features the engine uses (base/base_config.h)
#define DOT_APP_MAIN                        1
#define DOT_WORKING_DIRECTORY_PROJECT_ROOT  1
#define DOT_CRASH_HANDLERS                  1
#define DOT_HOT_RELOAD_MODULE_NAME          "dot_engine"

#include "base/build_ctx.h"
#if !DOT_SPLIT_THIRD_PARTY
#   include "dot_engine/third_party.c"
#endif
#include "dot_engine/dot_engine.h"

#include "renderer/renderer_include.c"
#include "dot_engine/window.c"
#include "dot_engine/ui/ui.c"
#include "dot_engine/model.c"
#include "dot_engine/model_bake.c"
#include "dot_engine/scene.c"
#include "dot_engine/render_modules.c"
#include "dot_engine/game.c"
#include "game/game_include.h"

b32
app_create(i32 arg_count, String8 arg_values[])
{
    g_engine = dot_engine_create(arg_count, arg_values);
    b32 res = g_engine != NULL;
    return(res);
}

b32
app_tick(void)
{
    b32 res = dot_engine_tick(g_engine);
    return(res);
}

void
app_destroy(void)
{
    dot_engine_destroy(g_engine);
    g_engine = NULL;
}

DOT_BOOT_SETTING(u32,"Core",          g_core_reserve_memory_size_b, DOT_MB(512));
DOT_BOOT_SETTING(u32,"ThreadContext", g_per_thread_reserve_temp_arena_size_b, DOT_MB(128));
DOT_BOOT_SETTING(u32,"ThreadContext", g_per_thread_temp_arena_count, 2);

DOT_BOOT_SETTING(u32,"Engine", g_engine_reserve_memory_size_b, DOT_GB(1));

enum
{
    DOT_FPS_WINDOW_MS = 500,
};

typedef ProgramEntryFlag DOT_EngineModeKind;
enum
{
    DOT_EngineRunModeKind_Default,
    DOT_EngineRunModeKind_TestsRun,
    DOT_EngineRunModeKind_TestsList,
};

global DOT_EngineModeKind g_engine_mode = DOT_EngineRunModeKind_Default;

internal void
dot_engine_set_mode(DOT_EngineModeKind mode)
{
    g_engine_mode = mode;
}

internal read_only ProgramEntryFlagCtx flag_table[] = {
    { .flag = str8_lit("-tests-run"),  .flag_desc = str8_lit("Run test suite"),                                    .set_int = dot_engine_set_mode,   .int_value = DOT_EngineRunModeKind_TestsRun  },
    { .flag = str8_lit("-tests-list"), .flag_desc = str8_lit("Show test suite"),                                   .set_int = dot_engine_set_mode,   .int_value = DOT_EngineRunModeKind_TestsList },
    { .flag = str8_lit("-exit-at"),    .flag_desc = str8_lit("Shut down once the named point is hit (<name>)"),    .set_string = exit_point_set_target                                             },
    { .flag = str8_lit("-log_warn"),   .flag_desc = str8_lit("Only log warnings and errors"),                      .set_int = log_set_min_severity,  .int_value = LOG_SeverityKind_Warning            },
    { .flag = str8_lit("-log_error"),  .flag_desc = str8_lit("Only log errors"),                                   .set_int = log_set_min_severity,  .int_value = LOG_SeverityKind_Error              },
#if DOT_OS_LINUX
    { .flag = str8_lit("-x11"),        .flag_desc = str8_lit("Use X11 instead of Wayland"),                        .set_int = dot_window_set_system, .int_value = DOT_WindowSystemKind_X11      },
    { .flag = str8_lit("-wayland"),    .flag_desc = str8_lit("Use Wayland (default, falls back to X11)"),          .set_int = dot_window_set_system, .int_value = DOT_WindowSystemKind_Wayland  },
#endif
};

internal DOT_Engine *
dot_engine_create(i32 arg_count, String8 arg_values[])
{
    Arena *core_arena = arena_create(.reserve_size = g_core_reserve_memory_size_b, .name = str8("Core Arena"));
    threadctx_init(g_per_thread_temp_arena_count, g_per_thread_reserve_temp_arena_size_b);
    rfl_init(core_arena);

    DOT_Engine *engine  = push_struct(core_arena, DOT_Engine);
    engine->engine_name = str8("Super Serious Final Dot Engine");
    engine->core_arena  = core_arena;
    g_engine            = engine;
    g_settings          = &engine->settings;

    dot_settings_register_all(core_arena);
    dot_settings_apply_config(core_arena, str8(DOT_ENGINE_CONFIG_PATH));

    b32 should_close = program_entry_flags_apply(CountOfArray(flag_table), flag_table, arg_count, arg_values);

    engine->permanent_arena = arena_create(.reserve_size = g_engine_reserve_memory_size_b, .name = str8("DOT_Engine Arena"));
    plugins_init();

    b32 is_headless = g_engine_mode != DOT_EngineRunModeKind_Default;
    b32 should_run  = !should_close && !is_headless;

    if(!should_close){
        dot_settings_print_all(engine->permanent_arena);
    }

    if(!should_close && is_headless){
        partial_switch_begin(g_engine_mode){
        case DOT_EngineRunModeKind_TestsRun:  dot_test_suites_run();   break;
        case DOT_EngineRunModeKind_TestsList: dot_test_suites_print(); break;
        }partial_switch_end;
    }

    if(should_run){
#if DOT_OS_LINUX
        if(rn_renderdoc_attached()){
            if(dot_g_window_system == DOT_WindowSystemKind_Default){
                log_info("RenderDoc detected, using X11 since it can't capture Wayland");
                dot_window_set_system(DOT_WindowSystemKind_X11);
            }else if(dot_g_window_system == DOT_WindowSystemKind_Wayland){
                log_warning("RenderDoc detected but -wayland was requested; RenderDoc can't capture Wayland");
            }
        }
#endif
        DOT_PROFILE_BLOCK("Window init"){ dot_window_init(&engine->window, engine->engine_name); }
        OS_NativeWindow native_window = dot_window_get_native(&engine->window);
        DOT_PROFILE_BLOCK("Renderer create"){ engine->renderer = rn_create(native_window); }
        dot_ui_init(&engine->ui, engine->permanent_arena, engine->renderer);
        dot_render_modules_init(&engine->render_modules, engine->renderer, &engine->ui);

        dot_model_importer_init(&engine->model_importer, engine->renderer);
        dot_model_store_init(engine->renderer->permanent_arena, engine->renderer, &engine->model_store);

        DOT_PROFILE_BLOCK("Game init"){ dot_app_init(&engine->app, engine->renderer, &engine->render_modules, &engine->scene, &engine->window, &engine->ui); }
        engine->fps_window_start_ns = os_time_ns();
    }

    if(!should_run){
        dot_engine_destroy(engine);
        engine = NULL;
    }
    return(engine);
}

internal void
dot_engine_ui(DOT_Engine *engine)
{
    DOT_UI *ui        = &engine->ui;
    i32x2 window_size = dot_window_get_size(&engine->window);
    dot_ui_stats(ui, window_size, engine->app.fps, engine->app.frame_ms);
    dot_ui_demo(ui);
    if(!dot_ui_push_window(ui, str8("Engine"), 300.0f, 50.0f, 320.0f, 400.0f)){
        return;
    }
    if(dot_ui_push_scope(ui, str8("Sun"), false)){
        dot_ui_inspect(ui, rfl_any(RN_SunLight, &engine->scene.sun));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Shadows"), false)){
        dot_ui_inspect(ui, rfl_any(RN_ShadowData, rn_g_shadow_data));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Clouds"), false)){
        dot_ui_inspect(ui, rfl_any(RN_CloudsData, rn_g_clouds_data));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Tonemap"), false)){
        dot_ui_inspect(ui, rfl_any(RN_TonemapData, rn_g_tonemap_data));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Settings"), false)){
        dot_ui_settings(ui);
        dot_ui_pop_scope(ui);
    }
    dot_ui_pop_window(ui);
}

internal b32
dot_engine_tick(DOT_Engine *engine)
{
    b32 is_stop_requested = dot_window_should_close(&engine->window) || exit_point_requested();
    if(is_stop_requested){
        return(false);
    }

    DOT_AppState *app = &engine->app;
    DOT_PROFILE_BLOCK("Poll events"){ dot_window_poll_events(&engine->window); }
    i32x2 window_size = dot_window_get_size(&engine->window);
    dot_ui_frame_begin(&engine->ui, &engine->window.input, window_size);

    engine->fps_frame_count += 1;
    u64 now_ns = os_time_ns();
    f32 dt = engine->last_frame_ns == 0 ? 0.0f : cast(f32)(now_ns - engine->last_frame_ns) / 1e9f;
    engine->last_frame_ns = now_ns;
    app->dt = dt;
    u64 fps_elapsed_ns     = now_ns - engine->fps_window_start_ns;
    b32 fps_window_elapsed = fps_elapsed_ns >= MS_TO_NS(DOT_FPS_WINDOW_MS);
    if(fps_window_elapsed){
        app->fps                    = cast(f64)engine->fps_frame_count * 1e9 / cast(f64)fps_elapsed_ns;
        app->frame_ms               = cast(f64)fps_elapsed_ns / 1e6 / cast(f64)engine->fps_frame_count;
        engine->fps_frame_count     = 0;
        engine->fps_window_start_ns = now_ns;
    }

    b32 keep_running = true;
    i32x2 framebuffer_size = dot_window_get_framebuffer_size(&engine->window);
    DOT_PROFILE_BLOCK("Frame begin"){   rn_frame_begin(engine->renderer, framebuffer_size); }
    DOT_PROFILE_BLOCK("Engine UI"){     dot_engine_ui(engine); }
    DOT_PROFILE_BLOCK("Game tick"){     keep_running = game_api.tick(app); }
    if(!dot_window_is_minimized(&engine->window)){
        DOT_PROFILE_BLOCK("Render passes"){ dot_render_modules_record(&engine->render_modules, engine->renderer, &engine->scene); }
    }
                                        dot_ui_frame_end(&engine->ui);
    DOT_PROFILE_BLOCK("Frame end"){     rn_frame_end(engine->renderer); }
    DOT_PROFILE_FRAME_MARK();
    return(keep_running);
}

internal void
dot_engine_destroy(DOT_Engine *engine)
{
    Assert(engine);
    b32 has_renderer = engine->renderer != NULL;
    if(has_renderer){
        dot_model_store_end(&engine->model_store);
        dot_model_importer_end(&engine->model_importer);
        dot_render_modules_shutdown(&engine->render_modules, engine->renderer);
        dot_ui_shutdown(&engine->ui, engine->renderer);
        rn_destroy(engine->renderer);
        arena_destroy(engine->app.transient_arena);
        arena_destroy(engine->app.permanent_arena);
        dot_window_shutdown(&engine->window);
    }
    plugins_shutdown();
    arena_destroy(engine->permanent_arena);
    threadctx_shutdown();
    arena_destroy(engine->core_arena);
}

////////////////////////////////////////////////////////////////
/// DOT_ENGINE_MODEL_FUNCTIONS

DOT_ENGINE_API DOT_Model
dot_model_load(String8 gltf_path)
{
    DOT_ModelStore    *store    = &g_engine->model_store;
    DOT_ModelImporter *importer = &g_engine->model_importer;
    Scratch s = scratch_begin(0,0);
    String8 baked_path = dot_model_baked_path(s.arena, gltf_path);

    bool baked = !os_file_is_newer(gltf_path, baked_path);
    if(baked){
        OS_File file = os_file_open(baked_path, OS_FileAccessFlag_Read);
        DOT_ModelFileHeader header = {0};
        baked = os_file_is_open(file) && os_file_read_at(file, 0, &header, sizeof(header)).size == cast(i64)sizeof(header) &&
                header.magic == DOT_MODEL_FILE_MAGIC && header.version == DOT_MODEL_FILE_VERSION;
        os_file_close(file);
    }
    DOT_Model model = {0};
    if(baked){
        DOT_PROFILE_BLOCK("Baked model load"){
            model = dot_model_store_load_dotm(store, baked_path);
        }
    }else{
        log_info("Baking {} into {}", fmt_str8(gltf_path), fmt_str8(baked_path));
        DOT_PROFILE_BLOCK("Model bake"){
            RB_DeviceInfo device_info = rb_device_info(g_engine->renderer->device);
            model = dot_model_import(importer, store, gltf_path, baked_path, device_info.has_texture_compression_bc);
        }
    }
    scratch_end(s);
    return(model);
}

DOT_ENGINE_API void
dot_model_destroy(DOT_Model *model)
{
    dot_model_store_release(&g_engine->model_store, model);
}
