////////////////////////////////////////////////////////////////
/// RN_OPAQUE

internal void
rn_opaque_init(RN_RenderCtx *renderer, RN_OpaqueModule *opaque)
{
    RN_PSOGraphicsDesc pso = {
        .vs_path                = ShaderPathModule("model.vert"),
        .fs_path                = ShaderPathModule("model.frag"),
        .topology               = RB_PrimitiveTopologyKind_TriangleList,
        .raster_state.cull_mode = RB_CullModeKind_Back,
        .color_targets          = { {.format = RN_FormatKind_OutputColor} },
        .depth_format           = RN_FormatKind_DepthStencil,
        .debug_name             = str8("Model"),
    };
    opaque->pso = rn_pso_graphics_create(renderer, &pso);
}

internal void
rn_opaque_shutdown(RN_RenderCtx *renderer, RN_OpaqueModule *opaque)
{
    rn_pso_destroy(renderer, opaque->pso);
}

internal void
rn_opaque_record(RN_FrameRecordCtx *record, RN_PassBlackboard *blackboard, void *module)
{
    RB_CommandList       cmd     = record->cmd;
    RN_OpaqueModule       *opaque  = module;
    RN_FrameRenderTargets *targets = blackboard->targets;

    RB_GpuAddress shadow_map_sampling = blackboard->shadow_map_sampling;
    if(!shadow_map_sampling){
        RN_ShadowMapSampling no_shadow = {0};
        RB_GpuRange no_shadow_range = rn_frame_push(record, no_shadow);
        shadow_map_sampling = no_shadow_range.gpu;
    }

    RB_RenderingDesc desc = {
        .extent = targets->extent,
        .color_attachments = {
            {
                .view        = targets->output_color_view,
                .load_op     = RB_LoadOpKind_Clear,
                .store_op    = RB_StoreOpKind_Store,
                .clear_color = v4(0.0f, 0.0f, 0.0f, 1.0f),
            }
        },
        .depth_attachment = {
            .view        = targets->depth_view,
            .load_op     = RB_LoadOpKind_Clear,
            .store_op    = RB_StoreOpKind_Store,
            .clear_value = 1.0f,
        },
    };

    // Orders this pass after the previous frame's use of the shared color and depth targets
    rb_cmd_list_barrier(cmd,
        RB_StageBit_ColorOutput | RB_StageBit_DepthStencilTests | RB_StageBit_Fragment,
        RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilWrite,
        RB_StageBit_ColorOutput | RB_StageBit_DepthStencilTests,
        RB_AccessBit_ColorRead | RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilRead | RB_AccessBit_DepthStencilWrite);

    rb_cmd_list_render_pass_begin(cmd, &desc, RB_RenderingBit_None);
    rb_cmd_list_set_depth_stencil_state(cmd,
        &(RB_DepthStencilState){
            .depth_enable       = true,
            .depth_write_enable = true,
            .depth_comparison   = RB_CompareOpKind_Less,
        }
    );

    RB_Extent2D16 rect = { .x = 0, .y = 0, .w = cast(u16)targets->extent.x, .h = cast(u16)targets->extent.y };
    rb_cmd_list_set_viewport(cmd, (RB_Viewport){ .viewport_rect = rect, .max_depth = 1.0f });
    rb_cmd_list_set_scissor(cmd, rect);
    rn_bind_pso(cmd, opaque->pso);

    RB_GpuRange sun_range = rn_frame_push(record, blackboard->sun);
    for(i64 i = 0; i < blackboard->mesh_draw_count; ++i){
        RN_MeshDraw *draw = &blackboard->mesh_draws[i];

        RN_ModelRoot root = {0};
        root.world_from_model    = draw->world_from_model;
        root.clip_from_model     = f32x4x4_mul(blackboard->view.clip_from_world, draw->world_from_model);
        root.positions           = draw->positions;
        root.normals             = draw->normals;
        root.texcoords           = draw->texcoords;
        root.material            = draw->material;
        root.sun_data            = sun_range.gpu;
        root.shadow_map_sampling = shadow_map_sampling;
        RB_GpuRange root_range = rn_frame_push(record, root);
        RB_GpuRange indices    = { .gpu = draw->indices, .size = cast(i64)(draw->index_count * sizeof(u32)) };
        rb_cmd_list_draw_indexed(cmd, root_range.gpu, indices, RB_IndexKind_U32, draw->index_count, 1, 0, 0, 0);
    }

    rb_cmd_list_render_pass_end(cmd);
}
