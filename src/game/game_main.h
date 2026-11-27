#ifndef GAME_MAIN_H
#define GAME_MAIN_H

#include "game/shaders/triangle_shared.h"
#include "game/shaders/clouds_shared.h"

enum { DOT_SHADOW_MAP_SIZE = 2048 };

////////////////////////////////////////////////////////////////
/// GAME_TYPES

Reflect(DOT_Camera, {
    f32x3 position;
    f32   yaw;
    f32   pitch;
    f32   fov_y;
});

Reflect(DOT_ShadowParams, {
    b32   enabled;
    f32x3 center;
    f32   half_extent;
    f32   depth_range;
    f32   depth_bias;
    f32   normal_offset_texels;
});

typedef struct DOT_CloudsCtx
{
    DOT_CloudParams    params;
    RN_Pipeline        pipeline;
    RN_BindlessTexture weather_map;
    RN_BindlessTexture height_density;
    RN_BindlessTexture noise;
    RN_BindlessTexture detail_noise;
    RN_BindlessTexture cirrus;
    u32                repeat_sampler_slot;
    u32                clamp_sampler_slot;
    u64                start_time_ns;
}DOT_CloudsCtx;

typedef struct DOT_ShadowCtx
{
    DOT_ShadowParams   params;
    RN_BindlessTexture map;
    RB_RenderView      view;
    RN_Pipeline        pipeline;
}DOT_ShadowCtx;

typedef struct DOT_GameState
{
    RN_Pipeline   triangle_pipeline;
    RN_Pipeline   cube_pipeline;
    RN_Pipeline   model_pipeline;
    RB_GpuAddress triangle_mesh;
    RB_GpuAddress cube_mesh;
    DOT_Model     model;

    DOT_Camera    camera;
    DOT_SunLight  sun;
    DOT_CloudsCtx clouds;
    DOT_ShadowCtx shadow;

    b32           ui_mode;
}DOT_GameState;

////////////////////////////////////////////////////////////////
/// GAME_FUNCTIONS

internal RN_Pipeline game_pipeline_create(RN_RenderCtx *renderer, RN_PipelineDesc const *desc);

internal void    game_ui(DOT_AppState *app, DOT_UI *ui);
internal void    game_render(DOT_AppState *app);

internal f32x3   dot_camera_forward(DOT_Camera *camera);
internal void    dot_camera_update(DOT_Camera *camera, DOT_Input *input, f32 dt);

internal void    dot_clouds_init(DOT_CloudsCtx *clouds, RN_RenderCtx *renderer);
internal void    dot_clouds_shutdown(DOT_CloudsCtx *clouds, RN_RenderCtx *renderer);
internal void    dot_clouds_draw(DOT_CloudsCtx *clouds, RN_RenderCtx *renderer, DOT_Camera *camera, DOT_SunLight *sun, f32 aspect, f32 z_near, f32 z_far);

internal void    dot_shadow_init(DOT_ShadowCtx *shadow, RN_RenderCtx *renderer);
internal void    dot_shadow_shutdown(DOT_ShadowCtx *shadow, RN_RenderCtx *renderer);
internal f32x4x4 dot_shadow_light_view_proj(DOT_ShadowParams *params, DOT_SunLight *sun);
internal void    dot_shadow_draw(DOT_ShadowCtx *shadow, RN_RenderCtx *renderer, DOT_Model *model, f32x4x4 light_view_proj, f32x4x4 model_world);

#endif // !GAME_MAIN_H
