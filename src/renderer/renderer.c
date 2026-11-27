DOT_BOOT_SETTING(u32,"Render", rn_gtransient_memory_size_b, DOT_MB(80));
DOT_BOOT_SETTING(u32,"Render", rn_gpermanent_memory_size_b, DOT_MB(80));
DOT_BOOT_SETTING(u32,"Render", rn_g_frame_arena_size_b, DOT_KB(32));
DOT_BOOT_SETTING(u32,"Render", rn_g_texture_heap_size_b, DOT_MB(512));
DOT_BOOT_SETTING(u32,"Render", rn_g_data_heap_size_b, DOT_MB(64));
DOT_BOOT_SETTING(u32,"Render", rn_g_frame_heap_size_b, DOT_MB(4));   // per frame in flight
DOT_BOOT_SETTING(u32,"Render", rn_g_upload_heap_size_b, DOT_MB(128)); // per frame in flight
DOT_BOOT_SETTING(u32,"Render", rn_g_delete_queue_capacity, 256);
DOT_BOOT_SETTING(u32,"Render", rn_g_texture_descriptor_max, 16384);
DOT_BOOT_SETTING(u32,"Render", rn_g_sampler_descriptor_max, 32);
DOT_BOOT_SETTING(f32,"Render", rn_g_max_anisotropy, 16.0f);

DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_device_kind, RB_DeviceKind_Auto);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_device_permanent_memory_size_b, DOT_MB(4));
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_device_transient_memory_size_b, DOT_KB(512));
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_timestamp_query_max, 64); // Per command buffer; 0 disables rb_write_timestamp
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_frame_overlap, 3);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_swapchain_format, RB_FormatKind_Rgba8_Srgb);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_depth_stencil_format, RB_FormatKind_D32_Float);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_present_mode, RB_PresentModeKind_Mailbox);

DOT_BOOT_SETTING(u32,"ShaderCache", rn_g_shader_cache_bucket_count, 64);
DOT_SETTING(u32,"Shader", rn_g_shader_optimization_level, RN_ShaderOptimizationLevel_None);
DOT_SETTING(u32,"Shader", rn_g_shader_debug_info_level, RN_ShaderDebugInfoLevel_Standard);
DOT_SETTING(u32,"Shader", rn_g_shader_floating_point_mode, RN_ShaderFloatingPointModeKind_Default);
DOT_SETTING(b32,"Shader", rn_g_shader_warnings_as_errors, false);

internal u32            rn_frame_slot(RN_RenderCtx *renderer);
internal RN_FrameCtx   *rn_frame_ctx(RN_RenderCtx *renderer);
internal void           rn_gpu_profile_init(RN_RenderCtx *renderer, f32 timestamp_period_ns);
internal void           rn_upload_texture(RN_RenderCtx *renderer, RB_Texture dst, void *src, i64 size, RB_TextureCopyDesc copy);
internal RN_ShaderCompileResult rn_shader_spirv_get_or_compile(RN_RenderCtx *renderer, RB_ShaderStageKind stage_kind, String8 path, String8 entry_point);
internal u64            rn_shader_sources_modified_ns(RN_RenderCtx *renderer, RB_ShaderStageKind stage_kind, String8 path, String8 entry_point);
internal void           rn_frame_targets_resize(RN_RenderCtx *renderer);
internal void           rn_frame_targets_destroy(RN_RenderCtx *renderer);
internal RN_LiveHandles rn_live_handles_create(Arena *arena, i64 capacity);
internal void           rn_live_handles_add(RN_RenderCtx *renderer, RN_LiveHandles *list, u64 handle);
internal void           rn_live_handles_remove(RN_RenderCtx *renderer, RN_LiveHandles *list, u64 handle);
internal void           rn_live_resources_destroy(RN_RenderCtx *renderer);

internal b32
rn_renderdoc_attached(void)
{
#if DOT_OS_WINDOWS
    return os_library_is_loaded(str8("renderdoc.dll"));
#else
    return os_library_is_loaded(str8("librenderdoc.so"));
#endif
}

internal void
rn_init(Arena *arena, RN_RenderCtx *renderer, OS_NativeWindow native_window)
{
    renderer->permanent_arena = ARENA_CREATE(
        .parent       = arena,
        .reserve_size = rn_gpermanent_memory_size_b,
        .name         = str8("Application render permanent"));

    renderer->transient_arena = ARENA_CREATE(
        .parent       = arena,
        .reserve_size = rn_gtransient_memory_size_b,
        .name         = str8("Application renderer transient"));

    mutex_init(&renderer->live_mutex);
    renderer->live_textures     = rn_live_handles_create(renderer->permanent_arena, RN_LIVE_TEXTURES_MAX);
    renderer->live_render_views = rn_live_handles_create(renderer->permanent_arena, RN_LIVE_RENDER_VIEWS_MAX);
    renderer->pipeline_slots    = PUSH_ARRAY(renderer->permanent_arena, RN_PipelineSlot, RN_PIPELINE_SLOTS_MAX);
    hm_init(renderer->permanent_arena, &renderer->shader_cache, rn_g_shader_cache_bucket_count, hm_hasheq_string8);
    renderer->slang = PUSH_STRUCT(renderer->permanent_arena, RN_Slang);
    os_directory_create_if_not_exists(str8(DOT_COMPILED_SHADER_PATH));

    renderer->frame_ctx_count = rn_g_frame_overlap;
    renderer->frame_ctxs      = PUSH_ARRAY(renderer->permanent_arena, RN_FrameCtx, renderer->frame_ctx_count);
    for(u8 i = 0; i < renderer->frame_ctx_count; ++i){
        renderer->frame_ctxs[i].temp_arena = ARENA_CREATE(
            .parent       = renderer->permanent_arena,
            .reserve_size = rn_g_frame_arena_size_b);
    }

    RB_DeviceDesc device_desc = {
        .permanent_memory_size = rn_g_device_permanent_memory_size_b,
        .transient_memory_size = rn_g_device_transient_memory_size_b,
        .timestamp_query_max   = rn_g_timestamp_query_max,
        .frame_overlap         = rn_g_frame_overlap,
        .swapchain_format      = cast(RB_FormatKind) rn_g_swapchain_format,
        .depth_format          = cast(RB_FormatKind) rn_g_depth_stencil_format,
        .present_mode          = cast(RB_PresentModeKind) rn_g_present_mode,
        .bindless_layout       = {
            .texture_set     = RN_BINDLESS_TEXTURE_SET,
            .texture_binding = RN_SLANG_RESOURCE_HEAP_BINDING,
            .sampler_set     = RN_BINDLESS_SAMPLER_SET,
            .sampler_binding = RN_BINDLESS_SAMPLER_BINDING,
        },
    };
    rb_begin(cast(RB_DeviceKind) rn_g_device_kind, renderer->permanent_arena, native_window, &device_desc);

    RB_DeviceInfo device_info = rb_device_info();
    DOT_LOG("Render device: %S (%s)", device_info.name,device_info.has_integrated_gpu ? "integrated" : "discrete");
    renderer->swapchain_format = device_info.swapchain_format;
    renderer->depth_format     = device_info.depth_format;
    renderer->descriptor_heap  = device_info.descriptor_heap;

    renderer->texture_heap = rb_texture_heap_arena_create(rn_g_texture_heap_size_b);
    renderer->data_heap     = rb_gpu_arena_create(RB_MemoryKind_GpuOnly, rn_g_data_heap_size_b);
    for EACH_INDEX(i, renderer->frame_ctx_count){
        renderer->frame_ctxs[i].frame_heap  = rb_gpu_arena_create(RB_MemoryKind_CpuToGpu, rn_g_frame_heap_size_b);
        renderer->frame_ctxs[i].upload_heap = rb_gpu_arena_create(RB_MemoryKind_Staging, rn_g_upload_heap_size_b);
        renderer->frame_ctxs[i].frame_pool  = rb_command_pool_create();
        renderer->frame_ctxs[i].upload_pool = rb_command_pool_create();
        if(rn_g_timestamp_query_max){
            renderer->frame_ctxs[i].timestamp_heap = rb_gpu_arena_create(RB_MemoryKind_Readback, rn_g_timestamp_query_max * sizeof(u64));
        }
    }
    mutex_init(&renderer->upload_mutex);
    renderer->upload_timeline = rb_timeline_create(0);
    renderer->frame_timeline  = rb_timeline_create(0);
    renderer->delete_queue    = rb_delete_queue_create(renderer->permanent_arena, renderer->frame_timeline, rn_g_delete_queue_capacity);
    renderer->texture_descriptor_heap = rb_gpu_heap_create(RB_MemoryKind_TextureDescriptorHeap, cast(i64)(rn_g_texture_descriptor_max * device_info.texture_descriptor_size));
    renderer->sampler_descriptor_heap = rb_gpu_heap_create(RB_MemoryKind_SamplerDescriptorHeap, cast(i64)(rn_g_sampler_descriptor_max * device_info.sampler_descriptor_size));
    renderer->sampler_slot_descs      = PUSH_ARRAY(renderer->permanent_arena, RB_SamplerDesc, rn_g_sampler_descriptor_max);
    rn_gpu_profile_init(renderer, device_info.timestamp_period_ns);

    RB_TextureDesc null_texture_desc = {0};
    null_texture_desc.width = 1;
    null_texture_desc.height = 1;
    null_texture_desc.depth = 1;
    null_texture_desc.array_layers = 1;
    null_texture_desc.mip_levels = 1;
    null_texture_desc.format_kind = RB_FormatKind_Rgba8_Unorm;
    null_texture_desc.dimension_kind = RB_TextureDimensionKind_2D;
    renderer->null_texture = rn_texture_create(renderer, &null_texture_desc , (u8[]){0,0,0,0}, NULL);

    renderer->hdr_format = RB_FormatKind_Rg11b10_Float;
    renderer->exposure   = 0.2f;
    RN_PSOGraphics tonemap_pso = {
        .vs_path  = str8("fullscreen.vert"),
        .fs_path  = str8("tonemap.frag"),
        .pso_desc = {
            .topology               = RB_PrimitiveTopologyKind_TriangleList,
            .raster_state.cull_mode = RB_CullModeKind_None,
            .color_targets          = { {.format = renderer->swapchain_format} },
            .debug_name             = str8("Tonemap"),
        },
    };
    renderer->tonemap_pipeline = rn_engine_graphics_pipeline_create(renderer, &tonemap_pso);
}

internal void
rn_shutdown(RN_RenderCtx *renderer)
{
    rb_wait_idle();
    rn_frame_targets_destroy(renderer);
    rn_pipeline_destroy(renderer, renderer->tonemap_pipeline);
    rb_delete_queue_drain(&renderer->delete_queue);
    rn_live_resources_destroy(renderer);
    mutex_release(&renderer->live_mutex);

    for EACH_INDEX(i, renderer->frame_ctx_count){
        rb_gpu_arena_destroy(&renderer->frame_ctxs[i].frame_heap);
        rb_gpu_arena_destroy(&renderer->frame_ctxs[i].upload_heap);
        rb_command_pool_destroy(renderer->frame_ctxs[i].frame_pool);
        rb_command_pool_destroy(renderer->frame_ctxs[i].upload_pool);
        if(rn_g_timestamp_query_max){
            rb_gpu_arena_destroy(&renderer->frame_ctxs[i].timestamp_heap);
        }
    }
    rb_gpu_arena_destroy(&renderer->data_heap);
    rb_gpu_heap_destroy(renderer->texture_descriptor_heap);
    rb_gpu_heap_destroy(renderer->sampler_descriptor_heap);
    mutex_release(&renderer->upload_mutex);
    rb_texture_heap_arena_destroy(&renderer->texture_heap);
    rb_timeline_destroy(renderer->upload_timeline);
    rb_timeline_destroy(renderer->frame_timeline);
    rb_end();
}

// The next frame submit: the last one that can reference the resource.
internal u64
rn_retire_value(RN_RenderCtx *renderer)
{
    return(renderer->frame_value + 1);
}

void
rn_texture_destroy(RN_RenderCtx *renderer, RB_Texture handle)
{
    if(handle.h == renderer->null_texture.h){ return; } // failed loads fall back to it
    rn_live_handles_remove(renderer, &renderer->live_textures, handle.h);
    rb_delete_queue_defer_texture(&renderer->delete_queue, rn_retire_value(renderer), handle);
}

void
rn_pipeline_destroy(RN_RenderCtx *renderer, RN_Pipeline handle)
{
    if(!RB_HANDLE_VALID(handle)){
        return;
    }
    RN_PipelineSlot *slot = &renderer->pipeline_slots[handle.h - 1];
    if(RB_HANDLE_VALID(slot->pipeline)){
        u64 retire_value = rn_retire_value(renderer);
        rb_delete_queue_defer_pipeline(&renderer->delete_queue, retire_value, slot->pipeline);
    }
    MEMORY_ZERO_STRUCT(slot);
}

void
rn_render_view_destroy(RN_RenderCtx *renderer, RB_RenderView handle)
{
    rn_live_handles_remove(renderer, &renderer->live_render_views, handle.h);
    rb_delete_queue_defer_render_view(&renderer->delete_queue, rn_retire_value(renderer), handle);
}

RB_RenderView
rn_render_view_create(RN_RenderCtx *renderer, RB_Texture texture, RB_RenderViewDesc desc)
{
    RB_RenderView view = rb_render_view_create(texture, desc);
    if(RB_HANDLE_VALID(view)){
        rn_live_handles_add(renderer, &renderer->live_render_views, view.h);
    }
    return(view);
}

////////////////////////////////////////////////////////////////
/// RN_RECORDING

void
rn_barrier(RN_RenderCtx *renderer, RB_StageFlags before_stage, RB_AccessFlags before_access, RB_StageFlags after_stage, RB_AccessFlags after_access)
{
    rb_barrier(renderer->current_cmd, before_stage, before_access, after_stage, after_access);
}

void
rn_render_pass_begin(RN_RenderCtx *renderer, RB_RenderingDesc const *desc, RB_RenderingFlags flags)
{
    rb_render_pass_begin(renderer->current_cmd, desc, flags);
}

void
rn_render_pass_end(RN_RenderCtx *renderer)
{
    rb_render_pass_end(renderer->current_cmd);
}

void
rn_set_viewport(RN_RenderCtx *renderer, RB_Viewport viewport)
{
    rb_set_viewport(renderer->current_cmd, viewport);
}

void
rn_set_scissor(RN_RenderCtx *renderer, RB_Extent2D16 scissor)
{
    rb_set_scissor(renderer->current_cmd, scissor);
}

void
rn_set_depth_stencil_state(RN_RenderCtx *renderer, RB_DepthStencilState const *state)
{
    rb_set_depth_stencil_state(renderer->current_cmd, state);
}

void
rn_bind_pso(RN_RenderCtx *renderer, RN_Pipeline pso)
{
    RB_Pipeline pipeline = rn_pipeline_resolve(renderer, pso);
    rb_bind_pso(renderer->current_cmd, pipeline);
}

void
rn_draw(RN_RenderCtx *renderer, RB_GpuAddress root, u32 vertex_count, u32 instance_count, u32 first_vertex, u32 first_instance)
{
    rb_draw(renderer->current_cmd, root, vertex_count, instance_count, first_vertex, first_instance);
}

void
rn_draw_indexed(RN_RenderCtx *renderer, RB_GpuAddress root, RB_GpuRange indices, RB_IndexKind index_kind, u32 index_count, u32 instance_count, u32 first_index, i32 vertex_offset, u32 first_instance)
{
    rb_draw_indexed(renderer->current_cmd, root, indices, index_kind, index_count, instance_count, first_index, vertex_offset, first_instance);
}

////////////////////////////////////////////////////////////////
/// RN_GPU_PROFILE

internal u16
rn_gpu_timestamp_write(RN_RenderCtx *renderer)
{
    RN_FrameCtx *frame_ctx = rn_frame_ctx(renderer);
    DOT_ASSERT(frame_ctx->timestamp_count < rn_g_timestamp_query_max, "More than %u GPU profile timestamps in one frame, raise rn_g_timestamp_query_max", rn_g_timestamp_query_max);
    u32 index = frame_ctx->timestamp_count++;
    rb_write_timestamp(renderer->current_cmd, frame_ctx->timestamp_heap.gpu_base + index * sizeof(u64), RB_StageBit_AllCommands);
    return(cast(u16)(rn_frame_slot(renderer) * rn_g_timestamp_query_max + index));
}

void
rn_gpu_profile_begin(RN_RenderCtx *renderer, String8 name, SourceLocation location, String8 func)
{
    DOT_UNUSED(location, func);
    rb_debug_label_begin(renderer->current_cmd, name);
#if DOT_ENABLED(TRACY_ENABLE)
    if(renderer->gpu_profile_enabled && renderer->current_frame_valid){
        u64 srcloc = ___tracy_alloc_srcloc_name(location.line, location.file.cstr, cast(size_t)location.file.size, func.cstr, cast(size_t)func.size, cast(char const*)name.str, cast(size_t)name.size, 0);
        u16 query_id = rn_gpu_timestamp_write(renderer);
        ___tracy_emit_gpu_zone_begin_alloc_serial((struct ___tracy_gpu_zone_begin_data){ .srcloc = srcloc, .queryId = query_id, .context = RN_GPU_PROFILE_CONTEXT });
    }
#endif
}

void
rn_gpu_profile_end(RN_RenderCtx *renderer)
{
#if DOT_ENABLED(TRACY_ENABLE)
    if(renderer->gpu_profile_enabled && renderer->current_frame_valid){
        u16 query_id = rn_gpu_timestamp_write(renderer);
        ___tracy_emit_gpu_zone_end_serial((struct ___tracy_gpu_zone_end_data){ .queryId = query_id, .context = RN_GPU_PROFILE_CONTEXT });
    }
#endif
    rb_debug_label_end(renderer->current_cmd);
}

internal void
rn_gpu_profile_collect(RN_FrameCtx *frame_ctx, u32 slot)
{
#if DOT_ENABLED(TRACY_ENABLE)
    u64 *values = cast(u64*)frame_ctx->timestamp_heap.cpu_base;
    for(u32 i = 0; i < frame_ctx->timestamp_count; ++i){
        u16 query_id = cast(u16)(slot * rn_g_timestamp_query_max + i);
        ___tracy_emit_gpu_time_serial((struct ___tracy_gpu_time_data){ .gpuTime = cast(i64)values[i], .queryId = query_id, .context = RN_GPU_PROFILE_CONTEXT });
    }
#else
    DOT_UNUSED(slot);
#endif
    frame_ctx->timestamp_count = 0;
}

internal void
rn_gpu_profile_init(RN_RenderCtx *renderer, f32 timestamp_period_ns)
{
#if DOT_ENABLED(TRACY_ENABLE)
    if(timestamp_period_ns <= 0.0f){
        DOT_WARNING("Device has no timestamps, GPU profile blocks only record debug labels");
        return;
    }
    DOT_ASSERT(renderer->frame_ctx_count * rn_g_timestamp_query_max <= U16_MAX, "Tracy GPU query ids are 16 bit");

    RB_GpuArena *heap = &renderer->frame_ctxs[0].timestamp_heap;
    rn_upload_begin(renderer);
    rb_write_timestamp(renderer->upload_cmd, heap->gpu_base, RB_StageBit_AllCommands);
    rb_timeline_wait(rn_upload_end(renderer));
    i64 gpu_time = *cast(i64*)heap->cpu_base;

    ___tracy_emit_gpu_new_context_serial((struct ___tracy_gpu_new_context_data){
        .gpuTime = gpu_time,
        .period  = timestamp_period_ns,
        .context = RN_GPU_PROFILE_CONTEXT,
        .type    = RN_TRACY_GPU_CONTEXT_TYPE_VULKAN,
    });
    String8 context_name = str8("GPU");
    ___tracy_emit_gpu_context_name_serial((struct ___tracy_gpu_context_name_data){ .context = RN_GPU_PROFILE_CONTEXT, .name = cast(char const*)context_name.str, .len = cast(u16)context_name.size });
    renderer->gpu_profile_enabled = true;
#else
    DOT_UNUSED(renderer, timestamp_period_ns);
#endif
}

internal void
rn_frame_targets_destroy(RN_RenderCtx *renderer)
{
    if(!RB_HANDLE_VALID(renderer->depth_view)){ return; }
    rn_render_view_destroy(renderer, renderer->depth_view);
    rn_texture_destroy(renderer, renderer->depth_texture);
    rn_render_view_destroy(renderer, renderer->hdr_view);
    rn_texture_destroy(renderer, renderer->hdr_texture);
    renderer->depth_view     = (RB_RenderView){0};
    renderer->depth_texture  = (RB_Texture){0};
    renderer->hdr_view       = (RB_RenderView){0};
    renderer->hdr_texture    = (RB_Texture){0};
    renderer->targets_extent = (i32x2){0};
}

internal u32
rn_frame_target_bindless_slot_create(RN_RenderCtx *renderer, RB_Texture texture)
{
    DOT_ASSERT(renderer->next_texture_slot < rn_g_texture_descriptor_max, "Out of texture descriptor slots (%u)", rn_g_texture_descriptor_max);
    u32 slot = renderer->next_texture_slot++;
    rb_texture_descriptor_write(renderer->texture_descriptor_heap, slot, texture, RB_TextureDescriptorKind_Sampled);
    return(slot);
}

internal void
rn_frame_targets_resize(RN_RenderCtx *renderer)
{
    i32x2 extent = renderer->current_extent;
    if(RB_HANDLE_VALID(renderer->depth_view) && extent.x == renderer->targets_extent.x && extent.y == renderer->targets_extent.y){
        return;
    }
    rn_frame_targets_destroy(renderer);

    RB_TextureDesc desc = {0};
    desc.dimension_kind = RB_TextureDimensionKind_2D;
    desc.format_kind    = renderer->depth_format;
    desc.width          = cast(u16) extent.x;
    desc.height         = cast(u16) extent.y;
    desc.depth          = 1;
    desc.array_layers   = 1;
    desc.mip_levels     = 1;
    desc.debug_name     = str8("Depth");

    renderer->depth_texture       = rb_texture_create(renderer->current_cmd, &desc, (RB_TextureHeap){0}, 0);
    renderer->depth_view          = rb_render_view_create(renderer->depth_texture, (RB_RenderViewDesc){0});
    renderer->depth_bindless_slot = rn_frame_target_bindless_slot_create(renderer, renderer->depth_texture);

    desc.format_kind         = renderer->hdr_format;
    desc.texture_usage_flags = RB_TextureUsageBit_RenderTarget;
    desc.debug_name          = str8("HDR");

    renderer->hdr_texture       = rb_texture_create(renderer->current_cmd, &desc, (RB_TextureHeap){0}, 0);
    renderer->hdr_view          = rb_render_view_create(renderer->hdr_texture, (RB_RenderViewDesc){0});
    renderer->hdr_bindless_slot = rn_frame_target_bindless_slot_create(renderer, renderer->hdr_texture);

    renderer->targets_extent = extent;
}

internal u32
rn_frame_slot(RN_RenderCtx *renderer)
{
    return(cast(u32)(renderer->frame_value % renderer->frame_ctx_count));
}

internal RN_FrameCtx *
rn_frame_ctx(RN_RenderCtx *renderer)
{
    return(&renderer->frame_ctxs[rn_frame_slot(renderer)]);
}

RB_GpuRange
rn_frame_push_(RN_RenderCtx *renderer, void *data, i64 size)
{
    RB_GpuRange range = rb_gpu_arena_push_copy_atomic_(&rn_frame_ctx(renderer)->frame_heap, data, size);
    DOT_ASSERT(range.gpu, "Frame heap exhausted (%M bytes requested)", size);
    return(range);
}

RB_GpuAddress
rn_data_alloc(RN_RenderCtx *renderer, i64 size)
{
    RB_GpuRange range = rb_gpu_arena_reserve_atomic(&renderer->data_heap, size).gpu;
    DOT_ASSERT(range.gpu, "Data heap exhausted (%M bytes requested)", size);
    return(range.gpu);
}

void
rn_upload_begin(RN_RenderCtx *renderer)
{
    mutex_lock(&renderer->upload_mutex);
    renderer->upload_cmd = rb_commands_begin(rn_frame_ctx(renderer)->upload_pool);
}

internal RB_TimelinePoint
rn_upload_submit_(RN_RenderCtx *renderer)
{
    rb_barrier(renderer->upload_cmd,
        RB_StageBit_Transfer,    RB_AccessBit_TransferWrite,
        RB_StageBit_AllCommands, RB_AccessBit_ShaderRead | RB_AccessBit_IndexRead | RB_AccessBit_IndirectRead);
    renderer->upload_value += 1;
    RB_TimelinePoint completion = { renderer->upload_timeline, renderer->upload_value };
    rb_submit(&(RB_SubmitDesc){ .command_buffers = &renderer->upload_cmd, .command_buffer_count = 1, .completion = completion });
    rn_frame_ctx(renderer)->last_submit = completion;
    return(completion);
}

internal RB_TimelinePoint
rn_upload_submit(RN_RenderCtx *renderer)
{
    RB_TimelinePoint completion = rn_upload_submit_(renderer);
    renderer->upload_cmd = rb_commands_begin(rn_frame_ctx(renderer)->upload_pool);
    return(completion);
}

internal void
rn_upload_flush(RN_RenderCtx *renderer)
{
    RN_FrameCtx *frame_ctx = rn_frame_ctx(renderer);
    rb_timeline_wait(rn_upload_submit_(renderer));
    rb_gpu_arena_reset(&frame_ctx->upload_heap);
    renderer->upload_cmd = rb_commands_begin(frame_ctx->upload_pool);
}

// A full staging heap flushes the batch so far, waits for it, and continues in a new command buffer.
internal RB_CpuGpuSpan
rn_upload_reserve(RN_RenderCtx *renderer, i64 size)
{
    RB_GpuArena *heap = &rn_frame_ctx(renderer)->upload_heap;
    DOT_ASSERT(size <= heap->size, "Upload of %M bytes exceeds the upload heap, raise rn_g_upload_heap_size_b", size);
    if(!rb_gpu_arena_fits(heap, size)){
        DOT_PROFILE_BLOCK("Upload flush"){ rn_upload_flush(renderer); }
    }
    return(rb_gpu_arena_reserve_atomic(heap, size));
}

internal RB_GpuRange
rn_upload_stage_(RN_RenderCtx *renderer, void *src, i64 size)
{
    RB_CpuGpuSpan span = rn_upload_reserve(renderer, size);
    MEMORY_COPY(span.cpu, src, cast(u64)size);
    return(span.gpu);
}

internal void
rn_upload_copy_memory(RN_RenderCtx *renderer, RB_GpuRange staging, RB_GpuAddress dst)
{
    rb_copy_memory(renderer->upload_cmd, staging, (RB_GpuRange){ dst, staging.size });
}

internal void
rn_upload_copy_texture(RN_RenderCtx *renderer, RB_GpuRange staging, RB_Texture dst, RB_TextureCopyDesc copy)
{
    rb_copy_memory_to_texture(renderer->upload_cmd, staging, dst, copy);
}

void
rn_upload_memory(RN_RenderCtx *renderer, RB_GpuAddress dst, void *src, i64 size)
{
    rn_upload_copy_memory(renderer, rn_upload_stage_(renderer, src, size), dst);
}

internal void
rn_upload_texture(RN_RenderCtx *renderer, RB_Texture dst, void *src, i64 size, RB_TextureCopyDesc copy)
{
    rn_upload_copy_texture(renderer, rn_upload_stage_(renderer, src, size), dst, copy);
}

RB_TimelinePoint
rn_upload_end(RN_RenderCtx *renderer)
{
    RB_TimelinePoint completion = rn_upload_submit_(renderer);
    renderer->upload_cmd = (RB_CommandBuffer){0};
    mutex_unlock(&renderer->upload_mutex);
    return(completion);
}

internal RB_Texture
rn_texture_create(RN_RenderCtx *renderer, RB_TextureDesc *texture_desc, void *data, RB_Texture *fallback)
{
    SizeAlign size_align = rb_texture_size_align(texture_desc);
    i64 offset = rb_texture_heap_arena_place(&renderer->texture_heap, size_align);

    rn_upload_begin(renderer);
    RB_Texture h = rb_texture_create(renderer->upload_cmd, texture_desc, renderer->texture_heap.heap, offset);
    if(RB_HANDLE_VALID(h)){
        rn_live_handles_add(renderer, &renderer->live_textures, h.h);
        if(data){
            const RB_TextureFormatInfo format_info = rb_texture_format_info_from_format(texture_desc->format_kind);
            u8 *src = cast(u8*)data;
            u32 mip_count = DOT_MAX(texture_desc->mip_levels, 1);
            for(u32 slice = 0; slice < texture_desc->array_layers; ++slice){
                for(u32 mip = 0; mip < mip_count; ++mip){
                    i64 mip_w = DOT_MAX(texture_desc->width  >> mip, 1);
                    i64 mip_h = DOT_MAX(texture_desc->height >> mip, 1);
                    i64 mip_d = DOT_MAX(texture_desc->depth  >> mip, 1);
                    i64 mip_bytes = format_info.block_size * mip_w * mip_h * mip_d;
                    rn_upload_texture(renderer, h, src, mip_bytes, (RB_TextureCopyDesc){ .slice = slice, .mip_level = mip });
                    src += mip_bytes;
                }
            }
        }
    }
    rn_upload_end(renderer);

    if(!RB_HANDLE_VALID(h)){
        DOT_ASSERT(fallback, "couldn't allocate texture and no fallback given");
        return(*fallback);
    }
    return(h);
}

internal void *
rn_stbi_alloc(void *user, size_t size)
{
    Arena *arena = cast(Arena*)user;
    return(PUSH_SIZE(arena, size));
}

internal void *
rn_stbi_realloc(void *user, void *ptr, size_t old_size, size_t new_size)
{
    Arena *arena = cast(Arena*)user;
    return(arena_realloc(arena, ptr, old_size, new_size));
}

RN_BindlessTexture
rn_texture_create_bindless(RN_RenderCtx *renderer, RB_TextureDesc *desc, void *data)
{
    RN_BindlessTexture result = {0};
    result.handle = rn_texture_create(renderer, desc, data, &renderer->null_texture);

    DOT_ASSERT(renderer->next_texture_slot < rn_g_texture_descriptor_max, "Out of texture descriptor slots (%u)", rn_g_texture_descriptor_max);
    result.bindless_slot = renderer->next_texture_slot++;
    rb_texture_descriptor_write(renderer->texture_descriptor_heap, result.bindless_slot, result.handle, RB_TextureDescriptorKind_Sampled);
    return(result);
}

internal RN_BindlessTexture
rn_texture_create_bindless_in_upload(RN_RenderCtx *renderer, RB_TextureDesc *desc)
{
    DOT_ASSERT(RB_HANDLE_VALID(renderer->upload_cmd), "Needs an open upload batch (rn_upload_begin)");
    SizeAlign size_align = rb_texture_size_align(desc);
    i64 offset = rb_texture_heap_arena_place(&renderer->texture_heap, size_align);

    RN_BindlessTexture result = {0};
    result.handle = rb_texture_create(renderer->upload_cmd, desc, renderer->texture_heap.heap, offset);
    if(RB_HANDLE_VALID(result.handle)){
        rn_live_handles_add(renderer, &renderer->live_textures, result.handle.h);
    }else{
        result.handle = renderer->null_texture;
    }

    DOT_ASSERT(renderer->next_texture_slot < rn_g_texture_descriptor_max, "Out of texture descriptor slots (%u)", rn_g_texture_descriptor_max);
    result.bindless_slot = renderer->next_texture_slot++;
    rb_texture_descriptor_write(renderer->texture_descriptor_heap, result.bindless_slot, result.handle, RB_TextureDescriptorKind_Sampled);
    return(result);
}

u32
rn_sampler_bindless_slot_create(RN_RenderCtx *renderer, RB_SamplerDesc *desc)
{
    for(u32 slot = 0; slot < renderer->next_sampler_slot; ++slot){
        if(rb_sampler_desc_match(&renderer->sampler_slot_descs[slot], desc)){
            return(slot);
        }
    }
    DOT_ASSERT(renderer->next_sampler_slot < rn_g_sampler_descriptor_max, "Out of sampler descriptor slots (%u)", rn_g_sampler_descriptor_max);
    u32 slot = renderer->next_sampler_slot++;
    renderer->sampler_slot_descs[slot] = *desc;
    rb_sampler_descriptor_write(renderer->sampler_descriptor_heap, slot, desc);
    return(slot);
}

////////////////////////////////////////////////////////////////
/// RN_PIPELINES

// With only_if_compiled, a stage whose recompile failed leaves the result empty instead of
// building from the previous SPIR-V
internal RB_Pipeline
rn_pipeline_slot_build(RN_RenderCtx *renderer, RN_PipelineSlot *slot, b32 only_if_compiled)
{
    RB_Pipeline pipeline = {0};
    if(slot->kind == RN_PipelineKind_Graphics){
        RN_PSOGraphics *graphics = &slot->graphics;
        RN_ShaderCompileResult vs = rn_shader_spirv_get_or_compile(renderer, RB_ShaderStageKind_Vertex, graphics->vs_path, (String8){0});
        RN_ShaderCompileResult fs = { .ok = true };
        if(graphics->fs_path.size){
            fs = rn_shader_spirv_get_or_compile(renderer, RB_ShaderStageKind_Fragment, graphics->fs_path, (String8){0});
        }
        b32 ok = vs.ok && fs.ok;
        if(ok || !only_if_compiled){
            pipeline = rb_pipeline_graphics_create(vs.spirv, fs.spirv, &graphics->pso_desc);
        }
    }else if(slot->kind == RN_PipelineKind_Compute){
        RN_PSOCompute *compute = &slot->compute;
        RN_ShaderCompileResult cs = rn_shader_spirv_get_or_compile(renderer, RB_ShaderStageKind_Compute, compute->cs_path, compute->entry);
        if(cs.spirv.size && (cs.ok || !only_if_compiled)){
            pipeline = rb_pipeline_compute_create(cs.spirv);
        }
    }
    return(pipeline);
}

internal void
rn_pipeline_slot_sources_modified_ns(RN_RenderCtx *renderer, RN_PipelineSlot *slot, u64 modified_ns[2])
{
    modified_ns[0] = 0;
    modified_ns[1] = 0;
    if(slot->kind == RN_PipelineKind_Graphics){
        RN_PSOGraphics *graphics = &slot->graphics;
        modified_ns[0] = rn_shader_sources_modified_ns(renderer, RB_ShaderStageKind_Vertex, graphics->vs_path, (String8){0});
        if(graphics->fs_path.size){
            modified_ns[1] = rn_shader_sources_modified_ns(renderer, RB_ShaderStageKind_Fragment, graphics->fs_path, (String8){0});
        }
    }else if(slot->kind == RN_PipelineKind_Compute){
        RN_PSOCompute *compute = &slot->compute;
        modified_ns[0] = rn_shader_sources_modified_ns(renderer, RB_ShaderStageKind_Compute, compute->cs_path, compute->entry);
    }
}

internal String8
rn_pipeline_slot_name(RN_PipelineSlot *slot)
{
    String8 name = {0};
    if(slot->kind == RN_PipelineKind_Graphics){
        name = slot->graphics.pso_desc.debug_name;
    }else if(slot->kind == RN_PipelineKind_Compute){
        name = slot->compute.cs_path;
    }
    return(name);
}

internal RN_Pipeline
rn_pipeline_slot_add(RN_RenderCtx *renderer, RN_PipelineSlot const *source)
{
    i64 index = -1;
    for(i64 i = 0; i < renderer->pipeline_slot_count; ++i){
        if(renderer->pipeline_slots[i].kind == RN_PipelineKind_None){
            index = i;
            break;
        }
    }
    if(index < 0){
        DOT_ASSERT(renderer->pipeline_slot_count < RN_PIPELINE_SLOTS_MAX, "Out of pipeline slots (%d)", RN_PIPELINE_SLOTS_MAX);
        index = renderer->pipeline_slot_count;
        renderer->pipeline_slot_count += 1;
    }

    RN_PipelineSlot *slot = &renderer->pipeline_slots[index];
    *slot = *source;
    slot->pipeline = rn_pipeline_slot_build(renderer, slot, false);
    rn_pipeline_slot_sources_modified_ns(renderer, slot, slot->sources_modified_ns);
    RN_Pipeline handle = { .h = cast(u64)index + 1 };
    return(handle);
}

internal RB_Pipeline
rn_pipeline_resolve(RN_RenderCtx *renderer, RN_Pipeline handle)
{
    RB_Pipeline pipeline = {0};
    if(RB_HANDLE_VALID(handle)){
        pipeline = renderer->pipeline_slots[handle.h - 1].pipeline;
    }
    return(pipeline);
}

// Rebuilds every pipeline whose shader sources or includes changed since its last build. A
// failed compile keeps the old pipeline and waits for the next change
internal void
rn_shader_reload_poll(RN_RenderCtx *renderer)
{
#if RN_SHADER_RELOAD
    u64 now_ns = os_time_ns();
    if(now_ns < renderer->shader_reload_next_ns){
        return;
    }
    renderer->shader_reload_next_ns = now_ns + TO_MSEC(RN_SHADER_RELOAD_POLL_MS);

    for(i64 i = 0; i < renderer->pipeline_slot_count; ++i){
        RN_PipelineSlot *slot = &renderer->pipeline_slots[i];
        if(slot->kind == RN_PipelineKind_None){
            continue;
        }
        u64 modified_ns[2];
        rn_pipeline_slot_sources_modified_ns(renderer, slot, modified_ns);
        if(modified_ns[0] == slot->sources_modified_ns[0] && modified_ns[1] == slot->sources_modified_ns[1]){
            continue;
        }

        RB_Pipeline rebuilt = rn_pipeline_slot_build(renderer, slot, true);
        rn_pipeline_slot_sources_modified_ns(renderer, slot, slot->sources_modified_ns);
        String8 name = rn_pipeline_slot_name(slot);
        if(!RB_HANDLE_VALID(rebuilt)){
            DOT_WARNING("Keeping pipeline %S, its shaders failed to rebuild", name);
            continue;
        }
        if(RB_HANDLE_VALID(slot->pipeline)){
            u64 retire_value = rn_retire_value(renderer);
            rb_delete_queue_defer_pipeline(&renderer->delete_queue, retire_value, slot->pipeline);
        }
        slot->pipeline = rebuilt;
        DOT_LOG("Reloaded pipeline %S", name);
    }
#else
    DOT_UNUSED(renderer);
#endif
}

internal RB_FormatKind
rn_format_from_target_kind(RN_RenderCtx *renderer, RN_TargetKind target)
{
    RB_FormatKind format = RB_FormatKind_None;
    partial_switch_begin(target){
    case RN_TargetKind_Hdr:   format = renderer->hdr_format;   break;
    case RN_TargetKind_Depth: format = renderer->depth_format; break;
    }partial_switch_end;
    return(format);
}

RN_Pipeline
rn_pipeline_create_from_desc(RN_RenderCtx *renderer, String8 shader_root, RN_PipelineDesc *desc)
{
    RN_PSOGraphics graphics_pso = {
        .vs_path  = desc->vs_path,
        .fs_path  = desc->fs_path,
        .pso_desc = desc->pso_desc,
    };
    for EACH_INDEX(i, RB_IMAGE_OUTPUTS_MAX){
        graphics_pso.pso_desc.color_targets[i].format = rn_format_from_target_kind(renderer, desc->color_targets[i]);
    }
    graphics_pso.pso_desc.depth_format = rn_format_from_target_kind(renderer, desc->depth_target);
    return(rn_graphics_pipeline_create(renderer, shader_root, &graphics_pso));
}

RN_Pipeline
rn_graphics_pipeline_create(RN_RenderCtx *renderer, String8 shader_root, RN_PSOGraphics *graphics_pso)
{
    RN_PipelineSlot slot = {
        .kind     = RN_PipelineKind_Graphics,
        .graphics = *graphics_pso,
    };
    slot.graphics.vs_path = string8_format(renderer->permanent_arena, "%S%S", shader_root, graphics_pso->vs_path);
    if(graphics_pso->fs_path.size){
        slot.graphics.fs_path = string8_format(renderer->permanent_arena, "%S%S", shader_root, graphics_pso->fs_path);
    }
    return(rn_pipeline_slot_add(renderer, &slot));
}

RN_Pipeline
rn_compute_pipeline_create(RN_RenderCtx *renderer, String8 shader_root, String8 cs_path, String8 entry_point)
{
    RN_PipelineSlot slot = {
        .kind    = RN_PipelineKind_Compute,
        .compute = {
            .cs_path = string8_format(renderer->permanent_arena, "%S%S", shader_root, cs_path),
            .entry   = string8_copy(renderer->permanent_arena, entry_point),
        },
    };
    return(rn_pipeline_slot_add(renderer, &slot));
}

internal RN_Pipeline
rn_engine_graphics_pipeline_create(RN_RenderCtx *renderer, RN_PSOGraphics *graphics_pso)
{
    return(rn_graphics_pipeline_create(renderer, str8(RN_SHADER_PATH), graphics_pso));
}

internal RN_Pipeline
rn_engine_compute_pipeline_create(RN_RenderCtx *renderer, String8 cs_path, String8 entry)
{
    return(rn_compute_pipeline_create(renderer, str8(RN_SHADER_PATH), cs_path, entry));
}

void
rn_clear_background(RN_RenderCtx *renderer, f32x3 color)
{
    if(!renderer->current_frame_valid){ return; }

    RB_RenderingDesc desc = {
        .render_extent = renderer->current_extent,
        .color_attachments = { {
                .view = renderer->current_view,
                .load_op = RB_LoadOpKind_Clear,
                .store_op = RB_StoreOpKind_Store,
                .clear_color = v4(color.r, color.g, color.b, 1.0f),
        } }
    };

    rb_render_pass_begin(renderer->current_cmd, &desc, RB_RenderingBit_None);
    rb_render_pass_end(renderer->current_cmd);
}

internal void
rn_tonemap(RN_RenderCtx *renderer)
{
    if(!renderer->current_frame_valid){ return; }

    RB_CommandBuffer cmd = renderer->current_cmd;
    rb_barrier(cmd,
        RB_StageBit_ColorOutput, RB_AccessBit_ColorWrite,
        RB_StageBit_Fragment | RB_StageBit_ColorOutput, RB_AccessBit_ShaderRead | RB_AccessBit_ColorWrite);

    RB_RenderingDesc desc = {0};
    desc.render_extent = renderer->current_extent;
    desc.color_attachments[0].view     = renderer->current_view;
    desc.color_attachments[0].load_op  = RB_LoadOpKind_DontCare;
    desc.color_attachments[0].store_op = RB_StoreOpKind_Store;
    rb_render_pass_begin(cmd, &desc, RB_RenderingBit_None);

    RB_Extent2D16 rect = { .x = 0, .y = 0, .w = cast(u16)renderer->current_extent.x, .h = cast(u16)renderer->current_extent.y };
    rb_set_viewport(cmd, (RB_Viewport){ .viewport_rect = rect, .max_depth = 1.0f });
    rb_set_scissor(cmd, rect);
    rb_set_depth_stencil_state(cmd, &(RB_DepthStencilState){0});
    RB_Pipeline tonemap_pipeline = rn_pipeline_resolve(renderer, renderer->tonemap_pipeline);
    rb_bind_pso(cmd, tonemap_pipeline);

    RN_TonemapRoot root = {
        .hdr_slot = renderer->hdr_bindless_slot,
        .exposure = renderer->exposure,
        .bypass   = renderer->tonemap_bypass ? 1u : 0u,
    };
    rb_draw(cmd, rn_frame_push(renderer, root).gpu, 3, 1, 0, 0);
    rb_render_pass_end(cmd);
}

internal void
rn_frame_begin(RN_RenderCtx *renderer, i32x2 framebuffer_size)
{
    rb_delete_queue_tick(&renderer->delete_queue);
    rn_shader_reload_poll(renderer);

    // Under upload_mutex so no upload batch is open on this slot's pools/heaps while they reset.
    RN_FrameCtx *frame_ctx = rn_frame_ctx(renderer);
    MUTEX_SCOPE(&renderer->upload_mutex){
        if(RB_HANDLE_VALID(frame_ctx->last_submit.semaphore)){
            rb_timeline_wait(frame_ctx->last_submit);
        }
        rn_gpu_profile_collect(frame_ctx, rn_frame_slot(renderer));
        rb_command_pool_reset(frame_ctx->frame_pool);
        rb_command_pool_reset(frame_ctx->upload_pool);
        rb_gpu_arena_reset(&frame_ctx->frame_heap);
        rb_gpu_arena_reset(&frame_ctx->upload_heap);
    }
    renderer->current_cmd = rb_commands_begin(frame_ctx->frame_pool);
    rb_descriptor_heaps_set(renderer->current_cmd, renderer->texture_descriptor_heap, renderer->sampler_descriptor_heap);
    rb_drawable_extent_set(framebuffer_size);

    RB_SwapchainFrame frame = rb_swapchain_frame_acquire(renderer->current_cmd);
    renderer->current_frame_valid = RB_HANDLE_VALID(frame.view);
    if(!renderer->current_frame_valid){
        return;
    }
    renderer->current_view   = frame.view;
    renderer->current_extent = frame.extent;
    rn_frame_targets_resize(renderer);
}

internal void
rn_frame_end(RN_RenderCtx *renderer)
{
    if(!renderer->current_frame_valid){ return; }

    // Under upload_mutex so an upload batch never stages in one frame slot and submits in the next.
    MUTEX_SCOPE(&renderer->upload_mutex){
        RB_TimelinePoint completion = { renderer->frame_timeline, renderer->frame_value + 1 };
        rb_submit_and_present(&(RB_SubmitDesc){ .command_buffers = &renderer->current_cmd, .command_buffer_count = 1, .completion = completion });
        rn_frame_ctx(renderer)->last_submit = completion;
        renderer->frame_value = completion.value;
    }
}

////////////////////////////////////////////////////////////////
/// RN_LIVE_RESOURCES

internal RN_LiveHandles
rn_live_handles_create(Arena *arena, i64 capacity)
{
    RN_LiveHandles list = {
        .handles  = PUSH_ARRAY(arena, u64, cast(u64)capacity),
        .capacity = capacity,
    };
    return(list);
}

internal void
rn_live_handles_add(RN_RenderCtx *renderer, RN_LiveHandles *list, u64 handle)
{
    MUTEX_SCOPE(&renderer->live_mutex){
        DOT_ASSERT(list->count < list->capacity, "Live handle list is full (%" PRId64 ")", list->capacity);
        list->handles[list->count++] = handle;
    }
}

internal void
rn_live_handles_remove(RN_RenderCtx *renderer, RN_LiveHandles *list, u64 handle)
{
    MUTEX_SCOPE(&renderer->live_mutex){
        SWAP_REMOVE(list->handles, &list->count, &handle);
    }
}

// The device is idle by now, so whatever is left is destroyed right away
internal void
rn_live_resources_destroy(RN_RenderCtx *renderer)
{
    for(i64 i = 0; i < renderer->live_render_views.count; ++i){
        rb_render_view_destroy((RB_RenderView){ .h = renderer->live_render_views.handles[i] });
    }
    for(i64 i = 0; i < renderer->pipeline_slot_count; ++i){
        RN_PipelineSlot *slot = &renderer->pipeline_slots[i];
        if(RB_HANDLE_VALID(slot->pipeline)){
            rb_pipeline_destroy(slot->pipeline);
        }
        MEMORY_ZERO_STRUCT(slot);
    }
    for(i64 i = 0; i < renderer->live_textures.count; ++i){
        rb_texture_destroy((RB_Texture){ .h = renderer->live_textures.handles[i] });
    }
    renderer->live_render_views.count = 0;
    renderer->pipeline_slot_count     = 0;
    renderer->live_textures.count     = 0;
}

internal RN_ShaderDesc
rn_shader_desc_make(RN_RenderCtx *renderer, RB_ShaderStageKind stage_kind, String8 path, String8 entry_point)
{
    DOT_ASSERT(stage_kind < RB_ShaderStageKind_Count);
    RN_ShaderDesc desc = {
        .stage_kind  = stage_kind,
        .path        = path,
        .entry_point = entry_point,
        .options     = {
            .optimization        = cast(RN_ShaderOptimizationLevel)rn_g_shader_optimization_level,
            .debug_info          = cast(RN_ShaderDebugInfoLevel)rn_g_shader_debug_info_level,
            .floating_point_kind = cast(RN_ShaderFloatingPointModeKind)rn_g_shader_floating_point_mode,
            .compile_flags       = rn_g_shader_warnings_as_errors ? RN_ShaderCompileBit_WarningsAsErrors : 0,
        },
    };
    if(!renderer->descriptor_heap){
        desc.options.compile_flags |= RN_ShaderCompileBit_MutableDescriptorSet;
    }
    return(desc);
}

internal u64
rn_shader_sources_modified_ns(RN_RenderCtx *renderer, RB_ShaderStageKind stage_kind, String8 path, String8 entry_point)
{
    RN_ShaderDesc desc = rn_shader_desc_make(renderer, stage_kind, path, entry_point);
    u64 hash = rn_shader_cache_hash(&desc);
    Scratch s = scratch_begin(1, &renderer->permanent_arena);
    RN_ShaderCachePaths paths = rn_shader_cache_paths_from_hash(s.arena, hash);
    u64 modified_ns = rn_shader_cache_sources_modified_ns(&desc, &paths);
    scratch_end(s);
    return(modified_ns);
}

internal RN_ShaderCompileResult
rn_shader_spirv_get_or_compile(RN_RenderCtx *renderer, RB_ShaderStageKind stage_kind, String8 path, String8 entry_point)
{
    RN_ShaderDesc desc = rn_shader_desc_make(renderer, stage_kind, path, entry_point);
    u64 hash = rn_shader_cache_hash(&desc);
    RN_ShaderCachePaths paths = rn_shader_cache_paths_from_hash(renderer->permanent_arena, hash);

    b32 need_recompile = rn_shader_cache_is_stale(&desc, &paths);
    b32 compilation_success = false;
    if(need_recompile){
        DOT_LOG("Recompiling %S %S", path, entry_point);
        DOT_PROFILE_BLOCK("Shader compile"){ compilation_success = rn_shader_compile_from_path(renderer->slang, &desc, &paths); }
        if(!compilation_success){
            DOT_WARNING("Failed to compile shader %S %S", path, entry_point);
        }
    }

    RN_ShaderCachedData *shader_stage = hm_get_or_create(renderer->permanent_arena, &renderer->shader_cache, paths.spirv_path);

    b32 just_created = !rn_shader_module_is_initialized(shader_stage);
    b32 should_update_shader = (need_recompile && compilation_success) || just_created;
    if(should_update_shader){
        shader_stage->compiled_path = paths.spirv_path;
        shader_stage->path = path;
        shader_stage->byte_code = os_read_entire_file(renderer->permanent_arena, paths.spirv_path);
        if(shader_stage->byte_code.size == 0){
            DOT_WARNING("Failed to read shader %S compilation %S", path, paths.spirv_path);
        }
    }
    RN_ShaderCompileResult result = {
        .spirv = shader_stage->byte_code,
        .ok    = !need_recompile || compilation_success,
    };
    return(result);
}
