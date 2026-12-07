////////////////////////////////////////////////////////////////
/// GAME_CONTRACT

internal SizeAlign
game_state_size_align(void)
{
    SizeAlign result = {
        .size  = cast(i64)sizeof(DOT_GameState),
        .align = cast(i64)DOT_ALIGNOF(DOT_GameState),
    };
    return(result);
}

internal b32
game_init(DOT_AppState *app)
{
    DOT_GameState *state = app->game;
    DOT_Scene     *scene = app->scene;

    state->camera.position = v3(0.0f, 0.6f, 4.0f);
    state->camera.fov_y    = DOT_PI * 0.4f;
    scene->sun = (RN_SunLight){
        .direction      = { .x = 0.0f, .y = 0.7f, .z = 0.7f },
        .energy         = 14.0f,
        .color          = { .x = 1.0f, .y = 0.9f, .z = 0.6f },
        .ambient_energy = 0.4f,
        .ambient_color  = { .x = 0.604f, .y = 0.604f, .z = 1.0f },
    };

    // String8 model_path = str8(DOT_GAME_ASSET_PATH"glTF-Sample-Assets/Models/Cube/glTF/Cube.gltf");
    // String8 model_path = str8(DOT_GAME_ASSET_PATH"glTF-Sample-Assets/Models/Avocado/glTF/Avocado.gltf");
    String8 model_path = str8(DOT_GAME_ASSET_PATH"glTF-Sample-Assets/Models/Sponza/glTF/Sponza.gltf");
    DOT_PROFILE_BLOCK("Model load"){ state->model = dot_model_load(app->asset_cache, model_path); }

    f32x4x4 world_from_model = f32x4x4_from_trs(f32x3_zero, quat_identity(), v3(20.0f, 20.0f, 20.0f));
    state->model_entity = dot_scene_model_spawn(scene, &state->model, world_from_model);

    return true;
}

internal b32
game_tick(DOT_AppState *app)
{
    DOT_GameState     *state   = app->game;
    DOT_RenderModules *modules = app->render_modules;
    DOT_Input         *input   = &app->window->input;

    game_ui(app, app->ui);

    // F1 toggles UI mode, holding Alt also frees the mouse for the UI
    if(input->key_pressed[DOT_KeyKind_F1]){ state->ui_mode = !state->ui_mode; }
    b32 alt_down = input->key_down[DOT_KeyKind_AltL] || input->key_down[DOT_KeyKind_AltR];
    dot_window_set_mouse_capture(app->window, !(state->ui_mode || alt_down));

    dot_camera_update(&state->camera, input, app->dt);
    DOT_SceneCamera camera = {
        .position = state->camera.position,
        .forward  = dot_camera_forward(&state->camera),
        .fov_y    = state->camera.fov_y,
        .z_near   = 0.1f,
        .z_far    = 5000.0f,
    };
    dot_scene_camera_set(app->scene, &camera);

    RN_CloudDebugView clouds_debug_view = modules->clouds.data.debug_view;
    modules->tonemap.data.bypass = clouds_debug_view != RN_CloudDebugView_Final
                                && clouds_debug_view != RN_CloudDebugView_CloudColor;

    return(!exit_point_requested());
}

internal void
game_ui(DOT_AppState *app, DOT_UI *ui)
{
    DOT_GameState     *state   = app->game;
    DOT_RenderModules *modules = app->render_modules;
    dot_ui_stats(ui, dot_window_get_size(app->window), app->fps, app->frame_ms);
    dot_ui_demo(ui);
    if(!dot_ui_push_window(ui, str8("Inspector"), 300.0f, 50.0f, 320.0f, 400.0f)){
        return;
    }
    if(dot_ui_push_scope(ui, str8("Camera"), true)){
        dot_ui_inspect(ui, rfl_any(DOT_Camera, &state->camera));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Sun"), false)){
        dot_ui_inspect(ui, rfl_any(RN_SunLight, &app->scene->sun));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Shadows"), false)){
        dot_ui_inspect(ui, rfl_any(RN_ShadowData, &modules->shadow.data));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Clouds"), false)){
        dot_ui_inspect(ui, rfl_any(RN_CloudsData, &modules->clouds.data));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Tonemap"), false)){
        dot_ui_value(ui, str8("exposure"), rfl_any(f32, &modules->tonemap.data.exposure));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Settings"), false)){
        dot_ui_settings(ui);
        dot_ui_pop_scope(ui);
    }
    dot_ui_pop_window(ui);
}
