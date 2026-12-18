#ifndef RN_SHADOW_H
#define RN_SHADOW_H

enum
{
    RN_SHADOW_MAP_SIZE = 2048,
};

Reflect(RN_ShadowData, {
    b8    enabled;
    f32x3 center;
    f32   half_extent;
    f32   depth_range;
    f32   depth_bias;
    f32   normal_offset_texels;
});

// On the renderer's permanent arena. Only reached through this pointer, so a hot reload can
// migrate it to a changed layout
BASE_STATE_REFLECTED(RN_ShadowData, rn_g_shadow_data);

typedef struct RN_ShadowModule
{
    RN_PSO        pso;
    RB_FormatKind map_format;
}RN_ShadowModule;

internal void    rn_shadow_init(RN_RenderCtx *renderer, RN_ShadowModule *shadow);
internal void    rn_shadow_shutdown(RN_RenderCtx *renderer, RN_ShadowModule *shadow);
internal void    rn_shadow_register(RN_PassList *passes, RN_ShadowModule *shadow);
internal f32x4x4 rn_shadow_light_clip_from_world(RN_ShadowData *data, RN_SunLight *sun);
internal void    rn_shadow_setup(RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);
internal void    rn_shadow_prepare(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);
internal void    rn_shadow_record(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);

#endif // !RN_SHADOW_H
