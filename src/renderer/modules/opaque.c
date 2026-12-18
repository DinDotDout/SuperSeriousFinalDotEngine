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
    };
    opaque->pso = rn_pso_graphics_create(renderer, &pso);
}

internal void
rn_opaque_shutdown(RN_RenderCtx *renderer, RN_OpaqueModule *opaque)
{
    rn_pso_destroy(renderer, opaque->pso);
}

internal void
rn_opaque_setup(RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module)
{
    RN_RenderGraphPass *pass = rn_render_graph_pass_add(graph, str8("Opaque"), RN_RenderGraphPassKind_Raster, rn_opaque_record, module);
    rn_render_graph_pass_use(pass, blackboard->output_color, RN_RenderGraphUseKind_ColorTarget);
    rn_render_graph_pass_use(pass, blackboard->depth, RN_RenderGraphUseKind_DepthTarget);
    b32 has_shadow_map = rn_render_graph_resource_valid(blackboard->shadow_map);
    if(has_shadow_map){
        rn_render_graph_pass_use(pass, blackboard->shadow_map, RN_RenderGraphUseKind_Read);
    }
}

internal void
rn_opaque_record(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module)
{
    RB_CommandList   cmd    = record->cmd;
    RN_OpaqueModule *opaque = module;

    RB_GpuAddress shadow_map_sampling = blackboard->shadow_map_sampling;
    if(!shadow_map_sampling){
        RN_ShadowMapSampling no_shadow = {0};
        RB_GpuRange no_shadow_range = rn_frame_push(record, no_shadow);
        shadow_map_sampling = no_shadow_range.gpu;
    }

    RB_RenderingDesc desc = {
        .extent = blackboard->extent,
        .color_attachments = {
            {
                .view        = rn_render_graph_render_view(graph, blackboard->output_color),
                .load_op     = RB_LoadOpKind_Clear,
                .store_op    = RB_StoreOpKind_Store,
                .clear_color = v4(0.0f, 0.0f, 0.0f, 1.0f),
            }
        },
        .depth_attachment = {
            .view        = rn_render_graph_render_view(graph, blackboard->depth),
            .load_op     = RB_LoadOpKind_Clear,
            .store_op    = RB_StoreOpKind_Store,
            .clear_value = 1.0f,
        },
    };
    rb_cmd_list_render_pass_begin(cmd, &desc, RB_RenderingBit_None);
    rb_cmd_list_set_depth_stencil_state(cmd,
        &(RB_DepthStencilState){
            .depth_enable       = true,
            .depth_write_enable = true,
            .depth_comparison   = RB_CompareOpKind_Less,
        }
    );

    RB_Extent2D16 rect = { .x = 0, .y = 0, .w = cast(u16)blackboard->extent.x, .h = cast(u16)blackboard->extent.y };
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

internal void
rn_opaque_register(RN_PassList *passes, RN_OpaqueModule *opaque)
{
    RN_Pass pass = {
        .name   = str8_lit("Opaque"),
        .stage  = RN_PassStageKind_Opaque,
        .setup  = rn_opaque_setup,
        .module = opaque,
    };
    rn_pass_register(passes, &pass);
}
