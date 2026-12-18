#ifndef DOT_UI_H
#define DOT_UI_H

#define rfl_skip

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
internal void dot_ui_register(RN_PassList *passes, DOT_UI *ui);
internal void dot_ui_frame_begin(DOT_UI *ui, DOT_Input *input, i32x2 window_size);
internal void dot_ui_frame_end(DOT_UI *ui);
internal void dot_ui_setup(RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);
internal void dot_ui_record(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);

#endif // !DOT_UI_H
