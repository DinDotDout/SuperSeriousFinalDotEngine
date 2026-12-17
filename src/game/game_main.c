////////////////////////////////////////////////////////////////
/// GAME_CONTRACT

internal SizeAlign
game_state_size_align(void)
{
    SizeAlign result = {
        .size  = cast(i64)sizeof(GameState),
        .align = cast(i64)AlignOf(GameState),
    };
    return(result);
}

internal b32
game_init(DOT_AppState *app)
{
    GameState *state = app->game;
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
    DOT_PROFILE_BLOCK("Model load"){ state->model = dot_model_load(model_path); }

    f32x4x4 world_from_model = f32x4x4_from_trs(f32x3_zero, quat_identity(), v3(20.0f, 20.0f, 20.0f));
    state->model_entity = dot_scene_model_spawn(scene, &state->model, world_from_model);

    return true;
}

internal b32
game_tick(DOT_AppState *app)
{
    GameState     *state   = app->game;
    DOT_Input         *input   = &app->window->input;

    game_ui(app, app->ui);

    // F1 toggles UI mode, holding Alt also frees the mouse for the UI
    if(input->key_pressed[DOT_KeyKind_F1]){ state->ui_mode = !state->ui_mode; }
    b32 alt_down = input->key_down[DOT_KeyKind_AltL] || input->key_down[DOT_KeyKind_AltR];
    dot_window_set_mouse_capture(app->window, !(state->ui_mode || alt_down));

    game_camera_move(&state->camera, input, app->dt);
    DOT_SceneCamera camera = {
        .position = state->camera.position,
        .forward  = dot_camera_forward(&state->camera),
        .fov_y    = state->camera.fov_y,
        .z_near   = 0.1f,
        .z_far    = 5000.0f,
    };
    dot_scene_camera_set(app->scene, &camera);

    return(!exit_point_requested());
}

internal void
game_ui(DOT_AppState *app, DOT_UI *ui)
{
    GameState     *state   = app->game;
    if(!dot_ui_push_window(ui, str8("Game"), 630.0f, 50.0f, 320.0f, 200.0f)){
        return;
    }
    if(dot_ui_push_scope(ui, str8("Camera"), true)){
        dot_ui_inspect(ui, rfl_any(DOT_Camera, &state->camera));
        dot_ui_pop_scope(ui);
    }
    dot_ui_pop_window(ui);
}

internal void
game_camera_move(DOT_Camera *camera, DOT_Input *input, f32 dt)
{
    local_persist const f32 look_speed = 0.004f;
    local_persist const f32 move_speed = 35.0f;
    local_persist const f32 pitch_limit = DOT_PI*0.5f - 0.01f;

    if(!input->mouse_captured){ return; } // UI mode (F1)
    f32 mouse_dx = input->mouse_delta.x, mouse_dy = input->mouse_delta.y;
    camera->yaw   += mouse_dx * look_speed;
    camera->pitch  = DOT_CLAMP(camera->pitch - mouse_dy*look_speed, -pitch_limit, pitch_limit);

    f32x3 forward = dot_camera_forward(camera);
    f32x3 right   = f32x3_normalize(f32x3_cross(forward, f32x3_up));

    b8 *keys = input->key_down;
    f32x3 move = f32x3_zero;
    if(keys[DOT_KeyKind_W]){ move = f32x3_add(move, forward); }
    if(keys[DOT_KeyKind_S]){ move = f32x3_sub(move, forward); }
    if(keys[DOT_KeyKind_D]){ move = f32x3_add(move, right); }
    if(keys[DOT_KeyKind_A]){ move = f32x3_sub(move, right); }
    if(keys[DOT_KeyKind_E] || input->mouse_down[DOT_MouseButtonKind_Left]){  move = f32x3_add(move, f32x3_up); }
    if(keys[DOT_KeyKind_Q] || input->mouse_down[DOT_MouseButtonKind_Right]){ move = f32x3_sub(move, f32x3_up); }

    camera->position = f32x3_add(camera->position, f32x3_scale(f32x3_normalize(move), move_speed*dt));
}
