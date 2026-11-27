////////////////////////////////////////////////////////////////
/// DOT_SHADOW_FUNCTIONS

internal void
dot_shadow_init(DOT_ShadowCtx *shadow, RN_RenderCtx *renderer)
{
    shadow->params = (DOT_ShadowParams){
        .enabled              = true,
        .center               = { .x = 0.0f, .y = 100.0f, .z = 0.0f },
        .half_extent          = 330.0f,
        .depth_range          = 1200.0f,
        .depth_bias           = 0.0005f,
        .normal_offset_texels = 1.5f,
    };

    RB_TextureDesc desc = {0};
    desc.dimension_kind = RB_TextureDimensionKind_2D;
    desc.format_kind    = renderer->depth_format;
    desc.width          = DOT_SHADOW_MAP_SIZE;
    desc.height         = DOT_SHADOW_MAP_SIZE;
    desc.depth          = 1;
    desc.array_layers   = 1;
    desc.mip_levels     = 1;
    desc.debug_name     = str8("Sun shadow map");
    shadow->map  = rn_texture_create_bindless(renderer, &desc, NULL);
    shadow->view = rn_render_view_create(renderer, shadow->map.handle, (RB_RenderViewDesc){0});

    shadow->pipeline = game_pipeline_create(renderer, &dot_model_pipeline_descs[DOT_ModelPipelineKind_Shadow]);
}

internal void
dot_shadow_shutdown(DOT_ShadowCtx *shadow, RN_RenderCtx *renderer)
{
    rn_pipeline_destroy(renderer, shadow->pipeline);
    rn_render_view_destroy(renderer, shadow->view);
    rn_texture_destroy(renderer, shadow->map.handle);
}

internal f32x4x4
dot_shadow_light_view_proj(DOT_ShadowParams *params, DOT_SunLight *sun)
{
    f32x3 to_sun = f32x3_normalize(sun->direction);
    f32x3 up     = fabsf(to_sun.y) > 0.99f ? v3(0.0f, 0.0f, 1.0f) : f32x3_up;
    f32x3 eye    = f32x3_add(params->center, f32x3_scale(to_sun, params->depth_range * 0.5f));
    f32x4x4 view = f32x4x4_look_at(eye, params->center, up);
    f32x4x4 proj = f32x4x4_orthographic(params->half_extent, params->half_extent, 0.0f, params->depth_range);
    return f32x4x4_mul(proj, view);
}

internal void
dot_shadow_draw(DOT_ShadowCtx *shadow, RN_RenderCtx *renderer, DOT_Model *model, f32x4x4 light_view_proj, f32x4x4 model_world)
{
    rn_barrier(renderer,
        RB_StageBit_Fragment, RB_AccessBit_None,
        RB_StageBit_DepthStencilTests, RB_AccessBit_DepthStencilRead | RB_AccessBit_DepthStencilWrite);

    RB_RenderingDesc desc = {
        .render_extent    = (i32x2){ .x = DOT_SHADOW_MAP_SIZE, .y = DOT_SHADOW_MAP_SIZE },
        .depth_attachment = {
            .view        = shadow->view,
            .load_op     = RB_LoadOpKind_Clear,
            .store_op    = RB_StoreOpKind_Store,
            .clear_value = 1.0f,
        },
    };
    rn_render_pass_begin(renderer, &desc, RB_RenderingBit_None);

    RB_Extent2D16 rect = { .x = 0, .y = 0, .w = DOT_SHADOW_MAP_SIZE, .h = DOT_SHADOW_MAP_SIZE };
    rn_set_viewport(renderer, (RB_Viewport){ .viewport_rect = rect, .max_depth = 1.0f });
    rn_set_scissor(renderer, rect);
    rn_set_depth_stencil_state(renderer,
        &(RB_DepthStencilState){
            .depth_enable       = true,
            .depth_write_enable = true,
            .depth_comparison   = RB_CompareOpKind_Less,
        }
    );
    rn_bind_pso(renderer, shadow->pipeline);
    for EACH_INDEX(i, model->submesh_count){
        DOT_Submesh *sub_mesh = &model->submeshes[i];

        DOT_ModelRoot root = {0};
        root.world         = f32x4x4_mul(model_world, sub_mesh->transform);
        root.mvp           = f32x4x4_mul(light_view_proj, root.world);
        root.position_addr = sub_mesh->position_addr;
        root.normal_addr   = sub_mesh->normal_addr;
        root.texcoord_addr = sub_mesh->texcoord_addr;
        RB_GpuRange indices = { .gpu = sub_mesh->index_addr, .size = cast(i64)(sub_mesh->index_count * sizeof(u32)) };
        rn_draw_indexed(renderer, rn_frame_push(renderer, root).gpu, indices, RB_IndexKind_U32, sub_mesh->index_count, 1, 0, 0, 0);
    }
    rn_render_pass_end(renderer);

    rn_barrier(renderer,
        RB_StageBit_DepthStencilTests, RB_AccessBit_DepthStencilWrite,
        RB_StageBit_Fragment, RB_AccessBit_ShaderRead);
}
