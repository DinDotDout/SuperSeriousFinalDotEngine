#ifndef RN_OPAQUE_H
#define RN_OPAQUE_H

typedef struct RN_OpaqueModule
{
    RN_PSO pso;
}RN_OpaqueModule;

internal void rn_opaque_init(RN_RenderCtx *renderer, RN_OpaqueModule *opaque);
internal void rn_opaque_shutdown(RN_RenderCtx *renderer, RN_OpaqueModule *opaque);
internal void rn_opaque_register(RN_PassList *passes, RN_OpaqueModule *opaque);
internal void rn_opaque_setup(RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);
internal void rn_opaque_record(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);

#endif // !RN_OPAQUE_H
