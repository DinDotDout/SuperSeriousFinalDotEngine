#ifndef RB_BACKEND_NULL_H
#define RB_BACKEND_NULL_H

DOT_DIAGNOSTIC_PUSH
#if DOT_COMPILER_CLANG || DOT_COMPILER_GCC
    DOT_DIAGNOSTIC_IGNORE("-Wunused-parameter")
#elif DOT_COMPILER_MSVC
    DOT_DIAGNOSTIC_IGNORE(4100) // unreferenced formal parameter
#endif

#define X(name, ret, params) internal ret rb_null_##name params;
RB_ProcedureXList
#undef X

internal RB_Device               rb_null_device_create(OS_NativeWindow window, const RB_DeviceDesc *desc){ return((RB_Device){0}); }
internal void                    rb_null_device_destroy(RB_Device device){}
internal RB_DeviceInfo           rb_null_device_info(RB_Device device){ return((RB_DeviceInfo){0}); }
internal void                    rb_null_debug_message_proc_set(RB_Device device, RB_DebugMessageProc *fn, void *user_data){}
internal void                    rb_null_wait_idle(RB_Device device){}
internal RB_TimestampCalibration rb_null_timestamp_calibrate(RB_Device device){ return((RB_TimestampCalibration){0}); }

internal i32x2                   rb_null_swapchain_extent_get(RB_Device device){ return((i32x2){0}); }
internal void                    rb_null_swapchain_extent_set(RB_Device device, i32x2 extent){}
internal void                    rb_null_swapchain_present_mode_set(RB_Device device, RB_PresentModeKind present_mode){}

internal RB_TimelineSemaphore    rb_null_timeline_create(RB_Device device, u64 initial_value){ return((RB_TimelineSemaphore){0}); }
internal void                    rb_null_timeline_destroy(RB_TimelineSemaphore sema){}
internal u64                     rb_null_timeline_completed_value(RB_TimelineSemaphore sema){ return(0); }
internal void                    rb_null_timeline_wait(RB_TimelinePoint point){}

internal RB_GpuHeap              rb_null_gpu_heap_create(RB_Device device, RB_MemoryKind kind, i64 bytes){ return((RB_GpuHeap){0}); }
internal void                    rb_null_gpu_heap_destroy(RB_GpuHeap heap){}
internal RB_GpuAddress           rb_null_gpu_heap_address(RB_GpuHeap heap){ return(0); }
internal void*                   rb_null_gpu_heap_cpu_address(RB_GpuHeap heap){ return(NULL); }
internal void                    rb_null_gpu_heap_write(RB_GpuHeap heap, i64 offset, void *data, i64 size){}

internal void                    rb_null_texture_descriptor_write(RB_GpuHeap heap, u32 index, RB_Texture texture, RB_TextureDescriptorKind kind, RB_TextureDescriptorDesc *desc){}
internal void                    rb_null_sampler_descriptor_write(RB_GpuHeap heap, u32 index, RB_SamplerDesc *desc){}

internal RB_TextureHeap          rb_null_texture_heap_create(RB_Device device, i64 bytes){ return((RB_TextureHeap){0}); }
internal void                    rb_null_texture_heap_destroy(RB_TextureHeap heap){}
internal b32                     rb_null_texture_format_supported(RB_Device device, RB_FormatKind format_kind, RB_TextureUsageFlags usage){ return(false); }
internal SizeAlign               rb_null_texture_size_align(RB_Device device, RB_TextureDesc *desc){ return((SizeAlign){0}); }
internal RB_Texture              rb_null_texture_create(RB_TextureDesc *desc, RB_TextureHeap heap, i64 offset){ return((RB_Texture){0}); }
internal void                    rb_null_texture_destroy(RB_Texture texture_handle){}
internal RB_RenderView           rb_null_render_view_create(RB_Texture texture, RB_RenderViewDesc desc){ return((RB_RenderView){0}); }
internal void                    rb_null_render_view_destroy(RB_RenderView view){}

internal RB_PSO                  rb_null_pso_graphics_create(RB_Device device, String8 vs_spirv, String8 fs_spirv, RB_PSOGraphicsDesc *desc){ return((RB_PSO){0}); }
internal RB_PSO                  rb_null_pso_mesh_create(RB_Device device, String8 ts_spirv, String8 ms_spirv, String8 fs_spirv, RB_PSOGraphicsDesc *desc){ return((RB_PSO){0}); }
internal RB_PSO                  rb_null_pso_compute_create(RB_Device device, String8 cs_spirv){ return((RB_PSO){0}); }
internal void                    rb_null_pso_destroy(RB_PSO pso){}

internal RB_CommandAllocator     rb_null_cmd_allocator_create(RB_Device device, u32 queue){ return((RB_CommandAllocator){0}); }
internal void                    rb_null_cmd_allocator_destroy(RB_CommandAllocator pool){}
internal void                    rb_null_cmd_allocator_reset(RB_CommandAllocator pool){}
internal void                    rb_null_cmd_allocator_read_timestamps(RB_CommandAllocator pool){}
internal RB_CommandList          rb_null_cmd_list_begin(RB_CommandAllocator pool){ return((RB_CommandList){0}); }
internal void                    rb_null_cmd_list_end(RB_CommandList cmd){}

internal RB_SwapchainFrame       rb_null_cmd_list_swapchain_frame_acquire(RB_CommandList cmd){ return((RB_SwapchainFrame){0}); }
internal void                    rb_null_cmd_list_texture_initialize(RB_CommandList cmd, RB_Texture *textures, u32 texture_count){}
internal void                    rb_null_cmd_list_descriptor_heaps_set(RB_CommandList cmd, RB_GpuHeap texture_heap, RB_GpuHeap sampler_heap){}
internal void                    rb_null_cmd_list_pso_bind(RB_CommandList cmd, RB_PSO pso){}

internal void                    rb_null_cmd_list_barrier(RB_CommandList cmd, RB_StageFlags before_stage, RB_AccessFlags before_access, RB_StageFlags after_stage, RB_AccessFlags after_access){}
internal void                    rb_null_cmd_list_copy_memory(RB_CommandList cmd, RB_GpuRange src, RB_GpuRange dst){}
internal void                    rb_null_cmd_list_copy_memory_to_texture(RB_CommandList cmd, RB_GpuRange src, RB_Texture dst, RB_TextureCopyDesc copy){}
internal void                    rb_null_cmd_list_copy_texture_to_memory(RB_CommandList cmd, RB_Texture src, RB_GpuRange dst, RB_TextureCopyDesc copy){}

internal void                    rb_null_cmd_list_write_timestamp(RB_CommandList cmd, u64 *dst, RB_StageFlags stage){}
internal void                    rb_null_cmd_list_debug_label_begin(RB_CommandList cmd, String8 name){}
internal void                    rb_null_cmd_list_debug_label_end(RB_CommandList cmd){}

internal void                    rb_null_cmd_list_render_pass_begin(RB_CommandList cmd, RB_RenderingDesc *desc, RB_RenderingFlags flags){}
internal void                    rb_null_cmd_list_render_pass_end(RB_CommandList cmd){}
internal void                    rb_null_cmd_list_set_viewport(RB_CommandList cmd, RB_Viewport viewport){}
internal void                    rb_null_cmd_list_set_scissor(RB_CommandList cmd, RB_Extent2D16 scissor){}
internal void                    rb_null_cmd_list_set_depth_stencil_state(RB_CommandList cmd, RB_DepthStencilState *state){}

internal void                    rb_null_cmd_list_draw(RB_CommandList cmd, RB_GpuAddress root, u32 vertex_count, u32 instance_count, u32 first_vertex, u32 first_instance){}
internal void                    rb_null_cmd_list_draw_indexed(RB_CommandList cmd, RB_GpuAddress root, RB_GpuRange indices, RB_IndexKind index_kind, u32 index_count, u32 instance_count, u32 first_index, i32 vertex_offset, u32 first_instance){}
internal void                    rb_null_cmd_list_draw_indirect(RB_CommandList cmd, RB_GpuAddress root, RB_GpuRange args, u32 draw_count, u32 stride){}
internal void                    rb_null_cmd_list_draw_indexed_indirect(RB_CommandList cmd, RB_GpuAddress root, RB_GpuRange indices, RB_IndexKind index_kind, RB_GpuRange args, u32 draw_count, u32 stride){}
internal void                    rb_null_cmd_list_draw_meshlets(RB_CommandList cmd, RB_GpuAddress root, u32 group_x, u32 group_y, u32 group_z){}
internal void                    rb_null_cmd_list_draw_meshlets_indirect(RB_CommandList cmd, RB_GpuAddress root, RB_GpuRange args, u32 draw_count, u32 stride){}

internal void                    rb_null_cmd_list_dispatch(RB_CommandList cmd, RB_GpuAddress root, u32 group_x, u32 group_y, u32 group_z){}
internal void                    rb_null_cmd_list_dispatch_indirect(RB_CommandList cmd, RB_GpuAddress root, RB_GpuRange args){}

internal void                    rb_null_submit(RB_Device device, RB_SubmitDesc *desc){}
internal void                    rb_null_submit_and_present(RB_Device device, RB_SubmitDesc *desc){}

DOT_DIAGNOSTIC_POP
#endif // !RB_BACKEND_NULL_H
