#ifndef RENDERER_RENDER_GRAPH_H
#define RENDERER_RENDER_GRAPH_H

enum
{
  RN_RENDER_GRAPH_USES_PER_PASS_MAX = 16,
};

typedef enum RN_RenderGraphPassKind
{
  RN_RenderGraphPassKind_Raster,
  RN_RenderGraphPassKind_Compute,
  RN_RenderGraphPassKind_Task,
  RN_RenderGraphPassKind_Copy,
  RN_RenderGraphPassKind_Count,
}RN_RenderGraphPassKind;

typedef enum RN_RenderGraphUseKind
{
  RN_RenderGraphUseKind_Read,
  RN_RenderGraphUseKind_Write,
  RN_RenderGraphUseKind_WriteConcurrent, // writers that may overlap (atomics, disjoint ranges) group like reads
  RN_RenderGraphUseKind_ColorTarget,
  RN_RenderGraphUseKind_DepthTarget,
  RN_RenderGraphUseKind_DepthTargetReadOnly,
  RN_RenderGraphUseKind_DrawInput,       // indirect arguments and index data
  RN_RenderGraphUseKind_Count,
}RN_RenderGraphUseKind;

typedef enum RN_RenderGraphResourceKind
{
  RN_RenderGraphResourceKind_Transient,
  RN_RenderGraphResourceKind_Imported,
}RN_RenderGraphResourceKind;

// Index + 1 into the graph's resources for the current build, zero is no resource. Not an RB handle:
// RB_HANDLE_VALID masks the low tag bits
typedef struct RN_RenderGraphResource
{
  u64 h;
}RN_RenderGraphResource;

typedef struct RN_RenderGraph            RN_RenderGraph;
typedef struct RN_RenderGraphBlackboard  RN_RenderGraphBlackboard;

typedef void RN_RenderGraphRecordFn(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module);

// How a use is ordered against other uses of the resource. Read is no bits; Concurrent only goes
// with Write, for writers that may overlap each other (atomics, disjoint ranges)
typedef u32 RN_RenderGraphOrderFlags;
enum
{
  RN_RenderGraphOrderBit_Read       = 0,
  RN_RenderGraphOrderBit_Write      = DOT_BIT(0),
  RN_RenderGraphOrderBit_Concurrent = DOT_BIT(1),
};

typedef u32 RN_RenderGraphOrderMask;
enum
{
  RN_RenderGraphOrderMask_Read        = RN_RenderGraphOrderBit_Read,
  RN_RenderGraphOrderMask_Write       = RN_RenderGraphOrderBit_Write,
  RN_RenderGraphOrderMask_Concurrent  = RN_RenderGraphOrderBit_Write | RN_RenderGraphOrderBit_Concurrent,
};

typedef u32 RN_RenderGraphShaderStageMask;
enum
{
  RN_RenderGraphShaderStageMask_Raster  = RB_StageBit_Vertex | RB_StageBit_Fragment,
  RN_RenderGraphShaderStageMask_Task    = RB_StageBit_Task | RB_StageBit_Mesh | RB_StageBit_Fragment,
  RN_RenderGraphShaderStageMask_Compute = RB_StageBit_Compute,
};

typedef u32 RN_RenderGraphAccessMask;
enum
{
  RN_RenderGraphAccessMask_ColorTarget      = RB_AccessBit_ColorRead | RB_AccessBit_ColorWrite,
  RN_RenderGraphAccessMask_DepthTarget      = RB_AccessBit_DepthStencilRead | RB_AccessBit_DepthStencilWrite,
  RN_RenderGraphAccessMask_DrawInputIndexed = RB_AccessBit_IndirectRead | RB_AccessBit_IndexRead,
  RN_RenderGraphAccessMask_Write            = RB_AccessBit_TransferWrite | RB_AccessBit_ShaderWrite | RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilWrite,
};

typedef struct RN_RenderGraphAccess
{
  RB_StageFlags  stage_flags;
  RB_AccessFlags access_flags;
}RN_RenderGraphAccess;

// What one use kind means for one pass kind
typedef struct RN_RenderGraphUseInfo
{
  RN_RenderGraphAccess    access;
  RN_RenderGraphOrderMask order;
  RB_TextureUsageFlags    texture_usage_flags;
}RN_RenderGraphUseInfo;

typedef struct RN_RenderGraphPassUseDesc
{
  RN_RenderGraphResource resource;
  RN_RenderGraphUseKind  use_kind;
}RN_RenderGraphPassUseDesc;

// What a pass is added with. Uses without a resource are skipped, so optional resources can be listed as is
typedef struct RN_RenderGraphPassDesc
{
  String8                   name;
  RN_RenderGraphPassKind    kind;
  RN_RenderGraphRecordFn   *record;
  void                     *module;
  RN_RenderGraphPassUseDesc uses[RN_RENDER_GRAPH_USES_PER_PASS_MAX];
}RN_RenderGraphPassDesc;

// Uses of one resource by one pass are merged into one
typedef struct RN_RenderGraphPassUse
{
  RN_RenderGraphResource  resource;
  RN_RenderGraphAccess    access;
  RN_RenderGraphOrderMask order;
  RB_TextureUsageFlags    texture_usage_flags;
}RN_RenderGraphPassUse;

typedef struct RN_RenderGraphPass
{
  String8                 name;
  RN_RenderGraphPassKind  kind;
  RN_RenderGraphRecordFn *record;
  void                   *module;

  Array(RN_RenderGraphPassUse) uses; // mounted on the pass's block of the graph's pass_uses

  i64 batch_index;
}RN_RenderGraphPass;

// A run of uses on one resource's timeline: one write, or consecutive reads, or consecutive concurrent writes
typedef struct RN_RenderGraphTimelineEntry
{
  i64                     previous_timeline_entry_index; // -1 when this is the resource's first entry in the build
  RN_RenderGraphAccess    access;
  RN_RenderGraphOrderMask order;

  i64 first_batch_index;
  i64 last_batch_index;
}RN_RenderGraphTimelineEntry;

typedef struct RN_RenderGraphTexture
{
  RB_Texture     texture;
  RB_RenderView  render_view;
  RN_TextureSlot sampled_slot;
}RN_RenderGraphTexture;

// What a resource is added with. For transients compile fills texture_desc.texture_usage_flags from
// the uses and realize sets texture
typedef struct RN_RenderGraphResourceDesc
{
  String8                    name;
  RN_RenderGraphResourceKind kind;
  RB_TextureDesc             texture_desc; // transients only
  RN_RenderGraphTexture      texture;      // given by import, set by realize for transients
}RN_RenderGraphResourceDesc;

typedef struct RN_RenderGraphResourceData
{
  RN_RenderGraphResourceDesc desc;

  i64 first_timeline_entry_index; // -1 until a pass uses it
  i64 last_timeline_entry_index;  // -1 until a pass uses it

  // Lifetime, set by compile: the first batch of the first entry to the last batch of the last
  i64 first_batch_index;
  i64 last_batch_index;

  // Transient heap placement, set by realize
  SizeAlign heap_size_align;
  i64       heap_offset;
  b8        is_aliased;       // shares bytes with another used transient in this build
  b8        needs_initialize; // its bytes may hold another texture's data when its lifetime starts
}RN_RenderGraphResourceData;

// The global barrier recorded before a batch's passes
typedef struct RN_RenderGraphBarrier
{
  RN_RenderGraphAccess before;
  RN_RenderGraphAccess after;
}RN_RenderGraphBarrier;

// What a placed transient texture is: its layout at an offset of the transient heap. desc.debug_name is
// always empty and never hashed or compared
typedef struct RN_RenderGraphCachedTextureKey
{
  RB_TextureDesc desc; // reusing all fields except debug name
  i64            heap_offset;
}RN_RenderGraphCachedTextureKey;

// A transient's GPU objects, kept across builds. Resources with the same key in one build share them
typedef struct RN_RenderGraphCachedTexture
{
  RN_RenderGraphCachedTextureKey key;
  i64 heap_size;

  RN_Texture    texture;
  RB_RenderView render_view;

  u64 last_used_build;
  b8  was_aliased_in_last_used_build;
}RN_RenderGraphCachedTexture;

struct RN_RenderGraph
{
  Arena *arena;

  u64 build_count;

  Slice(RN_RenderGraphPassUse) pass_uses; // RN_RENDER_GRAPH_USES_PER_PASS_MAX per pass
  Array(RN_RenderGraphPass)           passes;
  Array(RN_RenderGraphResourceData)   resources;
  Array(RN_RenderGraphTimelineEntry)  timeline_entries;
  Array(RN_RenderGraphBarrier)        batch_barriers; // one per batch

  // Last access to every resource in the previous execution; the first barrier of the next one waits on it
  RN_RenderGraphAccess previous_execution_last_access;
  RN_RenderGraphAccess current_build_last_access;

  i64 executing_pass_index; // -1 outside execute

  HashMap(RN_RenderGraphCachedTextureKey, RN_RenderGraphCachedTexture) cached_textures;
  HashMapNode                                                         *cached_texture_free_nodes;

  // Every transient texture is placed here; transients whose lifetimes don't overlap share bytes
  RB_TextureHeap transient_heap;
  i64            transient_heap_size;
  i64            transient_heap_underused_build_count; // consecutive builds that needed under half of it
};

////////////////////////////////////////////////////////////////
/// RN_RENDER_GRAPH

internal b32  rn_render_graph_resource_valid(RN_RenderGraphResource resource);
internal void rn_render_graph_init(RN_RenderGraph *graph);
internal void rn_render_graph_shutdown(RN_RenderCtx *renderer, RN_RenderGraph *graph);

// Build: begin, then textures and passes from the module setups, then compile and realize
internal void                   rn_render_graph_begin(RN_RenderGraph *graph);
internal RN_RenderGraphResource rn_render_graph_texture_add(RN_RenderGraph *graph, RB_TextureDesc *desc);
internal RN_RenderGraphResource rn_render_graph_texture_import(RN_RenderGraph *graph, String8 name, RN_RenderGraphTexture texture);
internal RN_RenderGraphPass    *rn_render_graph_pass_add(RN_RenderGraph *graph, RN_RenderGraphPassDesc *desc);
internal void                   rn_render_graph_compile(RN_RenderGraph *graph);
internal i64                    rn_render_graph_place(RN_RenderGraph *graph);
internal void                   rn_render_graph_realize(RN_RenderCtx *renderer, RN_RenderGraph *graph);
internal void                   rn_render_graph_execute(RN_RenderGraph *graph, RN_FrameRecordCtx *record, RN_RenderGraphBlackboard *blackboard);

// Inside a pass, only for resources the pass declared a use of
internal RB_RenderView  rn_render_graph_render_view(RN_RenderGraph *graph, RN_RenderGraphResource resource);
internal RN_TextureSlot rn_render_graph_sampled_slot(RN_RenderGraph *graph, RN_RenderGraphResource resource);

#endif // !RENDERER_RENDER_GRAPH_H
