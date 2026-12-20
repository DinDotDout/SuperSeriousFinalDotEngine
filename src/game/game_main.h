#ifndef GAME_MAIN_H
#define GAME_MAIN_H

////////////////////////////////////////////////////////////////
/// GAME_TYPES

typedef struct GameState
{
  DOT_Model    model;
  DOT_EntityId model_entity;

  DOT_Camera camera;

  b8 ui_mouse_capture;
}GameState;

////////////////////////////////////////////////////////////////
/// GAME_FUNCTIONS

internal void game_ui(DOT_AppState *app, DOT_UI *ui);
internal void game_camera_move(DOT_Camera *camera, DOT_Input *input, f32 dt);

#endif // !GAME_MAIN_H
