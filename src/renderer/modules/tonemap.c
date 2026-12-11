////////////////////////////////////////////////////////////////
/// RN_TONEMAP

internal void
rn_tonemap_init(RN_RenderCtx *renderer, RN_TonemapModule *tonemap)
{
    rn_g_tonemap_data  = push_struct(renderer->permanent_arena, RN_TonemapData);
    *rn_g_tonemap_data = (RN_TonemapData){
        .exposure = 0.2f,
    };
    RN_PSOGraphicsDesc pso = {
        .vs_path                = ShaderPathEngine("fullscreen.vert"),
        .fs_path                = ShaderPathModule("tonemap.frag"),
        .topology               = RB_PrimitiveTopologyKind_TriangleList,
        .raster_state.cull_mode = RB_CullModeKind_None,
        .color_targets          = { {.format = RN_FormatKind_SwapchainColor} },
        .debug_name             = str8("Tonemap"),
    };
    tonemap->pso = rn_pso_graphics_create(renderer, &pso);
}

internal void
rn_tonemap_shutdown(RN_RenderCtx *renderer, RN_TonemapModule *tonemap)
{
    rn_pso_destroy(renderer, tonemap->pso);
}

internal void
rn_tonemap_record(RN_FrameRecordCtx *record, RN_PassBlackboard *blackboard, void *module)
{
    RB_CommandList       cmd     = record->cmd;
    RN_TonemapModule      *tonemap = module;
    RN_FrameRenderTargets *targets = blackboard->targets;

    rb_cmd_list_barrier(cmd,
        RB_StageBit_ColorOutput, RB_AccessBit_ColorWrite,
        RB_StageBit_Fragment | RB_StageBit_ColorOutput, RB_AccessBit_ShaderRead | RB_AccessBit_ColorWrite);

    RB_RenderingDesc desc = {0};
    desc.extent = targets->extent;
    desc.color_attachments[0].view     = targets->swapchain_view;
    desc.color_attachments[0].load_op  = RB_LoadOpKind_DontCare;
    desc.color_attachments[0].store_op = RB_StoreOpKind_Store;
    rb_cmd_list_render_pass_begin(cmd, &desc, RB_RenderingBit_None);

    RB_Extent2D16 rect = { .x = 0, .y = 0, .w = cast(u16)targets->extent.x, .h = cast(u16)targets->extent.y };
    rb_cmd_list_set_viewport(cmd, (RB_Viewport){ .viewport_rect = rect, .max_depth = 1.0f });
    rb_cmd_list_set_scissor(cmd, rect);
    rb_cmd_list_set_depth_stencil_state(cmd, &(RB_DepthStencilState){0});
    rn_bind_pso(cmd, tonemap->pso);

    RN_TonemapRoot root = {
        .hdr_slot = targets->output_color_slot,
        .exposure = rn_g_tonemap_data->exposure,
        .bypass   = rn_g_tonemap_data->bypass ? 1u : 0u,
    };
    RB_GpuRange root_range = rn_frame_push(record, root);
    rb_cmd_list_draw(cmd, root_range.gpu, 3, 1, 0, 0);
    rb_cmd_list_render_pass_end(cmd);
}
