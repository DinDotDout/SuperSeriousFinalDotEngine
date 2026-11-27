#ifndef RENDERER_H
#define RENDERER_H

#define RN_SHADER_PATH "src/renderer/shaders/"

#ifndef RN_SHADER_RELOAD
#   define RN_SHADER_RELOAD DOT_DEBUG
#endif

enum
{
    RN_LIVE_TEXTURES_MAX      = 4096,
    RN_PIPELINE_SLOTS_MAX     = 256,
    RN_LIVE_RENDER_VIEWS_MAX  = 64,
    RN_SHADER_RELOAD_POLL_MS  = 250,
    RN_GPU_PROFILE_CONTEXT    = 0,

    RN_TRACY_GPU_CONTEXT_TYPE_VULKAN = 2, // tracy::GpuContextType::Vulkan, the enum is C++ only
};

typedef struct RN_BindlessTexture
{
    RB_Texture handle;
    u32        bindless_slot;
}RN_BindlessTexture;

typedef struct RN_PSOGraphics{
    String8         fs_path;
    String8         vs_path;
    RB_PSOGraphicsDesc pso_desc;
    DOT_DebugName16(debug_name)
}RN_PSOGraphics;

typedef struct RN_PSOCompute{
    String8 cs_path;
    String8 entry;
}RN_PSOCompute;

// Render targets whose format is only known at runtime
typedef enum RN_TargetKind
{
    RN_TargetKind_None,
    RN_TargetKind_Hdr,
    RN_TargetKind_Depth,
    RN_TargetKind_Count,
}RN_TargetKind;

// The pso_desc formats are left empty and filled from the target kinds on create
typedef struct RN_PipelineDesc
{
    String8            vs_path;
    String8            fs_path;
    RB_PSOGraphicsDesc pso_desc;
    RN_TargetKind   color_targets[RB_IMAGE_OUTPUTS_MAX];
    RN_TargetKind   depth_target;
}RN_PipelineDesc;

// The u64 values of one kind of RB_ handle
typedef struct RN_LiveHandles
{
    u64 *handles;
    i64  count;
    i64  capacity;
}RN_LiveHandles;

// Index + 1 into the renderer's pipeline slots, stays valid when the pipeline is rebuilt
typedef struct RN_Pipeline
{
    u64 h;
}RN_Pipeline;

typedef enum RN_PipelineKind
{
    RN_PipelineKind_None,
    RN_PipelineKind_Graphics,
    RN_PipelineKind_Compute,
    RN_PipelineKind_Count,
}RN_PipelineKind;

// How a pipeline was made, so it can be rebuilt when a shader changes
typedef struct RN_PipelineSlot
{
    RN_PipelineKind kind;
    RB_Pipeline     pipeline;
    u64             sources_modified_ns[2]; // newest write to each stage's source and includes at the last build
    union{
        RN_PSOGraphics graphics;
        RN_PSOCompute  compute;
    };
}RN_PipelineSlot;

// Reset by rn_frame_begin once this slot comes back around, after its last_submit completes.
typedef struct RN_FrameCtx
{
    Arena           *temp_arena;
    RB_GpuArena      frame_heap;  // per-frame data (draw roots etc.); rn_frame_push from any thread
    RB_GpuArena      upload_heap; // staging for rn_upload_*
    RB_CommandPool   frame_pool;
    RB_CommandPool   upload_pool;
    RB_TimelinePoint last_submit;
    RB_GpuArena      timestamp_heap;  // readback, one u64 per GPU profile timestamp written this frame
    u32              timestamp_count;
}RN_FrameCtx;

// (jd) NOTE:Use permanent arena for all init stuff
// use transient arena as a series of pop markers based on context?
typedef struct RN_RenderCtx
{
    Arena *permanent_arena;
    Arena *transient_arena;

    HashMap(String8, RN_ShaderCachedData) shader_cache; // This should be a general cache, and check there before loading assets
    RN_Slang *slang;
    RB_DeleteQueue delete_queue;

    // Created through rn_ and not destroyed yet, rn_shutdown destroys what is left
    Mutex          live_mutex;
    RN_LiveHandles live_textures;
    RN_LiveHandles live_render_views;

    RN_PipelineSlot *pipeline_slots;
    i64              pipeline_slot_count;
    u64              shader_reload_next_ns;

    RB_TextureHeapArena texture_heap;
    RB_Texture          null_texture; // failed texture creates fall back to it

    // Persistent geometry/material data, filled through rn_upload_memory.
    RB_GpuArena data_heap;

    RB_GpuHeap      texture_descriptor_heap;
    u32             next_texture_slot;

    RB_GpuHeap      sampler_descriptor_heap;
    u32             next_sampler_slot;
    RB_SamplerDesc *sampler_slot_descs;
    b8              descriptor_heap;

    // One upload batch open at a time, guarded by upload_mutex (rn_upload_begin/rn_upload_end).
    Mutex                upload_mutex;
    RB_CommandBuffer     upload_cmd;
    RB_TimelineSemaphore upload_timeline;
    u64                  upload_value;

    u32          frame_ctx_count;
    RN_FrameCtx *frame_ctxs;

    RB_TimelineSemaphore frame_timeline;
    u64                  frame_value;
    b32                  current_frame_valid;
    RB_RenderView        current_view;
    i32x2                current_extent;
    RB_CommandBuffer     current_cmd;

    RB_FormatKind swapchain_format;

    // Depth and HDR color targets matching the swapchain, recreated in rn_frame_begin when the extent changes.
    i32x2         targets_extent;
    RB_FormatKind depth_format;
    RB_Texture    depth_texture;
    RB_RenderView depth_view;
    u32           depth_bindless_slot;
    RB_FormatKind hdr_format;
    RB_Texture    hdr_texture;
    RB_RenderView hdr_view;
    u32           hdr_bindless_slot;

    RN_Pipeline tonemap_pipeline;
    f32         exposure;
    b32         tonemap_bypass;

    b32         gpu_profile_enabled; // Tracy is on and the device has timestamps
}RN_RenderCtx;

DOT_ENGINE_API RB_GpuRange        rn_frame_push_(RN_RenderCtx *renderer, void *data, i64 size);
DOT_ENGINE_API RB_GpuAddress      rn_data_alloc(RN_RenderCtx *renderer, i64 size);
DOT_ENGINE_API void               rn_upload_begin(RN_RenderCtx *renderer);
DOT_ENGINE_API void               rn_upload_memory(RN_RenderCtx *renderer, RB_GpuAddress dst, void *src, i64 size);
DOT_ENGINE_API RB_TimelinePoint   rn_upload_end(RN_RenderCtx *renderer);
DOT_ENGINE_API RN_BindlessTexture rn_texture_create_bindless(RN_RenderCtx *renderer, RB_TextureDesc *desc, void *data);
DOT_ENGINE_API void               rn_texture_destroy(RN_RenderCtx *renderer, RB_Texture handle);
DOT_ENGINE_API u32                rn_sampler_bindless_slot_create(RN_RenderCtx *renderer, RB_SamplerDesc *desc);
// Shader paths are relative to shader_root
DOT_ENGINE_API RN_Pipeline        rn_graphics_pipeline_create(RN_RenderCtx *renderer, String8 shader_root, RN_PSOGraphics *graphics_pso);
DOT_ENGINE_API RN_Pipeline        rn_compute_pipeline_create(RN_RenderCtx *renderer, String8 shader_root, String8 cs_path, String8 entry);
DOT_ENGINE_API RN_Pipeline        rn_pipeline_create_from_desc(RN_RenderCtx *renderer, String8 shader_root, RN_PipelineDesc *desc);
DOT_ENGINE_API void               rn_pipeline_destroy(RN_RenderCtx *renderer, RN_Pipeline handle);
DOT_ENGINE_API RB_RenderView      rn_render_view_create(RN_RenderCtx *renderer, RB_Texture texture, RB_RenderViewDesc desc);
DOT_ENGINE_API void               rn_render_view_destroy(RN_RenderCtx *renderer, RB_RenderView handle);

internal b32                rn_renderdoc_attached(void);
internal void               rn_init(Arena *arena, RN_RenderCtx *renderer, OS_NativeWindow native_window);
internal void               rn_shutdown(RN_RenderCtx *renderer);
internal void               rn_frame_begin(RN_RenderCtx *renderer, i32x2 framebuffer_size);
internal void               rn_frame_end(RN_RenderCtx *renderer);
internal void               rn_clear_background(RN_RenderCtx *renderer, f32x3 color);
internal void               rn_tonemap(RN_RenderCtx *renderer);
internal RB_TimelinePoint   rn_upload_submit(RN_RenderCtx *renderer);
internal void               rn_upload_flush(RN_RenderCtx *renderer);
internal RB_CpuGpuSpan      rn_upload_reserve(RN_RenderCtx *renderer, i64 size);
internal void               rn_upload_copy_memory(RN_RenderCtx *renderer, RB_GpuRange staging, RB_GpuAddress dst);
internal void               rn_upload_copy_texture(RN_RenderCtx *renderer, RB_GpuRange staging, RB_Texture dst, RB_TextureCopyDesc copy);
internal RB_Texture         rn_texture_create(RN_RenderCtx *renderer, RB_TextureDesc *desc, void *data, RB_Texture *fallback);
internal RN_BindlessTexture rn_texture_create_bindless_in_upload(RN_RenderCtx *renderer, RB_TextureDesc *desc);
internal RB_Pipeline        rn_pipeline_resolve(RN_RenderCtx *renderer, RN_Pipeline handle);
internal RN_Pipeline        rn_engine_graphics_pipeline_create(RN_RenderCtx *renderer, RN_PSOGraphics *graphics_pso);
internal RN_Pipeline        rn_engine_compute_pipeline_create(RN_RenderCtx *renderer, String8 cs_path, String8 entry);
internal void               rn_shader_reload_poll(RN_RenderCtx *renderer);

////////////////////////////////////////////////////////////////
/// RN_RECORDING

// Record into the current frame's command buffer
DOT_ENGINE_API void rn_barrier(RN_RenderCtx *renderer, RB_StageFlags before_stage, RB_AccessFlags before_access, RB_StageFlags after_stage, RB_AccessFlags after_access);
DOT_ENGINE_API void rn_render_pass_begin(RN_RenderCtx *renderer, RB_RenderingDesc const *desc, RB_RenderingFlags flags);
DOT_ENGINE_API void rn_render_pass_end(RN_RenderCtx *renderer);
DOT_ENGINE_API void rn_set_viewport(RN_RenderCtx *renderer, RB_Viewport viewport);
DOT_ENGINE_API void rn_set_scissor(RN_RenderCtx *renderer, RB_Extent2D16 scissor);
DOT_ENGINE_API void rn_set_depth_stencil_state(RN_RenderCtx *renderer, RB_DepthStencilState const *state);
DOT_ENGINE_API void rn_bind_pso(RN_RenderCtx *renderer, RN_Pipeline pso);
DOT_ENGINE_API void rn_draw(RN_RenderCtx *renderer, RB_GpuAddress root, u32 vertex_count, u32 instance_count, u32 first_vertex, u32 first_instance);
DOT_ENGINE_API void rn_draw_indexed(RN_RenderCtx *renderer, RB_GpuAddress root, RB_GpuRange indices, RB_IndexKind index_kind, u32 index_count, u32 instance_count, u32 first_index, i32 vertex_offset, u32 first_instance);
DOT_ENGINE_API void rn_gpu_profile_begin(RN_RenderCtx *renderer, String8 name, SourceLocation location, String8 func);
DOT_ENGINE_API void rn_gpu_profile_end(RN_RenderCtx *renderer);

#define rn_frame_push(renderer, value) rn_frame_push_((renderer), &(value), sizeof(value))

// Debug label around the commands recorded inside, plus a Tracy GPU zone when TRACY_ENABLE is on
#define RN_GPU_PROFILE_BLOCK(renderer, name) \
    DEFER_LOOP(rn_gpu_profile_begin((renderer), str8(name), SourceLocation(), DOT_FUNC), rn_gpu_profile_end(renderer))

#endif // !RENDERER_H
