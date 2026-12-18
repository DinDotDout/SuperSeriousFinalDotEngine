#ifndef RN_TONEMAP_H
#define RN_TONEMAP_H

Reflect(RN_TonemapData, {
    f32 exposure;
    b8  bypass;
});

// On the renderer's permanent arena. Only reached through this pointer, so a hot reload can
// migrate it to a changed layout
BASE_STATE_REFLECTED(RN_TonemapData, rn_g_tonemap_data);

typedef struct RN_TonemapModule
{
    RN_PSO pso;
}RN_TonemapModule;

internal void rn_tonemap_init(RN_RenderCtx *renderer, RN_TonemapModule *tonemap);
internal void rn_tonemap_shutdown(RN_RenderCtx *renderer, RN_TonemapModule *tonemap);
internal void rn_tonemap_register(RN_PassList *passes, RN_TonemapModule *tonemap);
internal void rn_tonemap_setup(RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);
internal void rn_tonemap_record(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);

#endif // !RN_TONEMAP_H
