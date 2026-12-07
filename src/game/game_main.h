#ifndef GAME_MAIN_H
#define GAME_MAIN_H

////////////////////////////////////////////////////////////////
/// GAME_TYPES

Reflect(DOT_Camera, {
    f32x3 position;
    f32   yaw;
    f32   pitch;
    f32   fov_y;
});

typedef struct DOT_GameState
{
    DOT_Model    model;
    DOT_EntityId model_entity;

    DOT_Camera camera;

    b8 ui_mode;
}DOT_GameState;

////////////////////////////////////////////////////////////////
/// GAME_FUNCTIONS


internal void    game_ui(DOT_AppState *app, DOT_UI *ui);

internal f32x3   dot_camera_forward(DOT_Camera *camera);
internal void    dot_camera_update(DOT_Camera *camera, DOT_Input *input, f32 dt);

#endif // !GAME_MAIN_H
