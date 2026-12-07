#ifndef RENDERER_PASSES_H
#define RENDERER_PASSES_H

enum
{
    RN_PASSES_MAX = 32,
};

typedef struct RN_FrameView
{
    f32x3 position;
    f32x3 forward;
    f32x3 right;
    f32x3 up;

    f32 fov_y;
    f32 aspect;
    f32 z_near;
    f32 z_far;

    f32x4x4 view_from_world;
    f32x4x4 clip_from_view;
    f32x4x4 clip_from_world;
}RN_FrameView;

typedef struct RN_MeshDraw
{
    f32x4x4 world_from_model;

    RB_GpuAddress indices;
    u32           index_count;

    RB_GpuAddress positions;
    RB_GpuAddress normals;
    RB_GpuAddress texcoords;
    RB_GpuAddress material;
}RN_MeshDraw;

// Every pass reads from it, earlier passes write what later ones read
// This will eventually become more like a DB rather than just hardcoding
// every type in here
typedef struct RN_PassBlackboard
{
    RN_FrameRenderTargets *targets;
    RN_FrameView           view;
    RN_SunLight            sun;

    RN_MeshDraw *mesh_draws;
    i64          mesh_draw_count;

    RB_GpuAddress shadow_map_sampling; // written by the shadow pass, read by the opaque pass
}RN_PassBlackboard;

typedef enum RN_PassStageKind
{
    RN_PassStageKind_Shadow,
    RN_PassStageKind_Opaque,
    RN_PassStageKind_Sky,
    RN_PassStageKind_PostProcess,
    RN_PassStageKind_UI,
    RN_PassStageKind_Count,
}RN_PassStageKind;

typedef void RN_PassRecordFn(RN_FrameRecordCtx *record, RN_PassBlackboard *blackboard, void *module);

// Runs in stage order, then by priority inside a stage: -1 runs right before the stage's 0, +1 right after
typedef struct RN_Pass
{
    String8          name;
    RN_PassStageKind stage;
    i32              priority;

    RN_PassRecordFn *record;
    void            *module;
}RN_Pass;

typedef struct RN_PassList
{
    RN_Pass passes[RN_PASSES_MAX];
    i64     pass_count;
}RN_PassList;

internal void rn_pass_register(RN_PassList *list, RN_Pass const *pass);
internal void rn_passes_record(RN_FrameRecordCtx *record, RN_PassList *list, RN_PassBlackboard *blackboard);

#endif // !RENDERER_PASSES_H
