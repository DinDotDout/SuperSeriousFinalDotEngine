#ifndef DOT_UI_H
#define DOT_UI_H

#define rfl_skip

// Colors get a color picker in the inspector
typedef f32x3 f32rgb;
typedef f32x4 f32rgba;

ReflectExtern(f32rgb,  { f32 r, g, b; });
ReflectExtern(f32rgba, { f32 r, g, b, a; });

////////////////////////////////////////////////////////////////
/// DOT_UI_TYPES

typedef struct DOT_UI
{
    void *backend;
}DOT_UI;

////////////////////////////////////////////////////////////////
/// DOT_UI_FUNCTIONS

// A push that returns true needs its pop, one that returns false does not
DOT_ENGINE_API b32  dot_ui_push_window(DOT_UI *ui, String8 title, f32 x, f32 y, f32 width, f32 height);
DOT_ENGINE_API void dot_ui_pop_window(DOT_UI *ui);
DOT_ENGINE_API b32  dot_ui_push_scope(DOT_UI *ui, String8 label, b32 open);
DOT_ENGINE_API void dot_ui_pop_scope(DOT_UI *ui);
DOT_ENGINE_API void dot_ui_inspect(DOT_UI *ui, RFL_Any value);
DOT_ENGINE_API void dot_ui_value(DOT_UI *ui, String8 label, RFL_Any value);

// Ready made panels
DOT_ENGINE_API void dot_ui_stats(DOT_UI *ui, i32x2 window_size, f64 fps, f64 frame_ms);
DOT_ENGINE_API void dot_ui_demo(DOT_UI *ui);
DOT_ENGINE_API void dot_ui_settings(DOT_UI *ui);

internal void dot_ui_init(DOT_UI *ui, Arena *arena, RN_RenderCtx *renderer);
internal void dot_ui_shutdown(DOT_UI *ui, RN_RenderCtx *renderer);
internal void dot_ui_frame_begin(DOT_UI *ui, DOT_Input *input);
internal void dot_ui_draw(DOT_UI *ui, RN_RenderCtx *renderer, i32x2 window_size);

#endif // !DOT_UI_H
