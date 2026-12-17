DOT_BOOT_SETTING(u32,"Render", rn_gtransient_memory_size_b, DOT_MB(80));
DOT_BOOT_SETTING(u32,"Render", rn_gpermanent_memory_size_b, DOT_MB(80));
DOT_BOOT_SETTING(u32,"Render", rn_g_frame_arena_size_b, DOT_KB(32));
DOT_BOOT_SETTING(u32,"Render", rn_g_texture_heap_size_b, DOT_MB(512));
DOT_BOOT_SETTING(u32,"Render", rn_g_texture_heap_block_max, 16384);
DOT_BOOT_SETTING(u32,"Render", rn_g_data_heap_size_b, DOT_MB(64));
DOT_BOOT_SETTING(u32,"Render", rn_g_data_heap_block_max, 16384);
DOT_BOOT_SETTING(u32,"Render", rn_g_frame_heap_size_b, DOT_MB(4));   // per frame in flight
DOT_BOOT_SETTING(u32,"Render", rn_g_upload_batch_staging_size_b, DOT_MB(64));
DOT_BOOT_SETTING(u32,"Render", rn_g_upload_batch_count, 3);
DOT_BOOT_SETTING(u32,"Render", rn_g_upload_copy_max, 4096);
DOT_BOOT_SETTING(u32,"Render", rn_g_upload_init_max, 1024);
DOT_BOOT_SETTING(u32,"Render", rn_g_delete_queue_reserve_size_b, DOT_MB(64));
DOT_BOOT_SETTING(u32,"Render", rn_g_texture_descriptor_max, 16384);
DOT_BOOT_SETTING(u32,"Render", rn_g_sampler_descriptor_max, 32);
DOT_BOOT_SETTING(u32,"Render", rn_g_live_texture_max, 4096);
DOT_BOOT_SETTING(u32,"Render", rn_g_live_render_view_max, 64);
DOT_BOOT_SETTING(f32,"Render", rn_g_max_anisotropy, 16.0f);
DOT_BOOT_SETTING(f32x4,"Render", rn_g_null_texture_color, {0});

DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_device_kind, RB_BackendKind_Default);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_device_permanent_memory_size_b, DOT_MB(64));
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_timestamp_query_max, 64); // Per command buffer; 0 disables rb_cmd_list_write_timestamp
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_frame_overlap, 3);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_general_queue_count, 1);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_compute_queue_count, 0);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_copy_queue_count, 0);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_swapchain_format, RB_FormatKind_Bgra8_Srgb);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_swapchain_color_space, RB_ColorSpaceKind_Srgb);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_depth_stencil_format, RB_FormatKind_D32_Float);
DOT_BOOT_SETTING(u32,"RenderDevice", rn_g_output_color_format, RB_FormatKind_Rg11b10_Float);
DOT_SETTING(u32,"RenderDevice", rn_g_present_mode, RB_PresentModeKind_Mailbox);

DOT_BOOT_SETTING(u32,"ShaderCache", rn_g_shader_cache_bucket_count, 64);
DOT_SETTING(u32,"Shader", rn_g_shader_optimization_level, DOT_DEBUG ? RN_ShaderOptimizationLevel_None : RN_ShaderOptimizationLevel_Default);
DOT_SETTING(u32,"Shader", rn_g_shader_debug_info_level, RN_ShaderDebugInfoLevel_Standard);
DOT_SETTING(u32,"Shader", rn_g_shader_floating_point_mode, RN_ShaderFloatingPointModeKind_Default);
DOT_SETTING(b32,"Shader", rn_g_shader_warnings_as_errors, false);
DOT_SETTING(u32,"Shader", rn_g_shader_reload_poll_ms, 250);

enum
{
    RN_TRACY_GPU_CONTEXT_TYPE_VULKAN      = 2,
    RN_TRACY_GPU_CONTEXT_TYPE_DIRECT3D12  = 4,
    RN_TRACY_GPU_CONTEXT_FLAG_CALIBRATION = 1 << 0,
};

internal u32            rn_frame_slot_index(RN_RenderCtx *renderer);
internal RN_FrameSlot  *rn_frame_slot_current(RN_RenderCtx *renderer);
internal void           rn_gpu_profile_init(RN_RenderCtx *renderer, RB_DeviceInfo *device_info);
internal RN_ShaderDesc  rn_shader_desc_make(RN_RenderCtx *renderer, RB_ShaderStageKind stage_kind, String8 path, String8 entry_point, u32x3 threadgroup_size, RN_ShaderOptimizationLevel optimization);
internal RN_ShaderCompileResult rn_shader_spirv_get_or_compile(RN_RenderCtx *renderer, const RN_ShaderDesc *desc);
internal u64            rn_shader_sources_modified_ns(RN_RenderCtx *renderer, const RN_ShaderDesc *desc);
internal void           rn_frame_targets_resize(RN_RenderCtx *renderer, i32x2 extent);
internal void           rn_frame_targets_destroy(RN_RenderCtx *renderer);
internal RN_LiveHandles rn_live_handles_create(Arena *arena, i64 capacity);
internal void           rn_live_handles_add(RN_LiveHandles *list, u64 handle);
internal void           rn_live_handles_remove(RN_LiveHandles *list, u64 handle);
internal void           rn_live_resources_destroy(RN_RenderCtx *renderer);
internal RB_PSO         rn_pso_resolve(RN_PSO handle);

internal b32
rn_renderdoc_attached(void)
{
#if DOT_OS_WINDOWS
    return os_library_is_loaded(str8("renderdoc.dll"));
#else
    return os_library_is_loaded(str8("librenderdoc.so"));
#endif
}

internal RN_RenderCtx *
rn_create(OS_NativeWindow native_window)
{
    Arena *permanent_arena = arena_create(
        .reserve_size = rn_gpermanent_memory_size_b,
        .name         = str8("Application render permanent"));

    RN_RenderCtx *renderer    = push_struct(permanent_arena, RN_RenderCtx);
    renderer->permanent_arena = permanent_arena;
    renderer->transient_arena = arena_create(
        .reserve_size = rn_gtransient_memory_size_b,
        .name         = str8("Application renderer transient"));

    renderer->resources.mutex             = mutex_alloc();
    renderer->resources.live_textures     = rn_live_handles_create(renderer->permanent_arena, rn_g_live_texture_max);
    renderer->resources.live_render_views = rn_live_handles_create(renderer->permanent_arena, rn_g_live_render_view_max);

    hm_init(renderer->permanent_arena, &renderer->shader_cache, rn_g_shader_cache_bucket_count, hm_hasheq_string8);
    renderer->slang = push_struct(renderer->permanent_arena, RN_Slang);

    os_directory_create_if_not_exists(str8(DOT_ENGINE_CACHE_PATH));
    os_directory_create_if_not_exists(str8(DOT_COMPILED_SHADER_PATH));

    renderer->frame_slot_count = rn_g_frame_overlap;
    renderer->frame_slots      = push_array(renderer->permanent_arena, RN_FrameSlot, renderer->frame_slot_count);
    for(u8 i = 0; i < renderer->frame_slot_count; ++i){
        renderer->frame_slots[i].slot_index = i;
        renderer->frame_slots[i].temp_arena = arena_create(
            .reserve_size = rn_g_frame_arena_size_b,
            .name         = str8("Renderer frame slot"));
    }

    RB_DeviceDesc device_desc = {
        .permanent_memory_size = rn_g_device_permanent_memory_size_b,
        .timestamp_query_max   = rn_g_timestamp_query_max,
        .frame_overlap         = rn_g_frame_overlap,
        .general_queue_count   = rn_g_general_queue_count,
        .compute_queue_count   = rn_g_compute_queue_count,
        .copy_queue_count      = rn_g_copy_queue_count,
        .swapchain_format      = cast(RB_FormatKind) rn_g_swapchain_format,
        .swapchain_color_space = cast(RB_ColorSpaceKind) rn_g_swapchain_color_space,
        .depth_format          = cast(RB_FormatKind) rn_g_depth_stencil_format,
        .output_color_format   = cast(RB_FormatKind) rn_g_output_color_format,
        .present_mode          = cast(RB_PresentModeKind) rn_g_present_mode,
        .bindless_layout       = {
            .texture_set     = RN_BINDLESS_TEXTURE_SET,
            .texture_binding = RN_BINDLESS_RESOURCE_HEAP_BINDING,
            .sampler_set     = RN_BINDLESS_SAMPLER_SET,
            .sampler_binding = RN_BINDLESS_SAMPLER_BINDING,
        },
    };
    renderer->device = rb_device_create(cast(RB_BackendKind) rn_g_device_kind, native_window, &device_desc);

    RB_DeviceInfo device_info = rb_device_info(renderer->device);
    log_info("Render device: {} ({})", fmt_str8(device_info.name), fmt_cstr(device_info.is_integrated_gpu ? "integrated" : "discrete"));
    renderer->has_descriptor_heap = device_info.has_descriptor_heap;
    renderer->format_presets[RN_FormatKind_OutputColor    - RN_FormatKind_FirstPreset] = device_info.output_color_format;
    renderer->format_presets[RN_FormatKind_SwapchainColor - RN_FormatKind_FirstPreset] = device_info.swapchain_format;
    renderer->format_presets[RN_FormatKind_DepthStencil   - RN_FormatKind_FirstPreset] = device_info.depth_format;

    renderer->resources.texture_heap = rb_texture_heap_arena_create(renderer->device, renderer->permanent_arena, rn_g_texture_heap_size_b, rn_g_texture_heap_block_max);
    renderer->resources.data_heap    = rb_gpu_tlsf_heap_create(renderer->device, renderer->permanent_arena, rn_g_data_heap_size_b, rn_g_data_heap_block_max);
    for EACH_INDEX(i, renderer->frame_slot_count){
        renderer->frame_slots[i].frame_heap = rb_gpu_arena_create(renderer->device, RB_MemoryKind_CpuToGpu, rn_g_frame_heap_size_b);
        renderer->frame_slots[i].frame_command_allocator = rb_cmd_allocator_create(renderer->device, RB_QueueKind_General);
        renderer->frame_slots[i].timestamp_values = push_array(renderer->permanent_arena, u64, rn_g_timestamp_query_max);
    }
    renderer->uploads.pending_upload_mutex = mutex_alloc();

    renderer->uploads.batch_count = rn_g_upload_batch_count;
    renderer->uploads.batches     = push_array(renderer->permanent_arena, RN_UploadBatch, rn_g_upload_batch_count);
    for(i64 i = 0; i < renderer->uploads.batch_count; ++i){
        renderer->uploads.batches[i].pool    = rb_cmd_allocator_create(renderer->device, RB_QueueKind_General);
        renderer->uploads.batches[i].staging = rb_gpu_arena_create(renderer->device, RB_MemoryKind_Staging, rn_g_upload_batch_staging_size_b);
    }

    renderer->uploads.uninitialized_textures = push_array(renderer->permanent_arena, RB_Texture, rn_g_upload_init_max);
    renderer->uploads.texture_copies         = push_array(renderer->permanent_arena, RN_UploadTextureCopy, rn_g_upload_copy_max);
    renderer->uploads.memory_copies          = push_array(renderer->permanent_arena, RN_UploadMemoryCopy, rn_g_upload_copy_max);

    renderer->queue_submit_mutex  = mutex_alloc();
    renderer->standalone_submit_timeline = rb_timeline_create(renderer->device, 0);

    renderer->frame_timeline         = rb_timeline_create(renderer->device, 0);
    renderer->resources.delete_queue = rb_delete_queue_create(renderer->frame_timeline, rn_g_delete_queue_reserve_size_b);

    RN_TextureDescriptorSlots *texture_descriptor_slots = &renderer->resources.texture_descriptor_slots;
    texture_descriptor_slots->texture_heap = rb_gpu_heap_create(renderer->device, RB_MemoryKind_TextureDescriptorHeap, cast(i64)(rn_g_texture_descriptor_max * device_info.texture_descriptor_size));
    texture_descriptor_slots->first_unused_slot = RN_NULL_TEXTURE_SLOT + 1;
    texture_descriptor_slots->free_slots        = push_array(renderer->permanent_arena, RN_TextureSlot, rn_g_texture_descriptor_max);
    texture_descriptor_slots->retired_slots     = push_array(renderer->permanent_arena, RN_RetiredTextureSlot, rn_g_texture_descriptor_max);

    renderer->sampler_descriptor_slots.sampler_heap    = rb_gpu_heap_create(renderer->device, RB_MemoryKind_SamplerDescriptorHeap, cast(i64)(rn_g_sampler_descriptor_max * device_info.sampler_descriptor_size));
    renderer->sampler_descriptor_slots.slot_descs      = push_array(renderer->permanent_arena, RB_SamplerDesc, rn_g_sampler_descriptor_max);

    rn_gpu_profile_init(renderer, &device_info);

    RB_TextureDesc null_texture_desc = {0};
    null_texture_desc.width          = 1;
    null_texture_desc.height         = 1;
    null_texture_desc.depth          = 1;
    null_texture_desc.array_layers   = 1;
    null_texture_desc.mip_levels     = 1;
    null_texture_desc.format_kind    = RB_FormatKind_Rgba8_Unorm;
    null_texture_desc.dimension_kind = RB_TextureDimensionKind_2D;
    null_texture_desc.debug_name     = str8("Null texture");
    u8 null_texture_data[4];
    for EACH_INDEX(i, CountOfArray(null_texture_data)){
        f32 channel = DOT_CLAMP01(rn_g_null_texture_color.e[i]);
        null_texture_data[i] = cast(u8)(channel * 255.0f + 0.5f);
    }
    RB_TlsfAllocation null_texture_heap_allocation = {0};
    RB_Texture null_texture = rn_texture_handle_create(renderer, &null_texture_desc, null_texture_data, &null_texture_heap_allocation);
    Assert(RB_HANDLE_VALID(null_texture), "Could not create the null texture");
    RB_TextureDescriptorDesc null_texture_descriptor_desc = {0};
    rb_texture_descriptor_write(texture_descriptor_slots->texture_heap, RN_NULL_TEXTURE_SLOT, null_texture, RB_TextureDescriptorKind_Sampled, &null_texture_descriptor_desc);
    renderer->null_texture = (RN_Texture){ .handle = null_texture, .slot = RN_NULL_TEXTURE_SLOT, .heap_allocation = null_texture_heap_allocation };
    return(renderer);
}

internal void
rn_destroy(RN_RenderCtx *renderer)
{
    rb_wait_idle(renderer->device);
    rn_frame_targets_destroy(renderer);
    rb_delete_queue_drain(&renderer->resources.delete_queue);
    rb_delete_queue_destroy(&renderer->resources.delete_queue);
    rn_live_resources_destroy(renderer);

    for EACH_INDEX(i, renderer->frame_slot_count){
        rb_gpu_arena_destroy(&renderer->frame_slots[i].frame_heap);
        rb_cmd_allocator_destroy(renderer->frame_slots[i].frame_command_allocator);
    }
    rb_gpu_tlsf_heap_destroy(&renderer->resources.data_heap);
    rb_gpu_heap_destroy(renderer->resources.texture_descriptor_slots.texture_heap);
    rb_gpu_heap_destroy(renderer->sampler_descriptor_slots.sampler_heap);
    for(i64 i = 0; i < renderer->uploads.batch_count; ++i){
        rb_cmd_allocator_destroy(renderer->uploads.batches[i].pool);
        rb_gpu_arena_destroy(&renderer->uploads.batches[i].staging);
    }
    mutex_release(renderer->uploads.pending_upload_mutex);
    mutex_release(renderer->queue_submit_mutex);
    rb_texture_heap_arena_destroy(&renderer->resources.texture_heap);
    mutex_release(renderer->resources.mutex);
    rb_timeline_destroy(renderer->standalone_submit_timeline);
    rb_timeline_destroy(renderer->frame_timeline);
    rb_device_destroy(renderer->device);

    for EACH_INDEX(i, renderer->frame_slot_count){
        arena_destroy(renderer->frame_slots[i].temp_arena);
    }
    arena_destroy(renderer->transient_arena);
    arena_destroy(renderer->permanent_arena);
}

void
rn_texture_destroy(RN_RenderCtx *renderer, RN_Texture texture)
{
    b32 is_null_texture = texture.handle.h == renderer->null_texture.handle.h;
    if(is_null_texture){ return; } // failed loads fall back to it
    MUTEX_SCOPE(renderer->resources.mutex)
    {
        rn_live_handles_remove(&renderer->resources.live_textures, texture.handle.h);
        rb_delete_queue_defer_texture(&renderer->resources.delete_queue, texture.handle);
        rb_delete_queue_defer_tlsf_free(&renderer->resources.delete_queue, &renderer->resources.texture_heap.tlsf, texture.heap_allocation);
    }
    rn_texture_slot_free(renderer, texture.slot);
}

void
rn_pso_destroy(RN_RenderCtx *renderer, RN_PSO handle)
{
    if(!RB_HANDLE_VALID(handle)){
        return;
    }
    RN_PSOSlot *slot = DOT_CONTAINER_OF(cast(RB_PSO*)handle.h, RN_PSOSlot, pso);
    if(RB_HANDLE_VALID(slot->pso)){
        MUTEX_SCOPE(renderer->resources.mutex)
        {
            rb_delete_queue_defer_pso(&renderer->resources.delete_queue, slot->pso);
        }
    }

    DLL_REMOVE(renderer->live_psos_head, slot);
    SLL_STACK_PUSH(renderer->free_pso_slots, slot);
}

void
rn_render_view_destroy(RN_RenderCtx *renderer, RB_RenderView handle)
{
    MUTEX_SCOPE(renderer->resources.mutex)
    {
        rn_live_handles_remove(&renderer->resources.live_render_views, handle.h);
        rb_delete_queue_defer_render_view(&renderer->resources.delete_queue, handle);
    }
}

RB_RenderView
rn_render_view_create(RN_RenderCtx *renderer, RB_Texture texture, RB_RenderViewDesc desc)
{
    RB_RenderView view = {0};
    MUTEX_SCOPE(renderer->resources.mutex)
    {
        view = rb_render_view_create(texture, desc);
        if(RB_HANDLE_VALID(view)){
            rn_live_handles_add(&renderer->resources.live_render_views, view.h);
        }
    }
    return(view);
}

////////////////////////////////////////////////////////////////
/// RN_RECORDING

RB_GpuRange
rn_frame_push_data(RN_FrameRecordCtx *record, void *data, i64 size)
{
    Assert(record->frame_slot, "rn_frame_push needs the frame's record ctx (renderer->current_record)");
    RB_GpuRange range = rb_gpu_arena_push_data_atomic(&record->frame_slot->frame_heap, data, size);
    Assert(range.gpu, "Frame heap exhausted ({} requested)", fmt_mem_size(cast(u64)size));
    return(range);
}

void
rn_bind_pso(RB_CommandList cmd, RN_PSO pso)
{
    RB_PSO rb_pso = rn_pso_resolve(pso);
    rb_cmd_list_pso_bind(cmd, rb_pso);
}

////////////////////////////////////////////////////////////////
/// RN_GPU_PROFILE

internal u16
rn_gpu_timestamp_write(RN_FrameRecordCtx *record)
{
    RN_FrameSlot *frame_slot = record->frame_slot;
    Assert(frame_slot->timestamp_count < rn_g_timestamp_query_max, "More than {} GPU profile timestamps in one frame, raise rn_g_timestamp_query_max", fmt_uint(rn_g_timestamp_query_max));
    u32 index = frame_slot->timestamp_count++;
    rb_cmd_list_write_timestamp(record->cmd, &frame_slot->timestamp_values[index], RB_StageBit_AllCommands);
    return(cast(u16)(frame_slot->slot_index * rn_g_timestamp_query_max + index));
}

void
rn_gpu_profile_begin(RN_FrameRecordCtx *record, String8 name, SourceLocation location, String8 func)
{
    DOT_UNUSED(location, func);
    rb_cmd_list_debug_label_begin(record->cmd, name);
#if DOT_ENABLED(TRACY_ENABLE)
    if(record->gpu_profile_enabled){
        u64 srcloc = ___tracy_alloc_srcloc_name(location.line, location.file.cstr, cast(size_t)location.file.size, func.cstr, cast(size_t)func.size, cast(const char*)name.str, cast(size_t)name.size, 0);
        u16 query_id = rn_gpu_timestamp_write(record);
        ___tracy_emit_gpu_zone_begin_alloc_serial((struct ___tracy_gpu_zone_begin_data){ .srcloc = srcloc, .queryId = query_id, .context = cast(u8)record->queue });
    }
#endif
}

void
rn_gpu_profile_end(RN_FrameRecordCtx *record)
{
#if DOT_ENABLED(TRACY_ENABLE)
    if(record->gpu_profile_enabled){
        u16 query_id = rn_gpu_timestamp_write(record);
        ___tracy_emit_gpu_zone_end_serial((struct ___tracy_gpu_zone_end_data){ .queryId = query_id, .context = cast(u8)record->queue });
    }
#endif
    rb_cmd_list_debug_label_end(record->cmd);
}

internal void
rn_gpu_profile_collect(RN_RenderCtx *renderer, RN_FrameSlot *frame_slot)
{
#if DOT_ENABLED(TRACY_ENABLE)
    rb_cmd_allocator_read_timestamps(frame_slot->frame_command_allocator);
    for(u32 i = 0; i < frame_slot->timestamp_count; ++i){
        u16 query_id = cast(u16)(frame_slot->slot_index * rn_g_timestamp_query_max + i);
        ___tracy_emit_gpu_time_serial((struct ___tracy_gpu_time_data){ .gpuTime = cast(i64)frame_slot->timestamp_values[i], .queryId = query_id, .context = RB_QueueKind_General });
    }
    if(renderer->profile.supports_calibration){
        RB_TimestampCalibration calibration = rb_timestamp_calibrate(renderer->device);
        if(calibration.valid && calibration.cpu_ns > renderer->profile.last_calibration_cpu_ns){
            i64 cpu_delta = cast(i64)(calibration.cpu_ns - renderer->profile.last_calibration_cpu_ns);
            renderer->profile.last_calibration_cpu_ns = calibration.cpu_ns;
            for(u32 queue = 0; queue < RB_QueueKind_Max; ++queue){
                if(renderer->profile.has_queue_context[queue]){
                    ___tracy_emit_gpu_calibration_serial((struct ___tracy_gpu_calibration_data){ .gpuTime = cast(i64)calibration.gpu_ticks, .cpuDelta = cpu_delta, .context = cast(u8)queue });
                }
            }
        }
    }
#else
    DOT_UNUSED(renderer);
#endif
    frame_slot->timestamp_count = 0;
}

internal void
rn_gpu_profile_init(RN_RenderCtx *renderer, RB_DeviceInfo *device_info)
{
    DOT_UNUSED(renderer, device_info);
#if DOT_ENABLED(TRACY_ENABLE)
    b32 device_has_timestamps = device_info->timestamp_period_ns > 0.0f;
    if(!device_has_timestamps){
        log_warning("Device has no timestamps, GPU profile blocks only record debug labels");
        return;
    }
    Assert(renderer->frame_slot_count * rn_g_timestamp_query_max <= U16_MAX, "Tracy GPU query ids are 16 bit");

    u8 context_type = 0;
    partial_switch_begin(device_info->kind){
    case RB_BackendKind_Vk:   context_type = RN_TRACY_GPU_CONTEXT_TYPE_VULKAN;     break;
    case RB_BackendKind_Dx12: context_type = RN_TRACY_GPU_CONTEXT_TYPE_DIRECT3D12; break;
    default: break;
    }partial_switch_end;
    if(!context_type){
        log_warning("No Tracy GPU context type for device kind {}, GPU profile blocks only record debug labels", fmt_uint(device_info->kind));
        return;
    }

    u8 flags = 0;
    RB_TimestampCalibration calibration = rb_timestamp_calibrate(renderer->device);
    if(calibration.valid){
        flags = RN_TRACY_GPU_CONTEXT_FLAG_CALIBRATION;
        renderer->profile.supports_calibration    = true;
        renderer->profile.last_calibration_cpu_ns = calibration.cpu_ns;
    }

    u32 queue_counts[RB_QUEUE_KIND_COUNT] = {
        [RB_QueueKind_General / RB_QUEUE_PER_KIND_MAX] = device_info->general_queue_count,
        [RB_QueueKind_Compute / RB_QUEUE_PER_KIND_MAX] = device_info->compute_queue_count,
        [RB_QueueKind_Copy    / RB_QUEUE_PER_KIND_MAX] = device_info->copy_queue_count,
    };
    b8 has_queue_timestamps[RB_QUEUE_KIND_COUNT] = {
        [RB_QueueKind_General / RB_QUEUE_PER_KIND_MAX] = device_info->has_general_queue_timestamps,
        [RB_QueueKind_Compute / RB_QUEUE_PER_KIND_MAX] = device_info->has_compute_queue_timestamps,
        [RB_QueueKind_Copy    / RB_QUEUE_PER_KIND_MAX] = device_info->has_copy_queue_timestamps,
    };
    String8 queue_kind_names[RB_QUEUE_KIND_COUNT] = { str8_lit("General"), str8_lit("Compute"), str8_lit("Copy") };

    Scratch scratch = scratch_begin(0,0);
    for(u32 block = 0; block < RB_QUEUE_KIND_COUNT; ++block){
        if(!has_queue_timestamps[block]){
            continue;
        }
        for(u32 local_index = 0; local_index < queue_counts[block]; ++local_index){
            u32 queue = block * RB_QUEUE_PER_KIND_MAX + local_index;

            i64 gpu_time = 0;
            if(calibration.valid){
                gpu_time = cast(i64)calibration.gpu_ticks;
            }else{
                RB_CommandAllocator allocator = rb_cmd_allocator_create(renderer->device, queue);
                RB_TimelineSemaphore timeline = rb_timeline_create(renderer->device, 0);
                u64 timestamp = 0;
                RB_CommandList cmd = rb_cmd_list_begin(allocator);
                rb_cmd_list_write_timestamp(cmd, &timestamp, RB_StageBit_AllCommands);
                rb_cmd_list_end(cmd);
                RB_TimelinePoint completion = { timeline, 1 };
                MUTEX_SCOPE(renderer->queue_submit_mutex)
                {
                    rb_submit(renderer->device, &(RB_SubmitDesc){ .command_buffers = &cmd, .command_buffer_count = 1, .queue = queue, .completion = completion });
                }
                rb_timeline_wait(completion);
                rb_cmd_allocator_read_timestamps(allocator);
                rb_cmd_allocator_destroy(allocator);
                rb_timeline_destroy(timeline);
                gpu_time = cast(i64)timestamp;
            }

            ___tracy_emit_gpu_new_context_serial((struct ___tracy_gpu_new_context_data){
                .gpuTime = gpu_time,
                .period  = device_info->timestamp_period_ns,
                .context = cast(u8)queue,
                .flags   = flags,
                .type    = context_type,
            });
            String8 context_name = str8_fmt(scratch.arena, "GPU {} {}", fmt_str8(queue_kind_names[block]), fmt_uint(local_index));
            ___tracy_emit_gpu_context_name_serial((struct ___tracy_gpu_context_name_data){ .context = cast(u8)queue, .name = cast(const char*)context_name.str, .len = cast(u16)context_name.size });
            renderer->profile.has_queue_context[queue] = true;
        }
    }
    scratch_end(scratch);
#endif
}

internal void
rn_frame_targets_destroy(RN_RenderCtx *renderer)
{
    b32 targets_created = RB_HANDLE_VALID(renderer->frame_render_targets.depth_view);
    if(!targets_created){ return; }
    rn_render_view_destroy(renderer, renderer->frame_render_targets.depth_view);
    rn_render_view_destroy(renderer, renderer->frame_render_targets.output_color_view);
    MUTEX_SCOPE(renderer->resources.mutex)
    {
        rb_delete_queue_defer_texture(&renderer->resources.delete_queue, renderer->frame_render_targets.depth_texture);
        rb_delete_queue_defer_texture(&renderer->resources.delete_queue, renderer->frame_render_targets.output_color_texture);
        rb_delete_queue_defer_texture_heap(&renderer->resources.delete_queue, renderer->frame_render_targets.texture_heap);
    }
    rn_texture_slot_free(renderer, renderer->frame_render_targets.depth_slot);
    rn_texture_slot_free(renderer, renderer->frame_render_targets.output_color_slot);
    renderer->frame_render_targets.texture_heap         = (RB_TextureHeap){0};
    renderer->frame_render_targets.depth_view           = (RB_RenderView){0};
    renderer->frame_render_targets.depth_texture        = (RB_Texture){0};
    renderer->frame_render_targets.output_color_view    = (RB_RenderView){0};
    renderer->frame_render_targets.output_color_texture = (RB_Texture){0};
    renderer->frame_render_targets.extent       = (i32x2){0};
}

internal void
rn_frame_targets_resize(RN_RenderCtx *renderer, i32x2 extent)
{
    b32 targets_created      = RB_HANDLE_VALID(renderer->frame_render_targets.depth_view);
    b32 targets_match_extent = targets_created && extent.x == renderer->frame_render_targets.extent.x && extent.y == renderer->frame_render_targets.extent.y;
    if(targets_match_extent){
        return;
    }
    rn_frame_targets_destroy(renderer);

    RB_TextureDesc depth_desc = {0};
    depth_desc.dimension_kind = RB_TextureDimensionKind_2D;
    depth_desc.format_kind    = rn_format_resolve(renderer, RN_FormatKind_DepthStencil);
    depth_desc.width          = cast(u16) extent.x;
    depth_desc.height         = cast(u16) extent.y;
    depth_desc.depth          = 1;
    depth_desc.array_layers   = 1;
    depth_desc.mip_levels     = 1;
    depth_desc.debug_name     = str8("Depth");

    RB_TextureDesc output_color_desc = depth_desc;
    output_color_desc.format_kind         = rn_format_resolve(renderer, RN_FormatKind_OutputColor);
    output_color_desc.texture_usage_flags = RB_TextureUsageBit_RenderTarget;
    output_color_desc.debug_name          = str8("Output color");

    SizeAlign depth_size_align        = rb_texture_size_align(renderer->device, &depth_desc);
    SizeAlign output_color_size_align = rb_texture_size_align(renderer->device, &output_color_desc);
    i64 depth_offset        = 0;
    i64 output_color_offset = AlignPow2(depth_offset + depth_size_align.size, output_color_size_align.align);
    i64 heap_size           = output_color_offset + output_color_size_align.size;
    renderer->frame_render_targets.texture_heap = rb_texture_heap_create(renderer->device, heap_size);

    MUTEX_SCOPE(renderer->resources.mutex)
    {
        renderer->frame_render_targets.depth_texture        = rb_texture_create(&depth_desc, renderer->frame_render_targets.texture_heap, depth_offset);
        renderer->frame_render_targets.depth_view           = rb_render_view_create(renderer->frame_render_targets.depth_texture, (RB_RenderViewDesc){0});
        renderer->frame_render_targets.output_color_texture = rb_texture_create(&output_color_desc, renderer->frame_render_targets.texture_heap, output_color_offset);
        renderer->frame_render_targets.output_color_view    = rb_render_view_create(renderer->frame_render_targets.output_color_texture, (RB_RenderViewDesc){0});
    }
    renderer->frame_render_targets.depth_slot        = rn_texture_slot_alloc(renderer, renderer->frame_render_targets.depth_texture, RB_TextureDescriptorKind_Sampled);
    renderer->frame_render_targets.output_color_slot = rn_texture_slot_alloc(renderer, renderer->frame_render_targets.output_color_texture, RB_TextureDescriptorKind_Sampled);

    RB_Texture targets[] = { renderer->frame_render_targets.depth_texture, renderer->frame_render_targets.output_color_texture };
    rb_cmd_list_texture_initialize(renderer->current_record.cmd, targets, CountOfArray(targets));
    renderer->frame_render_targets.extent = extent;
}

internal u32
rn_frame_slot_index(RN_RenderCtx *renderer)
{
    u32 slot_index = cast(u32)(renderer->submitted_frame_count % renderer->frame_slot_count);
    return(slot_index);
}

internal RN_FrameSlot *
rn_frame_slot_current(RN_RenderCtx *renderer)
{
    u32 slot_index = rn_frame_slot_index(renderer);
    return(&renderer->frame_slots[slot_index]);
}

RB_GpuTlsfAllocation
rn_data_heap_alloc(RN_RenderCtx *renderer, i64 size)
{
    RB_GpuTlsfAllocation allocation = {0};
    MUTEX_SCOPE(renderer->resources.mutex)
    {
        allocation = rb_gpu_tlsf_heap_alloc(&renderer->resources.data_heap, size);
    }
    Assert(allocation.address, "Data heap exhausted ({} requested)", fmt_mem_size(cast(u64)size));
    return(allocation);
}

void
rn_data_heap_free(RN_RenderCtx *renderer, RB_GpuTlsfAllocation allocation)
{
    MUTEX_SCOPE(renderer->resources.mutex)
    {
        rb_delete_queue_defer_tlsf_free(&renderer->resources.delete_queue, &renderer->resources.data_heap.tlsf, allocation.tlsf_allocation);
    }
}

RB_FormatKind
rn_format_resolve(RN_RenderCtx *renderer, RN_FormatKind format)
{
    if(format < RB_FormatKind_Count){
        return(format);
    }
    Assert(format >= RN_FormatKind_FirstPreset && format < RN_FormatKind_Count, "Format kind {} is neither an RB_FormatKind nor a preset", fmt_uint(format));
    return(renderer->format_presets[format - RN_FormatKind_FirstPreset]);
}

////////////////////////////////////////////////////////////////
/// RN_UPLOAD

internal RB_TimelinePoint
rn_standalone_submit(RN_RenderCtx *renderer, RB_CommandList cmd)
{
    RB_TimelinePoint completion = {0};

    MUTEX_SCOPE(renderer->queue_submit_mutex)
    {
        renderer->standalone_submit_count += 1;
        completion = (RB_TimelinePoint){ renderer->standalone_submit_timeline, renderer->standalone_submit_count };
        rb_submit(renderer->device, &(RB_SubmitDesc){ .command_buffers = &cmd, .command_buffer_count = 1, .completion = completion });
    }
    return(completion);
}

// Waits for the current batch's previous submit and resets it the first time it is used again
internal RN_UploadBatch *
rn_upload_batch_current(RN_RenderCtx *renderer)
{
    RN_UploadBatch *batch = &renderer->uploads.batches[renderer->uploads.current_batch];
    b32 batch_needs_recycle = RB_HANDLE_VALID(batch->pending_completion.semaphore);
    if(batch_needs_recycle){
        DOT_PROFILE_BLOCK("Upload batch wait"){
            rb_timeline_wait(batch->pending_completion);
        }
        batch->pending_completion = (RB_TimelinePoint){0};
        rb_cmd_allocator_reset(batch->pool);
        rb_gpu_arena_reset(&batch->staging);
    }
    return(batch);
}

internal RB_TimelinePoint
rn_upload_submit(RN_RenderCtx *renderer)
{
    b32 nothing_to_submit = !renderer->uploads.uninitialized_texture_count && !renderer->uploads.texture_copy_count && !renderer->uploads.memory_copy_count;
    if(nothing_to_submit){
        return(renderer->uploads.last_submit_completion);
    }
    DOT_PROFILE_BLOCK("Upload writes wait"){
        while(ins_atomic_i64_add_eval(&renderer->uploads.uncommitted_staging_write_count, 0) != 0){}
    }

    RN_UploadBatch  *batch = rn_upload_batch_current(renderer);
    RB_CommandList cmd   = rb_cmd_list_begin(batch->pool);

    rb_cmd_list_texture_initialize(cmd, renderer->uploads.uninitialized_textures, cast(u32)renderer->uploads.uninitialized_texture_count);

    for(i64 i = 0; i < renderer->uploads.texture_copy_count; ++i){
        RN_UploadTextureCopy *copy = &renderer->uploads.texture_copies[i];
        rb_cmd_list_copy_memory_to_texture(cmd, copy->src, copy->dst, copy->desc);
    }

    for(i64 i = 0; i < renderer->uploads.memory_copy_count; ++i){
        RN_UploadMemoryCopy *copy = &renderer->uploads.memory_copies[i];
        rb_cmd_list_copy_memory(cmd, copy->src, copy->dst);
    }
    rb_cmd_list_barrier(cmd,
        RB_StageBit_Transfer,
        RB_AccessBit_TransferWrite,
        RB_StageBit_AllCommands,
        RB_AccessBit_ShaderRead | RB_AccessBit_IndexRead | RB_AccessBit_IndirectRead
    );
    rb_cmd_list_end(cmd);

    RB_TimelinePoint completion = rn_standalone_submit(renderer, cmd);
    batch->pending_completion = completion;
    renderer->uploads.current_batch = (renderer->uploads.current_batch + 1) % renderer->uploads.batch_count;

    renderer->uploads.uninitialized_texture_count = 0;
    renderer->uploads.texture_copy_count          = 0;
    renderer->uploads.memory_copy_count           = 0;
    renderer->uploads.last_submit_completion      = completion;
    return(completion);
}

internal RB_CpuGpuRange
rn_upload_reserve(RN_RenderCtx *renderer, i64 size)
{
    RN_UploadBatch *batch = rn_upload_batch_current(renderer);
    Assert(size <= batch->staging.size, "Upload of {} exceeds an upload batch, raise rn_g_upload_batch_staging_size_b", fmt_mem_size(cast(u64)size));
    if(!rb_gpu_arena_fits(&batch->staging, size)){
        rn_upload_submit(renderer);
        batch = rn_upload_batch_current(renderer);
    }
    ins_atomic_i64_add_eval(&renderer->uploads.uncommitted_staging_write_count, 1);
    RB_CpuGpuRange staging = rb_gpu_arena_push_atomic(&batch->staging, size);
    return(staging);
}

void *
rn_upload_memory_reserve(RN_RenderCtx *renderer, RB_GpuAddress dst, i64 size)
{
    void *cpu = NULL;

    MUTEX_SCOPE(renderer->uploads.pending_upload_mutex)
    {
        b32 memory_copies_full = renderer->uploads.memory_copy_count == rn_g_upload_copy_max;
        if(memory_copies_full){
            rn_upload_submit(renderer);
        }
        RB_CpuGpuRange staging = rn_upload_reserve(renderer, size);
        renderer->uploads.memory_copies[renderer->uploads.memory_copy_count++] = (RN_UploadMemoryCopy){ staging.gpu, (RB_GpuRange){ dst, size } };
        cpu = staging.cpu;
    }
    return(cpu);
}

void
rn_upload_texture_reserve(RN_RenderCtx *renderer, RB_Texture texture, RN_UploadTextureRegion *regions, i64 region_count)
{
    Assert(region_count <= rn_g_upload_copy_max, "Texture upload of {} regions exceeds rn_g_upload_copy_max", fmt_int(region_count));
    i64 total_size = 0;
    for(i64 i = 0; i < region_count; ++i){
        total_size += AlignPow2(regions[i].size, cast(i64)RB_GPU_ARENA_ALIGN);
    }

    MUTEX_SCOPE(renderer->uploads.pending_upload_mutex)
    {
        b32 texture_copies_would_overflow = renderer->uploads.texture_copy_count + region_count > rn_g_upload_copy_max;
        if(texture_copies_would_overflow){
            rn_upload_submit(renderer);
        }
        RB_CpuGpuRange staging = rn_upload_reserve(renderer, total_size);
        i64 offset = 0;
        for(i64 i = 0; i < region_count; ++i){
            RB_GpuRange src = { .gpu = staging.gpu.gpu + cast(u64)offset, .size = regions[i].size };
            renderer->uploads.texture_copies[renderer->uploads.texture_copy_count++] = (RN_UploadTextureCopy)
            {
                src, texture, regions[i].copy 
            };

            regions[i].staging = cast(u8*)staging.cpu + offset;
            offset += AlignPow2(regions[i].size, cast(i64)RB_GPU_ARENA_ALIGN);
        }
    }
}

void
rn_upload_commit(RN_RenderCtx *renderer)
{
    ins_atomic_i64_add_eval(&renderer->uploads.uncommitted_staging_write_count, -1);
}

void
rn_upload_memory(RN_RenderCtx *renderer, RB_GpuAddress dst, void *src, i64 size)
{
    void *staging = rn_upload_memory_reserve(renderer, dst, size);
    MemoryCopy(staging, src, cast(u64)size);
    rn_upload_commit(renderer);
}

RB_TimelinePoint
rn_upload_flush(RN_RenderCtx *renderer)
{
    RB_TimelinePoint completion = {0};
    MUTEX_SCOPE(renderer->uploads.pending_upload_mutex)
    {
        completion = rn_upload_submit(renderer);
    }
    return(completion);
}

void
rn_upload_flush_wait(RN_RenderCtx *renderer)
{
    RB_TimelinePoint completion = rn_upload_flush(renderer);
    b32 anything_submitted = RB_HANDLE_VALID(completion.semaphore);
    if(anything_submitted){
        rb_timeline_wait(completion);
    }
}

////////////////////////////////////////////////////////////////
/// RN_TEXTURES

internal void
rn_texture_upload(RN_RenderCtx *renderer, RB_Texture texture, RB_TextureDesc *desc, void *data)
{
    b32 is_null_texture = texture.h == renderer->null_texture.handle.h;
    if(is_null_texture){
        return;
    }
    Scratch s = scratch_begin(0, 0);

    RB_TextureFormatInfo format_info = rb_texture_format_info_from_format(desc->format_kind);
    u32 mip_count    = DOT_MAX(desc->mip_levels, 1);
    i64 region_count = cast(i64)desc->array_layers * mip_count;

    RN_UploadTextureRegion *regions = push_array(s.arena, RN_UploadTextureRegion, cast(u64)region_count);
    i64 region_index = 0;
    for(u32 slice = 0; slice < desc->array_layers; ++slice){
        for(u32 mip = 0; mip < mip_count; ++mip){
            i64 mip_w = DOT_MAX(desc->width  >> mip, 1);
            i64 mip_h = DOT_MAX(desc->height >> mip, 1);
            i64 mip_d = DOT_MAX(desc->depth  >> mip, 1);

            regions[region_index].copy = (RB_TextureCopyDesc){ .slice = slice, .mip_level = mip };
            regions[region_index].size = format_info.block_size * mip_w * mip_h * mip_d;
            region_index += 1;
        }
    }

    rn_upload_texture_reserve(renderer, texture, regions, region_count);
    u8 *src = cast(u8*)data;
    for(i64 i = 0; i < region_count; ++i){
        MemoryCopy(regions[i].staging, src, cast(u64)regions[i].size);
        src += regions[i].size;
    }
    rn_upload_commit(renderer);
    scratch_end(s);
}

RN_TextureSlot
rn_texture_slot_alloc(RN_RenderCtx *renderer, RB_Texture texture, RB_TextureDescriptorKind kind)
{
    RN_TextureSlot slot = 0;
    RN_TextureDescriptorSlots *texture_descriptor_slots = &renderer->resources.texture_descriptor_slots;
    MUTEX_SCOPE(renderer->resources.mutex)
    {

        if(texture_descriptor_slots->free_slot_count){
            texture_descriptor_slots->free_slot_count -= 1;
            slot = texture_descriptor_slots->free_slots[texture_descriptor_slots->free_slot_count];
        }else{
            Assert(texture_descriptor_slots->first_unused_slot < rn_g_texture_descriptor_max, "Out of texture descriptor slots ({})", fmt_uint(rn_g_texture_descriptor_max));
            slot = texture_descriptor_slots->first_unused_slot;
            texture_descriptor_slots->first_unused_slot += 1;
        }
    }
    RB_TextureDescriptorDesc descriptor_desc = {0};
    rb_texture_descriptor_write(texture_descriptor_slots->texture_heap, slot, texture, kind, &descriptor_desc);
    return(slot);
}

void
rn_texture_slot_free(RN_RenderCtx *renderer, RN_TextureSlot slot)
{
    Assert(slot != RN_NULL_TEXTURE_SLOT, "The null texture slot is never freed");
    MUTEX_SCOPE(renderer->resources.mutex)
    {
        RN_TextureDescriptorSlots *texture_descriptor_slots = &renderer->resources.texture_descriptor_slots;
        Assert(texture_descriptor_slots->retired_slot_count < rn_g_texture_descriptor_max, "Texture slot retire ring is full");
        i64 index = (texture_descriptor_slots->oldest_retired_slot_index + texture_descriptor_slots->retired_slot_count) % rn_g_texture_descriptor_max;
        texture_descriptor_slots->retired_slots[index] = (RN_RetiredTextureSlot){ .reusable_on_frame_completion = renderer->resources.delete_queue.recording_frame_value, .slot = slot };
        texture_descriptor_slots->retired_slot_count += 1;
    }
}

internal void
rn_texture_slots_reclaim(RN_RenderCtx *renderer, u64 last_completed_frame)
{
    RN_TextureDescriptorSlots *texture_descriptor_slots = &renderer->resources.texture_descriptor_slots;
    while(texture_descriptor_slots->retired_slot_count){
        RN_RetiredTextureSlot *retired = &texture_descriptor_slots->retired_slots[texture_descriptor_slots->oldest_retired_slot_index];
        b32 gpu_may_still_read = retired->reusable_on_frame_completion > last_completed_frame;
        if(gpu_may_still_read){
            break;
        }
        texture_descriptor_slots->free_slots[texture_descriptor_slots->free_slot_count] = retired->slot;
        texture_descriptor_slots->free_slot_count          += 1;
        texture_descriptor_slots->oldest_retired_slot_index = (texture_descriptor_slots->oldest_retired_slot_index + 1) % rn_g_texture_descriptor_max;
        texture_descriptor_slots->retired_slot_count       -= 1;
    }
}

internal RB_Texture
rn_texture_handle_create(RN_RenderCtx *renderer, RB_TextureDesc *desc, void *data, RB_TlsfAllocation *heap_allocation)
{
    SizeAlign size_align = rb_texture_size_align(renderer->device, desc);
    RB_TlsfAllocation allocation = {0};
    RB_Texture handle = {0};

    b32 success = false;
    MUTEX_SCOPE(renderer->resources.mutex)
    {
        allocation = rb_texture_heap_arena_place(&renderer->resources.texture_heap, size_align);
        handle     = rb_texture_create(desc, renderer->resources.texture_heap.heap, allocation.offset);
        success = RB_HANDLE_VALID(handle);
        if(success){
            rn_live_handles_add(&renderer->resources.live_textures, handle.h);
        }else{
            rb_texture_heap_arena_free(&renderer->resources.texture_heap, allocation);
        }
    }
    if(!success){
        return(handle);
    }
    *heap_allocation = allocation;

    MUTEX_SCOPE(renderer->uploads.pending_upload_mutex)
    {
        b32 uninitialized_textures_full = renderer->uploads.uninitialized_texture_count == rn_g_upload_init_max;
        if(uninitialized_textures_full){
            rn_upload_submit(renderer);
        }
        renderer->uploads.uninitialized_textures[renderer->uploads.uninitialized_texture_count++] = handle;
    }
    if(data){
        rn_texture_upload(renderer, handle, desc, data);
    }
    return(handle);
}

RN_Texture
rn_texture_create(RN_RenderCtx *renderer, RB_TextureDesc *desc, void *data)
{
    RB_TlsfAllocation heap_allocation = {0};
    RB_Texture handle = rn_texture_handle_create(renderer, desc, data, &heap_allocation);
    if(!RB_HANDLE_VALID(handle)){
        Assert(RB_HANDLE_VALID(renderer->null_texture.handle), "couldn't allocate texture and no null texture to fall back to");
        return(renderer->null_texture);
    }
    RN_Texture texture = {0};
    texture.handle          = handle;
    texture.slot            = rn_texture_slot_alloc(renderer, handle, RB_TextureDescriptorKind_Sampled);
    texture.heap_allocation = heap_allocation;
    return(texture);
}

RN_SamplerSlot
rn_sampler_slot_get_or_create(RN_RenderCtx *renderer, RB_SamplerDesc *desc)
{
    for(RN_SamplerSlot slot = 0; slot < renderer->sampler_descriptor_slots.used_slot_count; ++slot){
        if(rb_sampler_desc_match(&renderer->sampler_descriptor_slots.slot_descs[slot], desc)){
            return(slot);
        }
    }
    Assert(renderer->sampler_descriptor_slots.used_slot_count < rn_g_sampler_descriptor_max, "Out of sampler descriptor slots ({})", fmt_uint(rn_g_sampler_descriptor_max));
    RN_SamplerSlot slot = renderer->sampler_descriptor_slots.used_slot_count++;
    renderer->sampler_descriptor_slots.slot_descs[slot] = *desc;
    rb_sampler_descriptor_write(renderer->sampler_descriptor_slots.sampler_heap, slot, desc);
    return(slot);
}

////////////////////////////////////////////////////////////////
/// RN_PSOS

internal RB_PSOGraphicsDesc
rn_pso_graphics_resolve(RN_RenderCtx *renderer, RN_PSOGraphicsDesc *pso)
{
    RB_PSOGraphicsDesc pso_desc = {0};
    pso_desc.topology     = pso->topology;
    pso_desc.raster_state = pso->raster_state;
    for EACH_INDEX(i, RB_IMAGE_OUTPUTS_MAX){
        pso_desc.color_targets[i].format = rn_format_resolve(renderer, pso->color_targets[i].format);
        pso_desc.color_targets[i].blend  = pso->color_targets[i].blend;
    }
    pso_desc.depth_format   = rn_format_resolve(renderer, pso->depth_format);
    pso_desc.stencil_format = rn_format_resolve(renderer, pso->stencil_format);
    return(pso_desc);
}

// path:entry for each stage, the name pipelines get in tools and logs
internal String8
rn_pso_slot_name(Arena *arena, RN_PSOSlot *slot)
{
    String8 name = {0};
    if(slot->kind == RN_PSOKind_Graphics && slot->graphics.fs_path.size){
        name = str8_fmt(arena, "{}:main {}:main", fmt_str8(slot->graphics.vs_path), fmt_str8(slot->graphics.fs_path));
    }else if(slot->kind == RN_PSOKind_Graphics){
        name = str8_fmt(arena, "{}:main", fmt_str8(slot->graphics.vs_path));
    }else if(slot->kind == RN_PSOKind_Compute && slot->compute.entry.size){
        name = str8_fmt(arena, "{}:{}", fmt_str8(slot->compute.cs_path), fmt_str8(slot->compute.entry));
    }else if(slot->kind == RN_PSOKind_Compute){
        name = str8_fmt(arena, "{}:main", fmt_str8(slot->compute.cs_path));
    }
    return(name);
}

// With only_if_up_to_date, a stage whose recompile failed leaves the result empty instead of
// building from the previous SPIR-V
internal RB_PSO
rn_pso_slot_build(RN_RenderCtx *renderer, RN_PSOSlot *slot, b32 only_if_up_to_date)
{
    RB_PSO pso = {0};
    u32x3 no_threadgroup_size = {0};
    Scratch s = scratch_begin(1, &renderer->permanent_arena);
    String8 name = rn_pso_slot_name(s.arena, slot);
    if(slot->kind == RN_PSOKind_Graphics){
        RN_PSOGraphicsDesc *graphics = &slot->graphics;
        RN_ShaderDesc vs_desc = rn_shader_desc_make(renderer, RB_ShaderStageKind_Vertex, graphics->vs_path, str8(), no_threadgroup_size, graphics->optimization);
        RN_ShaderCompileResult vs = rn_shader_spirv_get_or_compile(renderer, &vs_desc);
        RN_ShaderCompileResult fs = { .up_to_date = true };
        if(graphics->fs_path.size){
            RN_ShaderDesc fs_desc = rn_shader_desc_make(renderer, RB_ShaderStageKind_Fragment, graphics->fs_path, str8(), no_threadgroup_size, graphics->optimization);
            fs = rn_shader_spirv_get_or_compile(renderer, &fs_desc);
        }
        b32 stages_up_to_date = vs.up_to_date && fs.up_to_date;
        if(stages_up_to_date || !only_if_up_to_date){
            RB_PSOGraphicsDesc pso_desc = rn_pso_graphics_resolve(renderer, graphics);
            pso_desc.vertex.code   = vs.spirv;
            pso_desc.fragment.code = fs.spirv;
            pso_desc.debug_name    = name;
            pso = rb_pso_graphics_create(renderer->device, &pso_desc);
        }
    }else if(slot->kind == RN_PSOKind_Compute){
        RN_PSOComputeDesc *compute = &slot->compute;
        RN_ShaderDesc cs_desc = rn_shader_desc_make(renderer, RB_ShaderStageKind_Compute, compute->cs_path, compute->entry, compute->threadgroup_size, compute->optimization);
        RN_ShaderCompileResult cs = rn_shader_spirv_get_or_compile(renderer, &cs_desc);
        if(cs.spirv.size && (cs.up_to_date || !only_if_up_to_date)){
            RB_PSOComputeDesc pso_desc = {
                .compute = {
                    .code             = cs.spirv,
                    .entry_point      = compute->entry,
                    .threadgroup_size = cs_desc.threadgroup_size,
                },
                .debug_name = name,
            };
            pso = rb_pso_compute_create(renderer->device, &pso_desc);
        }
    }
    scratch_end(s);
    return(pso);
}

internal void
rn_pso_slot_sources_modified_ns(RN_RenderCtx *renderer, RN_PSOSlot *slot, i64 modified_ns[2])
{
    modified_ns[0] = 0;
    modified_ns[1] = 0;
    u32x3 no_threadgroup_size = {0};
    if(slot->kind == RN_PSOKind_Graphics){
        RN_PSOGraphicsDesc *graphics = &slot->graphics;
        RN_ShaderDesc vs_desc = rn_shader_desc_make(renderer, RB_ShaderStageKind_Vertex, graphics->vs_path, str8(), no_threadgroup_size, graphics->optimization);
        modified_ns[0] = cast(i64)rn_shader_sources_modified_ns(renderer, &vs_desc);
        if(graphics->fs_path.size){
            RN_ShaderDesc fs_desc = rn_shader_desc_make(renderer, RB_ShaderStageKind_Fragment, graphics->fs_path, str8(), no_threadgroup_size, graphics->optimization);
            modified_ns[1] = cast(i64)rn_shader_sources_modified_ns(renderer, &fs_desc);
        }
    }else if(slot->kind == RN_PSOKind_Compute){
        RN_PSOComputeDesc *compute = &slot->compute;
        RN_ShaderDesc cs_desc = rn_shader_desc_make(renderer, RB_ShaderStageKind_Compute, compute->cs_path, compute->entry, compute->threadgroup_size, compute->optimization);
        modified_ns[0] = cast(i64)rn_shader_sources_modified_ns(renderer, &cs_desc);
    }
}

internal RN_PSOSlot *
rn_pso_slot_alloc(RN_RenderCtx *renderer)
{
    RN_PSOSlot *slot = SLL_STACK_POP_Z(renderer->free_pso_slots);
    if(!slot){
        slot = push_struct(renderer->permanent_arena, RN_PSOSlot);
    }
    DLL_PUSH_FRONT(renderer->live_psos_head, slot);
    return(slot);
}

internal RN_PSO
rn_pso_slot_add(RN_RenderCtx *renderer, RN_PSOSlot *slot)
{
    slot->pso = rn_pso_slot_build(renderer, slot, false);
    rn_pso_slot_sources_modified_ns(renderer, slot, slot->sources_modified_ns);
    RN_PSO handle = { .h = cast(u64)&slot->pso };
    return(handle);
}

internal RB_PSO
rn_pso_resolve(RN_PSO handle)
{
    Assert(RB_HANDLE_VALID(handle), "Resolving an empty pso");
    RB_PSO *pso = cast(RB_PSO*)handle.h;
    return(*pso);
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
    renderer->shader_reload_next_ns = now_ns + MS_TO_NS(rn_g_shader_reload_poll_ms);

    for(RN_PSOSlot *slot = renderer->live_psos_head; slot; slot = slot->next){
        i64 modified_ns[2];
        rn_pso_slot_sources_modified_ns(renderer, slot, modified_ns);
        b32 sources_unchanged = modified_ns[0] == slot->sources_modified_ns[0] && modified_ns[1] == slot->sources_modified_ns[1];
        if(sources_unchanged){
            continue;
        }

        RB_PSO rebuilt = rn_pso_slot_build(renderer, slot, true);
        rn_pso_slot_sources_modified_ns(renderer, slot, slot->sources_modified_ns);
        Scratch s = scratch_begin(1, &renderer->permanent_arena);
        String8 name = rn_pso_slot_name(s.arena, slot);
        b32 rebuild_failed = !RB_HANDLE_VALID(rebuilt);
        if(rebuild_failed){
            log_warning("Keeping pipeline {}, its shaders failed to rebuild", fmt_str8(name));
        }else{
            if(RB_HANDLE_VALID(slot->pso)){
                MUTEX_SCOPE(renderer->resources.mutex)
                {
                    rb_delete_queue_defer_pso(&renderer->resources.delete_queue, slot->pso);
                }
            }
            slot->pso = rebuilt;
            log_info("Reloaded pipeline {}", fmt_str8(name));
        }
        scratch_end(s);
    }
#else
    DOT_UNUSED(renderer);
#endif
}

RN_PSO
rn_pso_graphics_create(RN_RenderCtx *renderer, RN_PSOGraphicsDesc *pso)
{
    RN_PSOSlot *slot = rn_pso_slot_alloc(renderer);
    slot->kind             = RN_PSOKind_Graphics;
    slot->graphics         = *pso;
    slot->graphics.vs_path = str8_copy(renderer->permanent_arena, pso->vs_path);
    slot->graphics.fs_path = str8_copy(renderer->permanent_arena, pso->fs_path);
    return(rn_pso_slot_add(renderer, slot));
}

RN_PSO
rn_pso_compute_create(RN_RenderCtx *renderer, RN_PSOComputeDesc *pso)
{
    RN_PSOSlot *slot = rn_pso_slot_alloc(renderer);
    slot->kind            = RN_PSOKind_Compute;
    slot->compute         = *pso;
    slot->compute.cs_path = str8_copy(renderer->permanent_arena, pso->cs_path);
    slot->compute.entry   = str8_copy(renderer->permanent_arena, pso->entry);
    return(rn_pso_slot_add(renderer, slot));
}

internal void
rn_frame_begin(RN_RenderCtx *renderer, i32x2 swapchain_extent)
{
    DOT_PROFILE_BLOCK("Frame begin"){
    u64 last_completed_frame = rb_timeline_completed_value(renderer->frame_timeline);
    MUTEX_SCOPE(renderer->resources.mutex)
    {
        rb_delete_queue_tick(&renderer->resources.delete_queue, renderer->submitted_frame_count + 1);
        rn_texture_slots_reclaim(renderer, last_completed_frame);
    }
    rn_shader_reload_poll(renderer);

    RN_FrameSlot *frame_slot = rn_frame_slot_current(renderer);

    b32 slot_was_submitted = RB_HANDLE_VALID(frame_slot->pending_completion.semaphore);
    if(slot_was_submitted){
        rb_timeline_wait(frame_slot->pending_completion);
    }
    rn_gpu_profile_collect(renderer, frame_slot);
    rb_cmd_allocator_reset(frame_slot->frame_command_allocator);
    rb_gpu_arena_reset(&frame_slot->frame_heap);

    RB_CommandList cmd = rb_cmd_list_begin(frame_slot->frame_command_allocator);
    renderer->current_record = (RN_FrameRecordCtx){
        .cmd        = cmd,
        .frame_slot = frame_slot,
        .queue      = RB_QueueKind_General,
    };
    rb_cmd_list_descriptor_heaps_set(cmd, renderer->resources.texture_descriptor_slots.texture_heap, renderer->sampler_descriptor_slots.sampler_heap);
    rb_swapchain_extent_set(renderer->device, swapchain_extent);
    rb_swapchain_present_mode_set(renderer->device, cast(RB_PresentModeKind) rn_g_present_mode);

    RB_SwapchainFrame frame = rb_cmd_list_swapchain_frame_acquire(cmd);
    renderer->frame_render_targets.swapchain_view = frame.view;
    b32 swapchain_image_acquired = RB_HANDLE_VALID(frame.view);
    if(swapchain_image_acquired){
        renderer->current_record.gpu_profile_enabled = renderer->profile.has_queue_context[renderer->current_record.queue];
        rn_frame_targets_resize(renderer, frame.extent);
    }
    }
}

internal void
rn_frame_end(RN_RenderCtx *renderer)
{
    rn_upload_flush(renderer);
    b32 swapchain_image_acquired = RB_HANDLE_VALID(renderer->frame_render_targets.swapchain_view);
    if(swapchain_image_acquired){
        rb_cmd_list_end(renderer->current_record.cmd);
        MUTEX_SCOPE(renderer->queue_submit_mutex)
        {
            RB_TimelinePoint completion = { renderer->frame_timeline, renderer->submitted_frame_count + 1 };
            rb_submit_and_present(renderer->device,
                &(RB_SubmitDesc)
                {
                    .command_buffers = &renderer->current_record.cmd,
                    .command_buffer_count = 1,
                    .completion = completion
                });

            RN_FrameSlot *frame_slot = rn_frame_slot_current(renderer);
            frame_slot->pending_completion  = completion;
            renderer->submitted_frame_count = completion.value;
        }
    }
}

////////////////////////////////////////////////////////////////
/// RN_LIVE_RESOURCES

internal RN_LiveHandles
rn_live_handles_create(Arena *arena, i64 capacity)
{
    RN_LiveHandles list = {
        .handles  = push_array(arena, u64, cast(u64)capacity),
        .capacity = capacity,
    };
    return(list);
}

internal void
rn_live_handles_add(RN_LiveHandles *list, u64 handle)
{
    Assert(list->count < list->capacity, "Live handle list is full ({})", fmt_int(list->capacity));
    list->handles[list->count++] = handle;
}

internal void
rn_live_handles_remove(RN_LiveHandles *list, u64 handle)
{
    SWAP_REMOVE(list->handles, &list->count, &handle);
}

// The device is idle by now, so whatever is left is destroyed right away
internal void
rn_live_resources_destroy(RN_RenderCtx *renderer)
{
    for(i64 i = 0; i < renderer->resources.live_render_views.count; ++i){
        rb_render_view_destroy((RB_RenderView){ .h = renderer->resources.live_render_views.handles[i] });
    }
    for(RN_PSOSlot *slot = renderer->live_psos_head; slot; slot = slot->next){
        if(RB_HANDLE_VALID(slot->pso)){
            rb_pso_destroy(slot->pso);
        }
    }
    for(i64 i = 0; i < renderer->resources.live_textures.count; ++i){
        rb_texture_destroy((RB_Texture){ .h = renderer->resources.live_textures.handles[i] });
    }
    renderer->resources.live_render_views.count = 0;
    renderer->resources.live_textures.count     = 0;
    renderer->live_psos_head                    = NULL;
    renderer->free_pso_slots                    = NULL;
}

internal RN_ShaderDesc
rn_shader_desc_make(RN_RenderCtx *renderer, RB_ShaderStageKind stage_kind, String8 path, String8 entry_point, u32x3 threadgroup_size, RN_ShaderOptimizationLevel optimization)
{
    Assert(stage_kind < RB_ShaderStageKind_Count);
    RN_ShaderOptimizationLevel resolved_optimization = optimization;
    if(optimization == RN_ShaderOptimizationLevel_Default){
        resolved_optimization = cast(RN_ShaderOptimizationLevel)rn_g_shader_optimization_level;
    }
    u32x3 resolved_threadgroup_size = {
        .x = DOT_MAX(threadgroup_size.x, 1),
        .y = DOT_MAX(threadgroup_size.y, 1),
        .z = DOT_MAX(threadgroup_size.z, 1),
    };
    RN_ShaderDesc desc = {
        .stage_kind       = stage_kind,
        .path             = path,
        .entry_point      = entry_point,
        .threadgroup_size = resolved_threadgroup_size,
        .options          = {
            .optimization        = resolved_optimization,
            .debug_info          = cast(RN_ShaderDebugInfoLevel)rn_g_shader_debug_info_level,
            .floating_point_kind = cast(RN_ShaderFloatingPointModeKind)rn_g_shader_floating_point_mode,
            .compile_flags       = rn_g_shader_warnings_as_errors ? RN_ShaderCompileBit_WarningsAsErrors : 0,
        },
    };
    if(!renderer->has_descriptor_heap){
        desc.options.compile_flags |= RN_ShaderCompileBit_MutableDescriptorSet;
    }
    return(desc);
}

internal u64
rn_shader_sources_modified_ns(RN_RenderCtx *renderer, const RN_ShaderDesc *desc)
{
    u64 hash = rn_shader_cache_hash(desc);
    Scratch s = scratch_begin(1, &renderer->permanent_arena);
    RN_ShaderCachePaths paths = rn_shader_cache_paths_from_hash(s.arena, hash);
    u64 modified_ns = rn_shader_cache_sources_modified_ns(desc, &paths);
    scratch_end(s);
    return(modified_ns);
}

internal RN_ShaderCompileResult
rn_shader_spirv_get_or_compile(RN_RenderCtx *renderer, const RN_ShaderDesc *desc)
{
    u64 hash = rn_shader_cache_hash(desc);
    RN_ShaderCachePaths paths = rn_shader_cache_paths_from_hash(renderer->permanent_arena, hash);

    b32 need_recompile = rn_shader_cache_is_stale(desc, &paths);
    b32 compilation_success = false;
    if(need_recompile){
        log_info("Recompiling {} {}", fmt_str8(desc->path), fmt_str8(desc->entry_point));
        DOT_PROFILE_BLOCK("Shader compile"){ compilation_success = rn_shader_compile_from_path(renderer->slang, desc, &paths); }
        if(!compilation_success){
            log_warning("Failed to compile shader {} {}", fmt_str8(desc->path), fmt_str8(desc->entry_point));
        }
    }

    RN_ShaderCachedData *cached = hm_get_or_create(renderer->permanent_arena, &renderer->shader_cache, paths.spirv_path);

    b32 spirv_not_loaded    = !rn_shader_module_is_initialized(cached);
    b32 should_reload_spirv = (need_recompile && compilation_success) || spirv_not_loaded;
    if(should_reload_spirv){
        cached->compiled_path = paths.spirv_path;
        cached->path = desc->path;
        cached->byte_code = os_read_entire_file(renderer->permanent_arena, paths.spirv_path);
        if(cached->byte_code.size == 0){
            log_warning("Failed to read shader {} compilation {}", fmt_str8(desc->path), fmt_str8(paths.spirv_path));
        }
    }
    RN_ShaderCompileResult result = {
        .spirv      = cached->byte_code,
        .up_to_date = !need_recompile || compilation_success,
    };
    return(result);
}
