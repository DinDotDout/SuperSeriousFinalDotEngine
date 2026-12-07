// Before base, whose qualifier macros (global, internal) collide with names in these headers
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
#if !DOT_HOT_RELOAD
#   include "game/game_include.h"
#endif

DOT_BOOT_SETTING(u32,"Core",          g_core_reserve_memory_size_b, DOT_MB(512));
DOT_BOOT_SETTING(u32,"ThreadContext", g_per_thread_reserve_temp_arena_size_b, DOT_MB(128));
DOT_BOOT_SETTING(u32,"ThreadContext", g_per_thread_temp_arena_count, 2);

DOT_BOOT_SETTING(u32,"Engine", g_engine_reserve_memory_size_b, DOT_GB(1));

enum
{
    DOT_FPS_WINDOW_MS = 500,
};

typedef ProgramEntryFlag DOT_EngineModeKind;
enum{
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

int
entry_point(int argc, String8 arg_values[])
{
    Arena *core_arena = arena_create(.reserve_size = g_core_reserve_memory_size_b, .name = str8("Core Arena"));
    threadctx_init(g_per_thread_temp_arena_count, g_per_thread_reserve_temp_arena_size_b);
    rfl_init(core_arena);

    dot_settings_register_all(core_arena);
    dot_settings_apply_config(core_arena, str8(DOT_ENGINE_CONFIG_PATH));

    b32 show_help = program_entry_flags_apply(ArrayCount(flag_table), flag_table, argc, arg_values);
    if(show_help){
        arena_destroy(core_arena);
        return(0);
    }
    b32 headless = g_engine_mode != DOT_EngineRunModeKind_Default;

    DOT_Engine engine = {.engine_name = str8("Super Serious Final Dot Engine")};
    dot_engine_init(&engine, headless);

    partial_switch_begin(g_engine_mode){
    case DOT_EngineRunModeKind_TestsRun:  dot_test_suites_run();   arena_destroy(core_arena); return 0;
    case DOT_EngineRunModeKind_TestsList: dot_test_suites_print(); arena_destroy(core_arena); return 0;
    }partial_switch_end;

    dot_engine_run(&engine);
    dot_engine_shutdown(&engine);
    arena_destroy(core_arena);

    return(0);
}

internal void
dot_engine_init(DOT_Engine *engine, b32 headless)
{
    engine->permanent_arena = arena_create(.reserve_size = g_engine_reserve_memory_size_b, .name = str8("DOT_Engine Arena"));
    dot_settings_print_all(engine->permanent_arena);
    plugins_init();

    if(!headless){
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

        dot_model_baker_init(&engine->model_baker, engine->renderer->device);
        dot_asset_cache_init(engine->renderer->permanent_arena, engine->renderer, &engine->model_baker, &engine->asset_cache);

        DOT_PROFILE_BLOCK("Game init"){ dot_app_init(&engine->app, &engine->game_module, engine->permanent_arena, engine->renderer, &engine->render_modules, &engine->scene, &engine->window, &engine->ui, &engine->asset_cache); }
    }
}

internal void
dot_engine_run(DOT_Engine *engine)
{
    DOT_AppState *app = &engine->app;
    u64 fps_window_start_ns = os_time_ns();
    u32 fps_frame_count     = 0;
    u64 last_frame_ns       = 0;
    b32 keep_running        = true;
    while(keep_running && !dot_window_should_close(&engine->window) && !exit_point_requested()){
        DOT_PROFILE_BLOCK("Poll events"){ dot_window_poll_events(&engine->window); }
        DOT_PROFILE_BLOCK("Game reload"){ dot_app_reload(app, &engine->game_module); }
        i32x2 window_size = dot_window_get_size(&engine->window);
        dot_ui_frame_begin(&engine->ui, &engine->window.input, window_size);

        fps_frame_count += 1;
        u64 now_ns = os_time_ns();
        f32 dt = last_frame_ns == 0 ? 0.0f : cast(f32)(now_ns - last_frame_ns) / 1e9f;
        last_frame_ns = now_ns;
        app->dt = dt;
        u64 fps_elapsed_ns     = now_ns - fps_window_start_ns;
        b32 fps_window_elapsed = fps_elapsed_ns >= MS_TO_NS(DOT_FPS_WINDOW_MS);
        if(fps_window_elapsed){
            app->fps            = cast(f64)fps_frame_count * 1e9 / cast(f64)fps_elapsed_ns;
            app->frame_ms       = cast(f64)fps_elapsed_ns / 1e6 / cast(f64)fps_frame_count;
            fps_frame_count     = 0;
            fps_window_start_ns = now_ns;
        }

        i32x2 framebuffer_size = dot_window_get_framebuffer_size(&engine->window);
        DOT_PROFILE_BLOCK("Frame begin"){   rn_frame_begin(engine->renderer, framebuffer_size); }
        DOT_PROFILE_BLOCK("Game tick"){     keep_running = game_api.tick(app); }
        if(!dot_window_is_minimized(&engine->window)){
            DOT_PROFILE_BLOCK("Render passes"){ dot_render_modules_record(&engine->render_modules, engine->renderer, &engine->scene); }
        }
                                            dot_ui_frame_end(&engine->ui);
        DOT_PROFILE_BLOCK("Frame end"){     rn_frame_end(engine->renderer); }
        DOT_PROFILE_FRAME_MARK();
    }
}

internal void
dot_engine_shutdown(DOT_Engine *engine)
{
    dot_asset_cache_end(&engine->asset_cache);
    dot_model_baker_end(&engine->model_baker);
    dot_render_modules_shutdown(&engine->render_modules, engine->renderer);
    dot_ui_shutdown(&engine->ui, engine->renderer);
    rn_destroy(engine->renderer);
    arena_destroy(engine->app.transient_arena);
    arena_destroy(engine->app.permanent_arena);
    dot_window_shutdown(&engine->window);
    plugins_shutdown();
    threadctx_shutdown();
    arena_destroy(engine->permanent_arena);
}
