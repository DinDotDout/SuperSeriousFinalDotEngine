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
  RB_IndexKind  index_kind;
  u32           index_count;

  RB_GpuAddress positions;
  RB_GpuAddress normals;
  RB_GpuAddress texcoords;
  RB_GpuAddress material;
}RN_MeshDraw;

// How passes hand data to each other. Graph resources are published during setup, CPU frame data
// is written before execute and only read while recording
struct RN_RenderGraphBlackboard
{
  i32x2 extent;

  RN_RenderGraphResource swapchain;
  RN_RenderGraphResource output_color;
  RN_RenderGraphResource depth;
  RN_RenderGraphResource shadow_map; // no resource while shadows are disabled

  RN_FrameView view;
  RN_SunLight  sun;

  RN_MeshDraw *mesh_draws;
  i64          mesh_draw_count;

  RB_GpuAddress shadow_map_sampling; // written by the shadow prepare, read by the opaque pass
};

typedef enum RN_PassStageKind
{
  RN_PassStageKind_Shadow,
  RN_PassStageKind_Opaque,
  RN_PassStageKind_Sky,
  RN_PassStageKind_PostProcess,
  RN_PassStageKind_UI,
  RN_PassStageKind_Count,
}RN_PassStageKind;

// Adds the module's passes and resources to the graph; adds nothing while the module is disabled
typedef void RN_PassSetupFn(RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);

// Writes CPU frame data other passes read, after the graph is realized and before it executes
typedef void RN_PassPrepareFn(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);

// Set up in stage order, then by priority inside a stage: -1 runs right before the stage's 0, +1 right after.
// Setup order is the graph's recording order
typedef struct RN_Pass
{
  String8          name;
  RN_PassStageKind stage;
  i32              priority;

  RN_PassSetupFn   *setup;
  RN_PassPrepareFn *prepare; // optional
  void             *module;
}RN_Pass;

typedef struct RN_PassList
{
  RN_Pass passes[RN_PASSES_MAX];
  i64     pass_count;
}RN_PassList;

internal void rn_pass_register(RN_PassList *list, const RN_Pass *pass);
internal void rn_frame_targets_add(RN_RenderCtx *renderer, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard);
internal void rn_passes_setup(RN_RenderGraph *graph, RN_PassList *list, RN_RenderGraphBlackboard *blackboard);
internal void rn_passes_prepare(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_PassList *list, RN_RenderGraphBlackboard *blackboard);
internal void rn_draw_mesh(RB_CommandList cmd, RB_GpuAddress root, const RN_MeshDraw *draw);

#endif // !RENDERER_PASSES_H
