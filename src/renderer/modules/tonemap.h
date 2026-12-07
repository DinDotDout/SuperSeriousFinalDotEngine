#ifndef RN_TONEMAP_H
#define RN_TONEMAP_H

Reflect(RN_TonemapData, {
    f32 exposure;
    b8  bypass;
});

typedef struct RN_TonemapModule
{
    RN_TonemapData data;
    RN_PSO         pso;
}RN_TonemapModule;

internal void rn_tonemap_init(RN_RenderCtx *renderer, RN_TonemapModule *tonemap);
internal void rn_tonemap_shutdown(RN_RenderCtx *renderer, RN_TonemapModule *tonemap);
internal void rn_tonemap_record(RN_FrameRecordCtx *record, RN_PassBlackboard *blackboard, void *module);

#endif // !RN_TONEMAP_H
