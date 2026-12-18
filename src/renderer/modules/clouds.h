#ifndef RN_CLOUDS_H
#define RN_CLOUDS_H

// On the renderer's permanent arena. Only reached through this pointer, so a hot reload can
// migrate it to a changed layout
BASE_STATE_REFLECTED(RN_CloudsData, rn_g_clouds_data);

typedef struct RN_CloudsModule
{
    RN_PSO         pso;
    RN_Texture     weather_map;
    RN_Texture     height_density;
    RN_Texture     noise;
    RN_Texture     detail_noise;
    RN_Texture     cirrus;
    RN_SamplerSlot repeat_sampler_slot;
    RN_SamplerSlot clamp_sampler_slot;
    u64            start_time_ns;
}RN_CloudsModule;

internal void rn_clouds_init(RN_RenderCtx *renderer, RN_CloudsModule *clouds);
internal void rn_clouds_shutdown(RN_RenderCtx *renderer, RN_CloudsModule *clouds);
internal void rn_clouds_register(RN_PassList *passes, RN_CloudsModule *clouds);
internal void rn_clouds_setup(RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);
internal void rn_clouds_record(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);

#endif // !RN_CLOUDS_H
