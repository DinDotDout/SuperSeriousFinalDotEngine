////////////////////////////////////////////////////////////////
/// DOT_CAMERA_FUNCTIONS

internal f32x3
dot_camera_forward(DOT_Camera *camera)
{
    return v3(
        sinf(camera->yaw) * cosf(camera->pitch),
        sinf(camera->pitch),
        -cosf(camera->yaw) * cosf(camera->pitch));
}

internal void
dot_camera_update(DOT_Camera *camera, DOT_Window *dot_window, f32 dt)
{
    local_persist const f32 look_speed = 0.004f;
    local_persist const f32 move_speed = 35.0f;
    local_persist const f32 pitch_limit = DOT_PI*0.5f - 0.01f;

    RGFW_window *window = dot_window->window;
    if(!RGFW_window_isCaptured(window)){ return; } // UI mode (F1)
    f32 mouse_dx = dot_window->mouse_delta.x, mouse_dy = dot_window->mouse_delta.y;
    camera->yaw   += mouse_dx * look_speed;
    camera->pitch  = DOT_CLAMP(camera->pitch - mouse_dy*look_speed, -pitch_limit, pitch_limit);

    f32x3 forward = dot_camera_forward(camera);
    f32x3 right   = f32x3_normalize(f32x3_cross(forward, f32x3_up));

    f32x3 move = f32x3_zero;
    if(RGFW_window_isKeyDown(window, RGFW_keyW)){ move = f32x3_add(move, forward); }
    if(RGFW_window_isKeyDown(window, RGFW_keyS)){ move = f32x3_sub(move, forward); }
    if(RGFW_window_isKeyDown(window, RGFW_keyD)){ move = f32x3_add(move, right); }
    if(RGFW_window_isKeyDown(window, RGFW_keyA)){ move = f32x3_sub(move, right); }
    if(RGFW_window_isKeyDown(window, RGFW_keyE) || RGFW_window_isMouseDown(window, RGFW_mouseLeft)){ move = f32x3_add(move, f32x3_up); }
    if(RGFW_window_isKeyDown(window, RGFW_keyQ) || RGFW_window_isMouseDown(window, RGFW_mouseRight)){ move = f32x3_sub(move, f32x3_up); }

    camera->position = f32x3_add(camera->position, f32x3_scale(f32x3_normalize(move), move_speed*dt));
}
