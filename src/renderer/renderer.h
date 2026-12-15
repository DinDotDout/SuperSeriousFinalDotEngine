#ifndef RENDERER_H
#define RENDERER_H

#define RN_SHADER_PATH        "src/renderer/shaders/"
#define RN_MODULE_SHADER_PATH "src/renderer/modules/shaders/"

#ifndef RN_SHADER_RELOAD
#   define RN_SHADER_RELOAD DOT_DEBUG
#endif

////////////////////////////////////////////////////////////////
/// RN_TEXTURE_TYPES

typedef struct RN_Texture
{
    RB_Texture        handle;
    RN_TextureSlot    slot;
    RB_TlsfAllocation heap_allocation;
}RN_Texture;

typedef struct RN_RetiredTextureSlot
{
    u64            reusable_on_frame_completion;
    RN_TextureSlot slot;
}RN_RetiredTextureSlot;

typedef struct RN_TextureDescriptorSlots
{
    RB_GpuHeap texture_heap;

    u32             first_unused_slot;
    RN_TextureSlot *free_slots;
    i64             free_slot_count;

    // Ring of freed slots waiting for the GPU to finish their last frame before going back to free_slots
    RN_RetiredTextureSlot *retired_slots;
    i64                    oldest_retired_slot_index;
    i64                    retired_slot_count;
}RN_TextureDescriptorSlots;

typedef struct RN_SamplerDescriptorSlots
{
    RB_GpuHeap sampler_heap;

    u32             used_slot_count;
    RB_SamplerDesc *slot_descs;
}RN_SamplerDescriptorSlots;

typedef struct RN_FrameRenderTargets
{
    i32x2 extent;

    RB_RenderView swapchain_view;

    RB_TextureHeap texture_heap;

    RB_Texture     depth_texture;
    RB_RenderView  depth_view;
    RN_TextureSlot depth_slot;

    RB_Texture     output_color_texture;
    RB_RenderView  output_color_view;
    RN_TextureSlot output_color_slot;
}RN_FrameRenderTargets;

////////////////////////////////////////////////////////////////
/// RN_UPLOAD_TYPES

typedef struct RN_UploadTextureCopy
{
    RB_GpuRange        src;
    RB_Texture         dst;
    RB_TextureCopyDesc desc;
}RN_UploadTextureCopy;

// One mip or slice of a texture upload, staging is filled by rn_upload_texture_reserve
typedef struct RN_UploadTextureRegion
{
    RB_TextureCopyDesc copy;
    i64                size;
    void              *staging;
}RN_UploadTextureRegion;

typedef struct RN_UploadMemoryCopy
{
    RB_GpuRange src;
    RB_GpuRange dst;
}RN_UploadMemoryCopy;

// Everything one upload submit records from, reset once that submit completes
typedef struct RN_UploadBatch
{
    RB_CommandAllocator   pool;
    RB_GpuArena      staging;
    RB_TimelinePoint pending_completion;
}RN_UploadBatch;

typedef struct RN_Uploads
{
    Mutex pending_upload_mutex;

    i64              uncommitted_staging_write_count; // atomic, flush waits for it to reach 0
    RB_TimelinePoint last_submit_completion;

    RN_UploadBatch *batches;
    i64             batch_count;
    i64             current_batch;

    // Pending work recorded into the current batch on the next flush
    RB_Texture *uninitialized_textures;
    i64         uninitialized_texture_count;

    RN_UploadTextureCopy *texture_copies;
    i64                   texture_copy_count;

    RN_UploadMemoryCopy *memory_copies;
    i64                  memory_copy_count;
}RN_Uploads;

////////////////////////////////////////////////////////////////
/// RN_PSO_TYPES

// An RB_FormatKind, or a preset that rn_format_resolve looks up in renderer->format_presets.
// Presets start one past RB_FormatKind_Count
typedef u32 RN_FormatKind;
enum
{
    RN_FormatKind_FirstPreset = RB_FormatKind_Count + 1,

    RN_FormatKind_OutputColor = RN_FormatKind_FirstPreset,
    RN_FormatKind_SwapchainColor,
    RN_FormatKind_DepthStencil,
    RN_FormatKind_Count,

    RN_FormatKind_PresetCount = RN_FormatKind_Count - RN_FormatKind_FirstPreset,
};

typedef struct RN_ColorTargetDesc
{
    RN_FormatKind format;
    RB_BlendState blend;
}RN_ColorTargetDesc;

typedef struct RN_PSOGraphicsDesc
{
    String8 vs_path;
    String8 fs_path;

    RB_PrimitiveTopologyKind topology;
    RB_RasterState           raster_state;

    RN_ColorTargetDesc color_targets[RB_IMAGE_OUTPUTS_MAX];
    RN_FormatKind      depth_format;
    RN_FormatKind      stencil_format;

    RN_ShaderOptimizationLevel optimization;
}RN_PSOGraphicsDesc;

typedef struct RN_PSOComputeDesc
{
    String8 cs_path;
    String8 entry;
    u32x3   threadgroup_size; // A zero component is 1

    RN_ShaderOptimizationLevel optimization;
}RN_PSOComputeDesc;

// Points at the pso field of its RN_PSOSlot, stays valid when the pso is rebuilt
typedef struct RN_PSO
{
    u64 h;
}RN_PSO;

typedef enum RN_PSOKind
{
    RN_PSOKind_None,
    RN_PSOKind_Graphics,
    RN_PSOKind_Compute,
    RN_PSOKind_Count,
}RN_PSOKind;

// How a pso was made, so it can be rebuilt when a shader changes
typedef struct RN_PSOSlot RN_PSOSlot;
struct RN_PSOSlot
{
    RB_PSO     pso;
    RN_PSOKind kind;
    i64        sources_modified_ns[2]; // newest write to each stage's source and includes at the last build
    union{
        RN_PSOGraphicsDesc graphics;
        RN_PSOComputeDesc  compute;
    };

    // In live_psos_head while live, in free_pso_slots (next only) once destroyed
    RN_PSOSlot *next;
    RN_PSOSlot *prev;
};

////////////////////////////////////////////////////////////////
/// RN_RESOURCE_TYPES

// The u64 values of one kind of RB_ handle
typedef struct RN_LiveHandles
{
    u64 *handles;
    i64  count;
    i64  capacity;
}RN_LiveHandles;

// Creating, destroying and retiring GPU resources, all behind one mutex
typedef struct RN_Resources
{
    Mutex mutex;

    RB_DeleteQueue delete_queue;

    // Created through rn_ and not destroyed yet, rn_destroy destroys what is left
    RN_LiveHandles live_textures;
    RN_LiveHandles live_render_views;

    RB_TextureHeapArena texture_heap;
    RB_GpuTlsfHeap      data_heap; // geometry and material data

    RN_TextureDescriptorSlots texture_descriptor_slots;
}RN_Resources;

////////////////////////////////////////////////////////////////
/// RN_FRAME_TYPES

// One Tracy GPU context per queue that can write timestamps; the context id is the queue index
typedef struct RN_Profile
{
    u64 last_calibration_cpu_ns;
    b8  has_queue_context[RB_QueueKind_Max];
    b8  supports_calibration;
}RN_Profile;

// Reset by rn_frame_begin once this slot comes back around and its pending_completion is reached
typedef struct RN_FrameSlot
{
    u32 slot_index;

    Arena       *temp_arena;
    RB_GpuArena  frame_heap; // per-frame data (draw roots etc.); rn_frame_push from any thread

    RB_CommandAllocator frame_command_allocator;
    RB_TimelinePoint pending_completion;

    u64 *timestamp_values; // rn_g_timestamp_query_max, filled by rb_cmd_allocator_read_timestamps
    u32  timestamp_count;
}RN_FrameSlot;

// Recording into the frame's command buffer, made by rn_frame_begin and handed to the passes
typedef struct RN_FrameRecordCtx
{
    RB_CommandList cmd;
    RN_FrameSlot    *frame_slot;
    u32              queue; // RB_QueueKind + local index the cmd is submitted to, picks the Tracy GPU context

    b8 gpu_profile_enabled;

    // TODO: per-resource access state, so barriers can be derived instead of written by hand (frame graph)
}RN_FrameRecordCtx;

////////////////////////////////////////////////////////////////
/// RN_RENDER_CTX

// (jd) NOTE:Use permanent arena for all init stuff
// use transient arena as a series of pop markers based on context?
typedef struct RN_RenderCtx
{
    Arena *permanent_arena;
    Arena *transient_arena;

    RB_Device device;

    b8            has_descriptor_heap; // otherwise shaders use the mutable descriptor set path
    RB_FormatKind format_presets[RN_FormatKind_PresetCount];

    // Shaders and pipelines
    HashMap(String8, RN_ShaderCachedData) shader_cache; // This should be a general cache, and check there before loading assets
    RN_Slang *slang;
    u64       shader_reload_next_ns;

    RN_PSOSlot *live_psos_head;
    RN_PSOSlot *free_pso_slots;

    // GPU memory and descriptors
    RN_Resources              resources;
    RN_SamplerDescriptorSlots sampler_descriptor_slots;
    RN_Texture                null_texture;

    RN_Uploads uploads;

    // Submission outside the frame loop (uploads, one-off commands)
    Mutex                queue_submit_mutex;
    RB_TimelineSemaphore standalone_submit_timeline;
    u64                  standalone_submit_count;

    RN_FrameSlot        *frame_slots;
    u32                  frame_slot_count;
    RB_TimelineSemaphore frame_timeline;
    u64                  submitted_frame_count;

    // Set by rn_frame_begin
    RN_FrameRecordCtx     current_record;
    RN_FrameRenderTargets frame_render_targets;

    RN_Profile profile;
}RN_RenderCtx;

////////////////////////////////////////////////////////////////
/// RN_RENDERER

internal b32  rn_renderdoc_attached(void);
// The renderer lives at the start of its own permanent arena, rn_destroy frees all of it
internal RN_RenderCtx *rn_create(OS_NativeWindow native_window);
internal void          rn_destroy(RN_RenderCtx *renderer);
internal void rn_frame_begin(RN_RenderCtx *renderer, i32x2 swapchain_extent);
internal void rn_frame_end(RN_RenderCtx *renderer);

internal RB_TimelinePoint rn_standalone_submit(RN_RenderCtx *renderer, RB_CommandList cmd);

DOT_ENGINE_API RB_GpuTlsfAllocation rn_data_heap_alloc(RN_RenderCtx *renderer, i64 size);
DOT_ENGINE_API void                 rn_data_heap_free(RN_RenderCtx *renderer, RB_GpuTlsfAllocation allocation);
DOT_ENGINE_API RB_FormatKind        rn_format_resolve(RN_RenderCtx *renderer, RN_FormatKind format);

////////////////////////////////////////////////////////////////
/// RN_UPLOAD

DOT_ENGINE_API void             *rn_upload_memory_reserve(RN_RenderCtx *renderer, RB_GpuAddress dst, i64 size);
DOT_ENGINE_API void              rn_upload_texture_reserve(RN_RenderCtx *renderer, RB_Texture texture, RN_UploadTextureRegion *regions, i64 region_count);
DOT_ENGINE_API void              rn_upload_commit(RN_RenderCtx *renderer);
DOT_ENGINE_API void              rn_upload_memory(RN_RenderCtx *renderer, RB_GpuAddress dst, void *src, i64 size);
DOT_ENGINE_API RB_TimelinePoint  rn_upload_flush(RN_RenderCtx *renderer);
DOT_ENGINE_API void              rn_upload_flush_wait(RN_RenderCtx *renderer);

internal RB_TimelinePoint rn_upload_submit(RN_RenderCtx *renderer);
internal RB_CpuGpuRange   rn_upload_reserve(RN_RenderCtx *renderer, i64 size);

////////////////////////////////////////////////////////////////
/// RN_TEXTURE

DOT_ENGINE_API RN_Texture     rn_texture_create(RN_RenderCtx *renderer, RB_TextureDesc *desc, void *data);
DOT_ENGINE_API void           rn_texture_destroy(RN_RenderCtx *renderer, RN_Texture texture);
DOT_ENGINE_API RN_TextureSlot rn_texture_slot_alloc(RN_RenderCtx *renderer, RB_Texture texture, RB_TextureDescriptorKind kind);
DOT_ENGINE_API void           rn_texture_slot_free(RN_RenderCtx *renderer, RN_TextureSlot slot);
DOT_ENGINE_API RN_SamplerSlot rn_sampler_slot_get_or_create(RN_RenderCtx *renderer, RB_SamplerDesc *desc);
DOT_ENGINE_API RB_RenderView  rn_render_view_create(RN_RenderCtx *renderer, RB_Texture texture, RB_RenderViewDesc desc);
DOT_ENGINE_API void           rn_render_view_destroy(RN_RenderCtx *renderer, RB_RenderView handle);

internal void       rn_texture_upload(RN_RenderCtx *renderer, RB_Texture texture, RB_TextureDesc *desc, void *data);
internal RB_Texture rn_texture_handle_create(RN_RenderCtx *renderer, RB_TextureDesc *desc, void *data, RB_TlsfAllocation *heap_allocation);
internal void       rn_texture_slots_reclaim(RN_RenderCtx *renderer, u64 last_completed_frame);

////////////////////////////////////////////////////////////////
/// RN_PSO

DOT_ENGINE_API RN_PSO rn_pso_graphics_create(RN_RenderCtx *renderer, RN_PSOGraphicsDesc *pso);
DOT_ENGINE_API RN_PSO rn_pso_compute_create(RN_RenderCtx *renderer, RN_PSOComputeDesc *pso);
DOT_ENGINE_API void   rn_pso_destroy(RN_RenderCtx *renderer, RN_PSO handle);

internal void   rn_shader_reload_poll(RN_RenderCtx *renderer);

////////////////////////////////////////////////////////////////
/// RN_RECORDING

// Only calls that take an RN type or need the frame are rn_; anything that only takes a command buffer is called as rb_
DOT_ENGINE_API RB_GpuRange rn_frame_push_data(RN_FrameRecordCtx *record, void *data, i64 size);
DOT_ENGINE_API void        rn_bind_pso(RB_CommandList cmd, RN_PSO pso);
DOT_ENGINE_API void        rn_gpu_profile_begin(RN_FrameRecordCtx *record, String8 name, SourceLocation location, String8 func);
DOT_ENGINE_API void        rn_gpu_profile_end(RN_FrameRecordCtx *record);

#define rn_frame_push(record, value) rn_frame_push_data((record), &(value), sizeof(value))

// Debug label around the commands recorded inside, plus a Tracy GPU zone when TRACY_ENABLE is on
#define RN_GPU_PROFILE_BLOCK(record, name) \
    DEFER_LOOP(rn_gpu_profile_begin((record), str8(name), SourceLocation(), DOT_FUNC), rn_gpu_profile_end(record))

#endif // !RENDERER_H
