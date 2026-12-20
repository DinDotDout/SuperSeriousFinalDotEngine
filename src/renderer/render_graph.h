#ifndef RENDERER_RENDER_GRAPH_H
#define RENDERER_RENDER_GRAPH_H

enum
{
    RN_RENDER_GRAPH_USES_PER_PASS_MAX = 16,
    RN_RENDER_GRAPH_NAME_MAX          = 64,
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

enum
{
    RN_RenderGraph_WriteAccessMask = RB_AccessBit_TransferWrite | RB_AccessBit_ShaderWrite | RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilWrite,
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
};

typedef struct RN_RenderGraphAccess
{
    RB_StageFlags  stages;
    RB_AccessFlags access;
}RN_RenderGraphAccess;

// What one use kind means for one pass kind
typedef struct RN_RenderGraphUseInfo
{
    RN_RenderGraphAccess    access;
    RN_RenderGraphOrderMask order;
    RB_TextureUsageFlags    texture_usage;
}RN_RenderGraphUseInfo;

// Uses of one resource by one pass are merged into one
typedef struct RN_RenderGraphPassUse
{
    RN_RenderGraphResource  resource;
    RN_RenderGraphAccess    access;
    RN_RenderGraphOrderMask order;
    RB_TextureUsageFlags    texture_usage;
}RN_RenderGraphPassUse;

typedef struct RN_RenderGraphPass
{
    String8                 name;
    RN_RenderGraphPassKind  kind;
    RN_RenderGraphRecordFn *record;
    void                   *module;

    RN_RenderGraphPassUse uses[RN_RENDER_GRAPH_USES_PER_PASS_MAX];
    i64                   use_count;

    i64 batch_index;
}RN_RenderGraphPass;

// A run of uses on one resource's timeline: one write, or consecutive reads, or consecutive concurrent writes
typedef struct RN_RenderGraphTimelineEntry
{
    i64                     previous_entry_index; // -1 when this is the resource's first entry in the build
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

typedef struct RN_RenderGraphResourceData
{
    String8                    name;
    RN_RenderGraphResourceKind kind;
    RB_TextureDesc             desc;    // transients only
    RN_RenderGraphTexture      texture; // set by import, or by realize for transients

    i64 last_entry_index; // -1 until a pass uses it
}RN_RenderGraphResourceData;

// The global barrier recorded before a batch's passes
typedef struct RN_RenderGraphBarrier
{
    RN_RenderGraphAccess before;
    RN_RenderGraphAccess after;
}RN_RenderGraphBarrier;

// A transient's GPU objects, kept across builds and matched by name. The desc has no debug name,
// name_storage holds it so entries can move
typedef struct RN_RenderGraphCachedTexture
{
    u8             name_storage[RN_RENDER_GRAPH_NAME_MAX];
    i64            name_size;
    RB_TextureDesc desc;

    RN_Texture    texture;
    RB_RenderView view;

    u64 last_used_build;
}RN_RenderGraphCachedTexture;

struct RN_RenderGraph
{
    Arena *arena;

    u64 build_count;

    RN_RenderGraphPass *passes;
    i64                 pass_count;

    RN_RenderGraphResourceData *resources;
    i64                         resource_count;

    RN_RenderGraphTimelineEntry *entries;
    i64                          entry_count;

    RN_RenderGraphBarrier *batch_barriers;
    i64                    batch_count;

    // Last access to every resource in the previous execution; the first barrier of the next one waits on it
    RN_RenderGraphAccess previous_execution_last_access;
    RN_RenderGraphAccess build_last_access;

    i64 executing_pass_index; // -1 outside execute

    RN_RenderGraphCachedTexture *cached_textures;
    i64                          cached_texture_count;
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
internal RN_RenderGraphPass    *rn_render_graph_pass_add(RN_RenderGraph *graph, String8 name, RN_RenderGraphPassKind kind, RN_RenderGraphRecordFn *record, void *module);
internal void                   rn_render_graph_pass_use(RN_RenderGraphPass *pass, RN_RenderGraphResource resource, RN_RenderGraphUseKind use_kind);
internal void                   rn_render_graph_compile(RN_RenderGraph *graph);
internal void                   rn_render_graph_realize(RN_RenderCtx *renderer, RN_RenderGraph *graph);
internal void                   rn_render_graph_execute(RN_RenderGraph *graph, RN_FrameRecordCtx *record, RN_RenderGraphBlackboard *blackboard);

// Inside a pass, only for resources the pass declared a use of
internal RB_RenderView  rn_render_graph_render_view(RN_RenderGraph *graph, RN_RenderGraphResource resource);
internal RN_TextureSlot rn_render_graph_texture_slot(RN_RenderGraph *graph, RN_RenderGraphResource resource);

#endif // !RENDERER_RENDER_GRAPH_H
