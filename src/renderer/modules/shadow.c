////////////////////////////////////////////////////////////////
/// RN_SHADOW

internal void
rn_shadow_init(RN_RenderCtx *renderer, RN_ShadowModule *shadow)
{
    rn_g_shadow_data  = push_struct(renderer->permanent_arena, RN_ShadowData);
    *rn_g_shadow_data = (RN_ShadowData){
        .enabled              = true,
        .center               = { .x = 0.0f, .y = 100.0f, .z = 0.0f },
        .half_extent          = 330.0f,
        .depth_range          = 1200.0f,
        .depth_bias           = 0.0005f,
        .normal_offset_texels = 1.5f,
    };

    shadow->map_format = rn_format_resolve(renderer, RN_FormatKind_DepthStencil);

    RN_PSOGraphicsDesc pso = {
        .vs_path                = ShaderPathModule("model.vert"),
        .topology               = RB_PrimitiveTopologyKind_TriangleList,
        .raster_state.cull_mode = RB_CullModeKind_None,
        .depth_format           = RN_FormatKind_DepthStencil,
    };
    shadow->pso = rn_pso_graphics_create(renderer, &pso);
}

internal void
rn_shadow_shutdown(RN_RenderCtx *renderer, RN_ShadowModule *shadow)
{
    rn_pso_destroy(renderer, shadow->pso);
}

internal f32x4x4
rn_shadow_light_clip_from_world(RN_ShadowData *data, RN_SunLight *sun)
{
    f32x3 to_sun = f32x3_normalize(sun->direction);
    f32x3 up     = fabsf(to_sun.y) > 0.99f ? v3(0.0f, 0.0f, 1.0f) : f32x3_up;
    f32x3 offset = f32x3_scale(to_sun, data->depth_range * 0.5f);
    f32x3 eye    = f32x3_add(data->center, offset);
    f32x4x4 light_view_from_world = f32x4x4_look_at(eye, data->center, up);
    f32x4x4 light_clip_from_view  = f32x4x4_orthographic(data->half_extent, data->half_extent, 0.0f, data->depth_range);
    return f32x4x4_mul(light_clip_from_view, light_view_from_world);
}

internal void
rn_shadow_setup(RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module)
{
    RN_ShadowModule *shadow = module;
    if(!rn_g_shadow_data->enabled){
        return;
    }
    RB_TextureDesc desc = {0};
    desc.dimension_kind = RB_TextureDimensionKind_2D;
    desc.format_kind    = shadow->map_format;
    desc.width          = RN_SHADOW_MAP_SIZE;
    desc.height         = RN_SHADOW_MAP_SIZE;
    desc.depth          = 1;
    desc.array_layers   = 1;
    desc.mip_levels     = 1;
    desc.debug_name     = str8("Sun shadow map");
    blackboard->shadow_map = rn_render_graph_texture_add(graph, &desc);

    RN_RenderGraphPass *pass = rn_render_graph_pass_add(graph, str8("Shadow"), RN_RenderGraphPassKind_Raster, rn_shadow_record, module);
    rn_render_graph_pass_use(pass, blackboard->shadow_map, RN_RenderGraphUseKind_DepthTarget);
}

internal void
rn_shadow_prepare(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module)
{
    DOT_UNUSED(module);
    RN_ShadowData *data = rn_g_shadow_data;
    b32 has_shadow_map = rn_render_graph_resource_valid(blackboard->shadow_map);
    if(!has_shadow_map){
        return;
    }
    RN_ShadowMapSampling sampling = {
        .light_clip_from_world = rn_shadow_light_clip_from_world(data, &blackboard->sun),
        .shadow_slot           = rn_render_graph_sampled_slot(graph, blackboard->shadow_map),
        .map_size              = RN_SHADOW_MAP_SIZE,
        .enabled               = 1u,
        .depth_bias            = data->depth_bias,
        .normal_offset         = data->normal_offset_texels * 2.0f * data->half_extent / cast(f32)RN_SHADOW_MAP_SIZE,
    };
    RB_GpuRange sampling_range = rn_frame_push(record, sampling);
    blackboard->shadow_map_sampling = sampling_range.gpu;
}

internal void
rn_shadow_record(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module)
{
    RB_CommandList   cmd    = record->cmd;
    RN_ShadowModule *shadow = module;

    f32x4x4 light_clip_from_world = rn_shadow_light_clip_from_world(rn_g_shadow_data, &blackboard->sun);
    RB_RenderingDesc desc = {
        .extent           = (i32x2){ .x = RN_SHADOW_MAP_SIZE, .y = RN_SHADOW_MAP_SIZE },
        .depth_attachment = {
            .view        = rn_render_graph_render_view(graph, blackboard->shadow_map),
            .load_op     = RB_LoadOpKind_Clear,
            .store_op    = RB_StoreOpKind_Store,
            .clear_value = 1.0f,
        },
    };
    rb_cmd_list_render_pass_begin(cmd, &desc, RB_RenderingBit_None);

    RB_Extent2D16 rect = { .x = 0, .y = 0, .w = RN_SHADOW_MAP_SIZE, .h = RN_SHADOW_MAP_SIZE };
    rb_cmd_list_set_viewport(cmd, (RB_Viewport){ .viewport_rect = rect, .max_depth = 1.0f });
    rb_cmd_list_set_scissor(cmd, rect);
    rb_cmd_list_set_depth_stencil_state(cmd,
        &(RB_DepthStencilState){
            .depth_enable       = true,
            .depth_write_enable = true,
            .depth_comparison   = RB_CompareOpKind_Less,
        }
    );
    rn_bind_pso(cmd, shadow->pso);
    for(i64 i = 0; i < blackboard->mesh_draw_count; ++i){
        RN_MeshDraw *draw = &blackboard->mesh_draws[i];

        RN_ModelRoot root = {0};
        root.world_from_model = draw->world_from_model;
        root.clip_from_model  = f32x4x4_mul(light_clip_from_world, draw->world_from_model);
        root.positions        = draw->positions;
        root.normals          = draw->normals;
        root.texcoords        = draw->texcoords;
        RB_GpuRange root_range = rn_frame_push(record, root);
        RB_GpuRange indices    = { .gpu = draw->indices, .size = cast(i64)(draw->index_count * sizeof(u32)) };
        rb_cmd_list_draw_indexed(cmd, root_range.gpu, indices, RB_IndexKind_U32, draw->index_count, 1, 0, 0, 0);
    }
    rb_cmd_list_render_pass_end(cmd);
}

internal void
rn_shadow_register(RN_PassList *passes, RN_ShadowModule *shadow)
{
    RN_Pass pass = {
        .name    = str8_lit("Shadow"),
        .stage   = RN_PassStageKind_Shadow,
        .setup   = rn_shadow_setup,
        .prepare = rn_shadow_prepare,
        .module  = shadow,
    };
    rn_pass_register(passes, &pass);
}
