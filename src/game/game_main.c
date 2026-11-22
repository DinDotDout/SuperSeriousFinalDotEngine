////////////////////////////////////////////////////////////////
/// GAME_CONTRACT

internal DOT_GameDesc
game_desc(void)
{
    DOT_GameDesc desc = {
        .state_size  = sizeof(DOT_GameState),
        .state_align = DOT_ALIGNOF(DOT_GameState),
    };
    return(desc);
}

internal b32
game_init(DOT_AppState *app)
{
    RN_RenderCtx *renderer = app->renderer;
    DOT_GameState *state = app->game;

    state->camera.position = v3(0.0f, 0.6f, 4.0f);
    state->camera.fov_y    = DOT_PI * 0.4f;
    state->sun = (DOT_SunLight){
        .direction      = { .x = 0.0f, .y = 0.7f, .z = 0.7f },
        .energy         = 14.0f,
        .color          = { .x = 1.0f, .y = 0.9f, .z = 0.6f },
        .ambient_energy = 0.4f,
        .ambient_color  = { .x = 0.604f, .y = 0.604f, .z = 1.0f },
    };

    RB_RasterDesc triangle_raster = {
        .raster_state.topology  = RB_PrimitiveTopologyKind_TriangleList,
        .color_targets          = { {.format = renderer->hdr_format} },
        .depth_format           = renderer->depth_format,
        .debug_name             = str8("Triangle"),
    };

    state->triangle_pipeline = rn_pipeline_create(renderer,
        str8(DOT_GAME_SHADER_PATH"triangle.vert"),
        str8(DOT_GAME_SHADER_PATH"triangle.frag"),
        &triangle_raster);

    f32 h = 0.5f;
    TriangleVertex verts[] = {
        { .position = v3( 0.0f, -h, 0.0f), .color = v3(1,0,0) },
        { .position = v3(0.0f,   0.0f, 0.0f), .color = v3(0,1,0) },
        { .position = v3(-h,  0.0f, 0.0f), .color = v3(0,0,1) },

        { .position = v3( 0.0f, -h, 0.0f), .color = v3(1,0,0) },
        { .position = v3( -h,  -h, 0.0f), .color = v3(0,1,0) },
        { .position = v3(-h,  0, 0.0f), .color = v3(0,0,1) },

        { .position = v3( 0.0f, -h, 0.0f), .color = v3(1,0,0) },
        { .position = v3( 0,  -h, h), .color = v3(0,1,0) },
        { .position = v3(-h,  -h, h), .color = v3(0,0,1) },

        { .position = v3( 0.0f, -h, 0.0f), .color = v3(1,0,0) },
        { .position = v3( 0,  -h, h), .color = v3(0,1,0) },
        { .position = v3(-h,  -h, h), .color = v3(0,0,1) },
    };

    TriangleVertex cube_verts[36] = {
        // +X red
        {v3( h,-h,-h), v3(1,0,0)}, {v3( h, h,-h), v3(0,1,0)}, {v3( h, h, h), v3(0,0,1)},
        {v3( h,-h,-h), v3(1,0,0)}, {v3( h, h, h), v3(0,1,0)}, {v3( h,-h, h), v3(0,0,1)},
        // -X dark red
        {v3(-h,-h,-h), v3(0.5f,0,0)}, {v3(-h,-h, h), v3(0.5f,0,0)}, {v3(-h, h, h), v3(0.5f,0,0)},
        {v3(-h,-h,-h), v3(0.5f,0,0)}, {v3(-h, h, h), v3(0.5f,0,0)}, {v3(-h, h,-h), v3(0.5f,0,0)},
        // +Y green
        {v3(-h, h,-h), v3(0,1,0)}, {v3(-h, h, h), v3(0,1,0)}, {v3( h, h, h), v3(0,1,0)},
        {v3(-h, h,-h), v3(0,1,0)}, {v3( h, h, h), v3(0,1,0)}, {v3( h, h,-h), v3(0,1,0)},
        // -Y dark green
        {v3(-h,-h,-h), v3(0,0.5f,0)}, {v3( h,-h,-h), v3(0,0.5f,0)}, {v3( h,-h, h), v3(0,0.5f,0)},
        {v3(-h,-h,-h), v3(0,0.5f,0)}, {v3( h,-h, h), v3(0,0.5f,0)}, {v3(-h,-h, h), v3(0,0.5f,0)},
        // +Z blue
        {v3(-h,-h, h), v3(0,0,1)}, {v3( h,-h, h), v3(0,0,1)}, {v3( h, h, h), v3(0,0,1)},
        {v3(-h,-h, h), v3(0,0,1)}, {v3( h, h, h), v3(0,0,1)}, {v3(-h, h, h), v3(0,0,1)},
        // -Z dark blue
        {v3(-h,-h,-h), v3(0,0,0.5f)}, {v3(-h, h,-h), v3(0,0,0.5f)}, {v3( h, h,-h), v3(0,0,0.5f)},
        {v3(-h,-h,-h), v3(0,0,0.5f)}, {v3( h, h,-h), v3(0,0,0.5f)}, {v3( h,-h,-h), v3(0,0,0.5f)},
    };

    state->triangle_mesh = rn_data_alloc(renderer, sizeof(verts));
    state->cube_mesh     = rn_data_alloc(renderer, sizeof(cube_verts));
    rn_upload_begin(renderer);
    rn_upload_memory(renderer, state->triangle_mesh, verts, sizeof(verts));
    rn_upload_memory(renderer, state->cube_mesh, cube_verts, sizeof(cube_verts));
    rn_upload_end(renderer);

    RN_PSOGraphics cube_pso = {
        .vs_path = str8(DOT_GAME_SHADER_PATH"triangle.vert"),
        .fs_path = str8(DOT_GAME_SHADER_PATH"triangle.frag"),
        .raster_desc = {
            .raster_state.topology  = RB_PrimitiveTopologyKind_TriangleList,
            .raster_state.cull_mode = RB_CullModeKind_Back,
            .color_targets          = { {.format = renderer->hdr_format} },
            .depth_format           = renderer->depth_format,
            .debug_name             = str8("Cube"),
        }
    };

    state->cube_pipeline = rn_graphics_pipeline_create(renderer, &cube_pso);

    RB_RasterDesc model_raster = {
        .raster_state.topology  = RB_PrimitiveTopologyKind_TriangleList,
        .raster_state.cull_mode = RB_CullModeKind_Back,
        .color_targets          = { {.format = renderer->hdr_format} },
        .depth_format           = renderer->depth_format,
        .debug_name             = str8("Model"),
    };

    state->model_pipeline = rn_pipeline_create(renderer,
        str8(DOT_GAME_SHADER_PATH"model_bda.vert"),
        str8(DOT_GAME_SHADER_PATH"model_bda.frag"),
        &model_raster);

    // String8 model_path = str8(DOT_GAME_ASSET_PATH"glTF-Sample-Assets/Models/Cube/glTF/Cube.gltf");
    // String8 model_path = str8(DOT_GAME_ASSET_PATH"glTF-Sample-Assets/Models/Avocado/glTF/Avocado.gltf");
    String8 model_path = str8(DOT_GAME_ASSET_PATH"glTF-Sample-Assets/Models/Sponza/glTF/Sponza.gltf");
    DOT_PROFILE_BLOCK("Model load"){ state->model = dot_model_load(app->asset_cache, model_path); }

    DOT_PROFILE_BLOCK("Clouds init"){ dot_clouds_init(&state->clouds, renderer); }
    DOT_PROFILE_BLOCK("Shadow init"){ dot_shadow_init(&state->shadow, renderer); }

    return true;
}

internal void
game_frame(DOT_AppState *app)
{
    RN_RenderCtx *renderer = app->renderer;
    DOT_GameState *state = app->game;
    if(!renderer->current_frame_valid){ return; }

    dot_camera_update(&state->camera, app->window, app->dt);

    f32 aspect = cast(f32)renderer->current_extent.x / cast(f32)renderer->current_extent.y;
    f32 z_near = 0.1f;
    f32 z_far  = 5000.0f;
    f32x4x4 view = f32x4x4_look_at(state->camera.position, f32x3_add(state->camera.position, dot_camera_forward(&state->camera)), f32x3_up);
    f32x4x4 proj = f32x4x4_perspective(state->camera.fov_y, aspect, z_near, z_far);
    f32x4x4 view_proj = f32x4x4_mul(proj, view);

    // The Avocado sample is ~6 cm tall; scale it up to sit next to the unit cube.
    DOT_ShadowParams *shadow_params = &state->shadow.params;
    f32x4x4 model_world     = f32x4x4_from_trs(f32x3_zero, quat_identity(), v3(20.0f, 20.0f, 20.0f));
    f32x4x4 light_view_proj = dot_shadow_light_view_proj(shadow_params, &state->sun);
    if(shadow_params->enabled){
        dot_shadow_draw(&state->shadow, renderer, &state->model, light_view_proj, model_world);
    }

    DOT_ShadowGpu shadow_gpu = {
        .light_view_proj = light_view_proj,
        .shadow_slot     = state->shadow.map.bindless_slot,
        .map_size        = DOT_SHADOW_MAP_SIZE,
        .enabled         = shadow_params->enabled ? 1u : 0u,
        .depth_bias      = shadow_params->depth_bias,
        .normal_offset   = shadow_params->normal_offset_texels * 2.0f * shadow_params->half_extent / cast(f32)DOT_SHADOW_MAP_SIZE,
    };
    RB_GpuAddress shadow_addr = rn_frame_push(renderer, shadow_gpu).gpu;

    RB_RenderingDesc desc = {
        .render_extent = renderer->current_extent,
        .color_attachments = {
            {
                .view        = renderer->hdr_view,
                .load_op     = RB_LoadOpKind_Clear,
                .store_op    = RB_StoreOpKind_Store,
                .clear_color = v4(0.0f, 0.0f, 0.0f, 1.0f),
            }
        },
        .depth_attachment = {
            .view        = renderer->depth_view,
            .load_op     = RB_LoadOpKind_Clear,
            .store_op    = RB_StoreOpKind_Store,
            .clear_value = 1.0f,
        },
    };

    // Orders this pass after the background clear (same color target) and the previous frame's
    // use of the shared depth texture.
    rb_barrier(renderer->current_cmd,
        RB_StageBit_ColorOutput | RB_StageBit_DepthStencilTests | RB_StageBit_Fragment,
        RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilWrite,
        RB_StageBit_ColorOutput | RB_StageBit_DepthStencilTests,
        RB_AccessBit_ColorRead | RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilRead | RB_AccessBit_DepthStencilWrite);

    rb_render_pass_begin(renderer->current_cmd, desc, RB_RenderingBit_None);
    rb_set_depth_stencil_state(renderer->current_cmd,
        &(RB_DepthStencilState){
            .depth_enable       = true,
            .depth_write_enable = true,
            .depth_comparison   = RB_CompareOpKind_Less,
        }
    );

    RB_Viewport viewport = {
        .viewport_rect = (RB_Extent2D16){
            .x = 0,
            .y = 0,
            .w = cast(u16)renderer->current_extent.x,
            .h = cast(u16)renderer->current_extent.y
        },
        .max_depth = 1.0f,
    };

    rb_set_viewport(renderer->current_cmd, viewport);
    rb_set_scissor(renderer->current_cmd,
        (RB_Extent2D16){
            .x = 0,
            .y = 0,
            .w = cast(u16)renderer->current_extent.x,
            .h = cast(u16)renderer->current_extent.y
        }
    );

    rb_bind_pso(renderer->current_cmd, state->triangle_pipeline);

    TriangleRoot triangle_root = {0};
    triangle_root.mvp         = f32x4x4_identity();
    triangle_root.vertex_addr = state->triangle_mesh;

    // rb_draw(renderer->current_cmd, rn_frame_push(renderer, triangle_root).gpu, 9, 1, 0, 0);

    RB_GpuAddress sun_addr = rn_frame_push(renderer, state->sun).gpu;
    rb_bind_pso(renderer->current_cmd, state->model_pipeline);
    for EACH_INDEX(i, state->model.sub_mesh_draw_count){
        DOT_Submesh *sub_mesh = &state->model.sub_mesh_draw[i];

        DOT_ModelRoot model_root = {0};
        model_root.world         = f32x4x4_mul(model_world, sub_mesh->transform);
        model_root.mvp           = f32x4x4_mul(view_proj, model_root.world);
        // model_root.mvp           = f32x4x4_identity();
        model_root.position_addr = sub_mesh->position_addr;
        model_root.normal_addr   = sub_mesh->normal_addr;
        model_root.texcoord_addr = sub_mesh->texcoord_addr;
        model_root.material_addr = sub_mesh->material_addr;
        model_root.sun_addr      = sun_addr;
        model_root.shadow_addr   = shadow_addr;
        RB_GpuRange indices = { .gpu = sub_mesh->index_addr, .size = cast(i64)(sub_mesh->index_count * sizeof(u32)) };
        // TODO: (jd) change api to this?:
        // rb_draw_indexed(cmd, root, sub_mesh->index_addr, RB_IndexKind_U32, sub_mesh->index_count, 1, 0, 0, 0);
        rb_draw_indexed(renderer->current_cmd, rn_frame_push(renderer, model_root).gpu, indices, RB_IndexKind_U32, sub_mesh->index_count, 1, 0, 0, 0);
    }

    rb_bind_pso(renderer->current_cmd, state->cube_pipeline);
    TriangleRoot cube_root = {0};
    f32x4x4 cube_transform  = f32x4x4_from_trs(v3(1.5f, 0.5f, 0.0f), quat_identity(), f32x3_one);
    cube_root.mvp           = f32x4x4_mul(view_proj, cube_transform);
    cube_root.vertex_addr = state->cube_mesh;
    rb_draw(renderer->current_cmd, rn_frame_push(renderer, cube_root).gpu, 36, 1, 0, 0);

    rb_render_pass_end(renderer->current_cmd);

    dot_clouds_draw(&state->clouds, renderer, &state->camera, &state->sun, aspect, z_near, z_far);
}

internal void
game_ui(DOT_AppState *app, struct nk_context *ctx)
{
    DOT_GameState *state = app->game;
    if(nk_tree_push(ctx, NK_TREE_TAB, "Camera", NK_MAXIMIZED)){
        rfl_ui_inspect(ctx, rfl_any(DOT_Camera, &state->camera));
        nk_tree_pop(ctx);
    }
    if(nk_tree_push(ctx, NK_TREE_TAB, "Sun", NK_MINIMIZED)){
        rfl_ui_inspect(ctx, rfl_any(DOT_SunLight, &state->sun));
        nk_tree_pop(ctx);
    }
    if(nk_tree_push(ctx, NK_TREE_TAB, "Shadows", NK_MINIMIZED)){
        rfl_ui_inspect(ctx, rfl_any(DOT_ShadowParams, &state->shadow.params));
        nk_tree_pop(ctx);
    }
    if(nk_tree_push(ctx, NK_TREE_TAB, "Clouds", NK_MINIMIZED)){
        rfl_ui_inspect(ctx, rfl_any(DOT_CloudParams, &state->clouds.params));
        nk_tree_pop(ctx);
    }
}

internal void
game_shutdown(DOT_AppState *app)
{
    RN_RenderCtx *renderer = app->renderer;
    DOT_GameState *state = app->game;
    dot_shadow_shutdown(&state->shadow, renderer);
    dot_clouds_shutdown(&state->clouds, renderer);
    dot_model_destroy(app->asset_cache, &state->model);
    rn_pipeline_destroy(renderer, state->model_pipeline);
    rn_pipeline_destroy(renderer, state->cube_pipeline);
    rn_pipeline_destroy(renderer, state->triangle_pipeline);
}
