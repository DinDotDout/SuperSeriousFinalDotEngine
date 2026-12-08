#define RB_HANDLE_PACK(T, kind, ptr) (T){ .h = rb_handle_tag((kind), (ptr)) }
#define RB_HANDLE_UNPACK(T, handle)  ((T)RB_HANDLE_PTR(handle))
#define RB_HANDLE_KIND(handle)       ((RB_BackendKind)((handle).h & RB_HANDLE_TAG_MASK))

#if DOT_ENABLED(RB_BACKEND_SINGLE) && DOT_ENABLED(RB_BACKEND_VK)
#   define RB_SINGLE_DEVICE_KIND RB_BackendKind_Vk
#elif DOT_ENABLED(RB_BACKEND_SINGLE) && DOT_ENABLED(RB_BACKEND_DX12)
#   define RB_SINGLE_DEVICE_KIND RB_BackendKind_Dx12
#endif

global read_only RB_Procedures rb_procedures[RB_BackendKind_Count] = {
#if !DOT_ENABLED(RB_BACKEND_SINGLE)
    [RB_BackendKind_Null] = {
#   define X(name, ret, params) .name = rb_null_##name,
        RB_ProcedureXList
#   undef X
    },
#endif
#if DOT_ENABLED(RB_BACKEND_VK)
    [RB_BackendKind_Vk] = {
#   define X(name, ret, params) .name = rb_vk_##name,
        RB_ProcedureXList
#   undef X
    },
#endif
#if DOT_ENABLED(RB_BACKEND_DX12)
    [RB_BackendKind_Dx12] = {
#   define X(name, ret, params) .name = rb_dx12_##name,
        RB_ProcedureXList
#   undef X
    },
#endif
};

////////////////////////////////////////////////////////////////
/// RB_HANDLE_FUNCTIONS

internal u64
rb_handle_tag(RB_BackendKind kind, void *ptr)
{
    u64 address = cast(u64)ptr;
    b32 has_free_tag_bits = (address & RB_HANDLE_TAG_MASK) == 0;
    Assert(has_free_tag_bits, "Backend object {} is not {} byte aligned, its handle can't hold the backend kind", fmt_ptr(ptr), fmt_int(RB_HANDLE_TAG_MASK + 1));
    u64 res = address | cast(u64)kind;
    return(res);
}

internal void
rb_debug_message_default(RB_DebugMessage *msg, void *user_data)
{
    DOT_UNUSED(user_data);
    if(msg->severity < RB_DebugSeverity_Warning){
        return;
    }

    Scratch s = scratch_begin(0,0);
    String8 mssg = str8_fmt(s.arena, "MessageID: {} {}\nMessage: {}\n\n", fmt_str8(msg->id_name), fmt_int(msg->id), fmt_str8(msg->text));

    partial_switch_begin(msg->severity){
    case RB_DebugSeverity_Error:{
        // Validation errors are our bug, so panic. Loader/general ones are environmental: log and go on.
        if(msg->categories & RB_DebugCategoryBit_Validation){
            FatalError("{}", fmt_str8(mssg));
        }else{
			log_warning("{}", fmt_str8(mssg));
			log_stacktrace();
		}
    }break;
    case RB_DebugSeverity_Warning:{
        log_warning("{}", fmt_str8(mssg));
    }break;
    default: break;
    }partial_switch_end;

    scratch_end(s);
}

////////////////////////////////////////////////////////////////
/// RB_DEVICE_FUNCTIONS

internal RB_Device
rb_device_create(RB_BackendKind kind, OS_NativeWindow window, RB_DeviceDesc const *desc)
{
    Assert(window.kind < OS_WindowSystemKind_Count);
    Assert(kind == RB_BackendKind_Null || os_window_system_is_native(window.kind), "Window system {} is not native to this OS", fmt_str8(os_window_system_name(window.kind)));
#if DOT_ENABLED(RB_BACKEND_SINGLE)
    Assert(kind == RB_SINGLE_DEVICE_KIND, "RB_BACKEND_SINGLE build can't create a device of kind {}", fmt_int(kind));
#endif

    RB_Device device = {0};
    partial_switch_begin(kind){
#if !DOT_ENABLED(RB_BACKEND_SINGLE)
    case RB_BackendKind_Null: device = rb_null_device_create(window, desc); break;
#endif
#if DOT_ENABLED(RB_BACKEND_VK)
    case RB_BackendKind_Vk:   device = rb_vk_device_create(window, desc);   break;
#endif
#if DOT_ENABLED(RB_BACKEND_DX12)
    case RB_BackendKind_Dx12: device = rb_dx12_device_create(window, desc); break;
#endif
    default: FatalError("Device kind {} is not compiled in (see RB_BACKEND_*)", fmt_int(kind)); break;
    }partial_switch_end;
    return(device);
}

internal RB_TextureFormatInfo
rb_texture_format_info_from_format(RB_FormatKind fmt)
{
    RB_TextureFormatInfo info = {0};
    switch(fmt){
    case RB_FormatKind_None:
        return info;

    // 1 byte/texel
    case RB_FormatKind_R8_Unorm:
    case RB_FormatKind_R8_Uint:
        info.block_size    = 1;
        info.channel_count = 1;
    break;
    case RB_FormatKind_R8_Srgb:
        info.block_size    = 1;
        info.channel_count = 1;
        info.format_flags |= RB_TextureFormatBit_Srgb;
    break;
    case RB_FormatKind_S8_Uint:
        info.block_size    = 1;
        info.channel_count = 1;
        info.format_flags |= RB_TextureFormatBit_Stencil;
    break;

    // 2 bytes/texel
    case RB_FormatKind_R16_Unorm:
    case RB_FormatKind_R16_Uint:
    case RB_FormatKind_R16_Float:
        info.block_size    = 2;
        info.channel_count = 1;
    break;
    case RB_FormatKind_Rg8_Unorm:
    case RB_FormatKind_Rg8_Uint:
        info.block_size    = 2;
        info.channel_count = 2;
    break;
    case RB_FormatKind_R5g6b5_Unorm:
        info.block_size    = 2;
        info.channel_count = 3;
    break;
    case RB_FormatKind_Rgba4_Unorm:
    case RB_FormatKind_R5g5b5a1_Unorm:
        info.block_size    = 2;
        info.channel_count = 4;
    break;
    case RB_FormatKind_Rg8_Srgb:
        info.block_size    = 2;
        info.channel_count = 2;
        info.format_flags |= RB_TextureFormatBit_Srgb;
    break;
    case RB_FormatKind_D16_Unorm:
        info.block_size    = 2;
        info.channel_count = 1;
        info.format_flags |= RB_TextureFormatBit_Depth;
    break;

    // 4 bytes/texel
    case RB_FormatKind_R32_Uint:
    case RB_FormatKind_R32_Float:
        info.block_size    = 4;
        info.channel_count = 1;
    break;
    case RB_FormatKind_Rg16_Unorm:
    case RB_FormatKind_Rg16_Uint:
    case RB_FormatKind_Rg16_Float:
        info.block_size    = 4;
        info.channel_count = 2;
    break;
    case RB_FormatKind_Rg11b10_Float:
        info.block_size    = 4;
        info.channel_count = 3;
    break;
    case RB_FormatKind_Rgba8_Unorm:
    case RB_FormatKind_Rgba8_Uint:
    case RB_FormatKind_Bgra8_Unorm:
    case RB_FormatKind_Bgra8_Uint:
    case RB_FormatKind_Rgb10a2_Unorm:
        info.block_size    = 4;
        info.channel_count = 4;
    break;
    case RB_FormatKind_Rgba8_Srgb:
    case RB_FormatKind_Bgra8_Srgb:
        info.block_size    = 4;
        info.channel_count = 4;
        info.format_flags |= RB_TextureFormatBit_Srgb;
    break;
    case RB_FormatKind_D32_Float:
        info.block_size    = 4;
        info.channel_count = 1;
        info.format_flags |= RB_TextureFormatBit_Depth;
    break;
    case RB_FormatKind_D24_Unorm_S8_Uint:
        info.block_size    = 4;
        info.channel_count = 2;
        info.format_flags |= RB_TextureFormatBit_Depth | RB_TextureFormatBit_Stencil;
    break;

    // Depth + stencil, 32F + 8 stencil
    case RB_FormatKind_D32_Float_S8_Uint:
        info.block_size    = 5;
        info.channel_count = 2;
        info.format_flags |= RB_TextureFormatBit_Depth | RB_TextureFormatBit_Stencil;
    break;

    // 8 bytes/texel
    case RB_FormatKind_Rg32_Uint:
    case RB_FormatKind_Rg32_Float:
        info.block_size    = 8;
        info.channel_count = 2;
    break;
    case RB_FormatKind_Rgba16_Unorm:
    case RB_FormatKind_Rgba16_Uint:
    case RB_FormatKind_Rgba16_Float:
        info.block_size    = 8;
        info.channel_count = 4;
    break;

    // 12 bytes/texel
    case RB_FormatKind_Rgb32_Uint:
    case RB_FormatKind_Rgb32_Float:
        info.block_size    = 12;
        info.channel_count = 3;
    break;

    // 16 bytes/texel
    case RB_FormatKind_Rgba32_Uint:
    case RB_FormatKind_Rgba32_Float:
        info.block_size    = 16;
        info.channel_count = 4;
    break;

    // Compressed, 16 bytes per 4x4 block
    case RB_FormatKind_Eac_Rg:
    case RB_FormatKind_Bc5_Rg:
        info.block_size    = 16;
        info.channel_count = 2;
        info.format_flags |= RB_TextureFormatBit_Compressed;
    break;
    case RB_FormatKind_Bc6h_UFloat:
    case RB_FormatKind_Bc6h_SFloat:
        info.block_size    = 16;
        info.channel_count = 3;
        info.format_flags |= RB_TextureFormatBit_Compressed;
    break;
    case RB_FormatKind_Astc_4X4_Unorm:
    case RB_FormatKind_Bc3_Unorm:
    case RB_FormatKind_Bc7_Unorm:
        info.block_size    = 16;
        info.channel_count = 4;
        info.format_flags |= RB_TextureFormatBit_Compressed;
    break;
    case RB_FormatKind_Astc_4X4_Srgb:
    case RB_FormatKind_Bc3_Srgb:
    case RB_FormatKind_Bc7_Srgb:
        info.block_size    = 16;
        info.channel_count = 4;
        info.format_flags |= RB_TextureFormatBit_Compressed | RB_TextureFormatBit_Srgb;
    break;
    }
    return info;
}

// Uncompressed color formats only. 3 channels map to the 4 channel format, loaders pad rgb to rgba
internal RB_FormatKind
rb_texture_format_from_info(RB_TextureFormatInfo info)
{
    if(info.channel_count == 0 || DOT_BITS_ANY(info.format_flags, RB_TextureFormatBit_Compressed | RB_TextureFormatBit_Depth | RB_TextureFormatBit_Stencil)){
        return RB_FormatKind_None;
    }
    b32 srgb         = DOT_BITS_MATCH(info.format_flags, RB_TextureFormatBit_Srgb);
    u8  channel_size = info.block_size / info.channel_count;
    if(channel_size == 4){
        switch(info.channel_count){
        case 1: return RB_FormatKind_R32_Float;
        case 2: return RB_FormatKind_Rg32_Float;
        case 3: return RB_FormatKind_Rgba32_Float;
        case 4: return RB_FormatKind_Rgba32_Float;
        }
    }else if(channel_size == 2){
        switch(info.channel_count){
        case 1: return RB_FormatKind_R16_Float;
        case 2: return RB_FormatKind_Rg16_Float;
        case 3: return RB_FormatKind_Rgba16_Float;
        case 4: return RB_FormatKind_Rgba16_Float;
        }
    }else if(channel_size == 1){
        switch(info.channel_count){
        case 1: return srgb ? RB_FormatKind_R8_Srgb    : RB_FormatKind_R8_Unorm;
        case 2: return srgb ? RB_FormatKind_Rg8_Srgb   : RB_FormatKind_Rg8_Unorm;
        case 4: return srgb ? RB_FormatKind_Rgba8_Srgb : RB_FormatKind_Rgba8_Unorm;
        }
    }
    return RB_FormatKind_None;
}

////////////////////////////////////////////////////////////////
/// RB_PROCEDURE_TRAMPOLINES

internal void
rb_device_destroy(RB_Device device)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    rb_procedures[backend_kind].device_destroy(device);
}

internal RB_DeviceInfo
rb_device_info(RB_Device device)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    return(rb_procedures[backend_kind].device_info(device));
}

internal void
rb_debug_message_proc_set(RB_Device device, RB_DebugMessageProc *fn, void *user_data)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    rb_procedures[backend_kind].debug_message_proc_set(device, fn, user_data);
}

internal i32x2
rb_swapchain_extent(RB_Device device)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    return(rb_procedures[backend_kind].swapchain_extent(device));
}

internal void
rb_swapchain_extent_set(RB_Device device, i32x2 extent)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    rb_procedures[backend_kind].swapchain_extent_set(device, extent);
}

internal void
rb_swapchain_present_mode_set(RB_Device device, RB_PresentModeKind present_mode)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    rb_procedures[backend_kind].swapchain_present_mode_set(device, present_mode);
}

internal void
rb_wait_idle(RB_Device device)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    rb_procedures[backend_kind].wait_idle(device);
}

internal RB_TimelineSemaphore
rb_timeline_create(RB_Device device, u64 initial_value)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    return(rb_procedures[backend_kind].timeline_create(device, initial_value));
}

internal void
rb_timeline_destroy(RB_TimelineSemaphore sema)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(sema);
    rb_procedures[backend_kind].timeline_destroy(sema);
}

internal u64
rb_timeline_completed_value(RB_TimelineSemaphore sema)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(sema);
    return(rb_procedures[backend_kind].timeline_completed_value(sema));
}

internal void
rb_timeline_wait(RB_TimelinePoint point)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(point.semaphore);
    rb_procedures[backend_kind].timeline_wait(point);
}

internal RB_TimestampCalibration
rb_timestamp_calibrate(RB_Device device)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    return(rb_procedures[backend_kind].timestamp_calibrate(device));
}

internal RB_CommandPool
rb_command_pool_create(RB_Device device)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    return(rb_procedures[backend_kind].command_pool_create(device));
}

internal void
rb_command_pool_destroy(RB_CommandPool pool)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(pool);
    rb_procedures[backend_kind].command_pool_destroy(pool);
}

internal void
rb_command_pool_reset(RB_CommandPool pool)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(pool);
    rb_procedures[backend_kind].command_pool_reset(pool);
}

internal RB_CommandBuffer
rb_commands_begin(RB_CommandPool pool)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(pool);
    return(rb_procedures[backend_kind].commands_begin(pool));
}

internal RB_GpuHeap
rb_gpu_heap_create(RB_Device device, RB_MemoryKind kind, i64 bytes)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    return(rb_procedures[backend_kind].gpu_heap_create(device, kind, bytes));
}

internal void
rb_gpu_heap_destroy(RB_GpuHeap heap)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(heap);
    rb_procedures[backend_kind].gpu_heap_destroy(heap);
}

internal RB_GpuAddress
rb_gpu_heap_address(RB_GpuHeap heap)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(heap);
    return(rb_procedures[backend_kind].gpu_heap_address(heap));
}

internal void*
rb_gpu_heap_cpu_address(RB_GpuHeap heap)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(heap);
    return(rb_procedures[backend_kind].gpu_heap_cpu_address(heap));
}

internal void
rb_gpu_heap_write(RB_GpuHeap heap, i64 offset, void *data, i64 size)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(heap);
    rb_procedures[backend_kind].gpu_heap_write(heap, offset, data, size);
}

internal void
rb_texture_descriptor_write(RB_GpuHeap heap, u32 index, RB_Texture texture, RB_TextureDescriptorKind kind)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(heap);
    rb_procedures[backend_kind].texture_descriptor_write(heap, index, texture, kind);
}

internal void
rb_sampler_descriptor_write(RB_GpuHeap heap, u32 index, RB_SamplerDesc *desc)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(heap);
    rb_procedures[backend_kind].sampler_descriptor_write(heap, index, desc);
}

internal RB_TextureHeap
rb_texture_heap_create(RB_Device device, i64 bytes)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    return(rb_procedures[backend_kind].texture_heap_create(device, bytes));
}

internal void
rb_texture_heap_destroy(RB_TextureHeap heap)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(heap);
    rb_procedures[backend_kind].texture_heap_destroy(heap);
}

internal RB_Texture
rb_texture_create(RB_TextureDesc *desc, RB_TextureHeap heap, i64 offset)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(heap);
    return(rb_procedures[backend_kind].texture_create(desc, heap, offset));
}

internal void
rb_texture_initialize(RB_CommandBuffer cmd, RB_Texture *textures, u32 texture_count)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].texture_initialize(cmd, textures, texture_count);
}

internal void
rb_texture_destroy(RB_Texture texture_handle)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(texture_handle);
    rb_procedures[backend_kind].texture_destroy(texture_handle);
}

internal SizeAlign
rb_texture_size_align(RB_Device device, RB_TextureDesc *desc)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    return(rb_procedures[backend_kind].texture_size_align(device, desc));
}

internal RB_RenderView
rb_render_view_create(RB_Texture texture, RB_RenderViewDesc desc)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(texture);
    return(rb_procedures[backend_kind].render_view_create(texture, desc));
}

internal void
rb_render_view_destroy(RB_RenderView view)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(view);
    rb_procedures[backend_kind].render_view_destroy(view);
}

internal RB_PSO
rb_pso_graphics_create(RB_Device device, String8 vs_spirv, String8 fs_spirv, RB_PSOGraphicsDesc *desc)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    return(rb_procedures[backend_kind].pso_graphics_create(device, vs_spirv, fs_spirv, desc));
}

internal RB_PSO
rb_pso_mesh_create(RB_Device device, String8 ts_spirv, String8 ms_spirv, String8 fs_spirv, RB_PSOGraphicsDesc *desc)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    return(rb_procedures[backend_kind].pso_mesh_create(device, ts_spirv, ms_spirv, fs_spirv, desc));
}

internal RB_PSO
rb_pso_compute_create(RB_Device device, String8 cs_spirv)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    return(rb_procedures[backend_kind].pso_compute_create(device, cs_spirv));
}

internal void
rb_pso_destroy(RB_PSO pso)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(pso);
    rb_procedures[backend_kind].pso_destroy(pso);
}

internal RB_SwapchainFrame
rb_swapchain_frame_acquire(RB_CommandBuffer cmd)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    return(rb_procedures[backend_kind].swapchain_frame_acquire(cmd));
}

internal void
rb_barrier(RB_CommandBuffer cmd, RB_StageFlags before_stage, RB_AccessFlags before_access, RB_StageFlags after_stage, RB_AccessFlags after_access)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].barrier(cmd, before_stage, before_access, after_stage, after_access);
}

internal void
rb_copy_memory(RB_CommandBuffer cmd, RB_GpuRange src, RB_GpuRange dst)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].copy_memory(cmd, src, dst);
}

internal void
rb_copy_memory_to_texture(RB_CommandBuffer cmd, RB_GpuRange src, RB_Texture dst, RB_TextureCopyDesc copy)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].copy_memory_to_texture(cmd, src, dst, copy);
}

internal void
rb_copy_texture_to_memory(RB_CommandBuffer cmd, RB_Texture src, RB_GpuRange dst, RB_TextureCopyDesc copy)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].copy_texture_to_memory(cmd, src, dst, copy);
}

internal void
rb_write_timestamp(RB_CommandBuffer cmd, RB_GpuAddress dst, RB_StageFlags stage)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].write_timestamp(cmd, dst, stage);
}

internal void
rb_debug_label_begin(RB_CommandBuffer cmd, String8 name)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].debug_label_begin(cmd, name);
}

internal void
rb_debug_label_end(RB_CommandBuffer cmd)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].debug_label_end(cmd);
}

internal void
rb_descriptor_heaps_set(RB_CommandBuffer cmd, RB_GpuHeap texture_heap, RB_GpuHeap sampler_heap)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].descriptor_heaps_set(cmd, texture_heap, sampler_heap);
}

internal void
rb_render_pass_begin(RB_CommandBuffer cmd, RB_RenderingDesc *desc, RB_RenderingFlags flags)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].render_pass_begin(cmd, desc, flags);
}

internal void
rb_render_pass_end(RB_CommandBuffer cmd)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].render_pass_end(cmd);
}

internal void
rb_set_viewport(RB_CommandBuffer cmd, RB_Viewport viewport)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].set_viewport(cmd, viewport);
}

internal void
rb_set_scissor(RB_CommandBuffer cmd, RB_Extent2D16 scissor)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].set_scissor(cmd, scissor);
}

internal void
rb_set_depth_stencil_state(RB_CommandBuffer cmd, RB_DepthStencilState *state)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].set_depth_stencil_state(cmd, state);
}

internal void
rb_pso_bind(RB_CommandBuffer cmd, RB_PSO pso)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].pso_bind(cmd, pso);
}

internal void
rb_draw(RB_CommandBuffer cmd, RB_GpuAddress root, u32 vertex_count, u32 instance_count, u32 first_vertex, u32 first_instance)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].draw(cmd, root, vertex_count, instance_count, first_vertex, first_instance);
}

internal void
rb_draw_indexed(RB_CommandBuffer cmd, RB_GpuAddress root, RB_GpuRange indices, RB_IndexKind index_kind, u32 index_count, u32 instance_count, u32 first_index, i32 vertex_offset, u32 first_instance)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].draw_indexed(cmd, root, indices, index_kind, index_count, instance_count, first_index, vertex_offset, first_instance);
}

internal void
rb_draw_indirect(RB_CommandBuffer cmd, RB_GpuAddress root, RB_GpuRange args, u32 draw_count, u32 stride)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].draw_indirect(cmd, root, args, draw_count, stride);
}

internal void
rb_draw_indexed_indirect(RB_CommandBuffer cmd, RB_GpuAddress root, RB_GpuRange indices, RB_IndexKind index_kind, RB_GpuRange args, u32 draw_count, u32 stride)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].draw_indexed_indirect(cmd, root, indices, index_kind, args, draw_count, stride);
}

internal void
rb_draw_meshlets(RB_CommandBuffer cmd, RB_GpuAddress root, u32 group_x, u32 group_y, u32 group_z)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].draw_meshlets(cmd, root, group_x, group_y, group_z);
}

internal void
rb_draw_meshlets_indirect(RB_CommandBuffer cmd, RB_GpuAddress root, RB_GpuRange args, u32 draw_count, u32 stride)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].draw_meshlets_indirect(cmd, root, args, draw_count, stride);
}

internal void
rb_dispatch(RB_CommandBuffer cmd, RB_GpuAddress root, u32 group_x, u32 group_y, u32 group_z)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].dispatch(cmd, root, group_x, group_y, group_z);
}

internal void
rb_dispatch_indirect(RB_CommandBuffer cmd, RB_GpuAddress root, RB_GpuRange args)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(cmd);
    rb_procedures[backend_kind].dispatch_indirect(cmd, root, args);
}

internal void
rb_submit(RB_Device device, RB_SubmitDesc *desc)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    rb_procedures[backend_kind].submit(device, desc);
}

internal void
rb_submit_and_present(RB_Device device, RB_SubmitDesc *desc)
{
    RB_BackendKind backend_kind = RB_HANDLE_KIND(device);
    rb_procedures[backend_kind].submit_and_present(device, desc);
}
