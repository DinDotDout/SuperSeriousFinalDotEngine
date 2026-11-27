// Pipelines shouldn't be exposed like this in the App
// Doing this for now to resolve paths
internal RN_Pipeline
game_pipeline_create(RN_RenderCtx *renderer, RN_PipelineDesc const *desc)
{
    return(rn_pipeline_create_from_desc(renderer, str8(DOT_GAME_SHADER_PATH), desc));
}

////////////////////////////////////////////////////////////////
/// GAME_CONTRACT

internal SizeAlign
game_state_size_align(void)
{
    SizeAlign result = {
        .size  = cast(i64)sizeof(DOT_GameState),
        .align = cast(i64)DOT_ALIGNOF(DOT_GameState),
    };
    return(result);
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

    state->triangle_pipeline = game_pipeline_create(renderer, &dot_triangle_pipeline_descs[DOT_TrianglePipelineKind_Triangle]);
    state->cube_pipeline     = game_pipeline_create(renderer, &dot_triangle_pipeline_descs[DOT_TrianglePipelineKind_Cube]);
    state->model_pipeline    = game_pipeline_create(renderer, &dot_model_pipeline_descs[DOT_ModelPipelineKind_Lit]);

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

    // String8 model_path = str8(DOT_GAME_ASSET_PATH"glTF-Sample-Assets/Models/Cube/glTF/Cube.gltf");
    // String8 model_path = str8(DOT_GAME_ASSET_PATH"glTF-Sample-Assets/Models/Avocado/glTF/Avocado.gltf");
    String8 model_path = str8(DOT_GAME_ASSET_PATH"glTF-Sample-Assets/Models/Sponza/glTF/Sponza.gltf");
    DOT_PROFILE_BLOCK("Model load"){ state->model = dot_model_load(app->asset_cache, model_path); }

    DOT_PROFILE_BLOCK("Clouds init"){ dot_clouds_init(&state->clouds, renderer); }
    DOT_PROFILE_BLOCK("Shadow init"){ dot_shadow_init(&state->shadow, renderer); }

    return true;
}

internal b32
game_tick(DOT_AppState *app)
{
    RN_RenderCtx *renderer  = app->renderer;
    DOT_GameState *state    = app->game;
    DOT_Input *input        = &app->window->input;

    game_ui(app, app->ui);

    // F1 toggles UI mode, holding Alt also frees the mouse for the UI
    if(input->key_pressed[DOT_KeyKind_F1]){ state->ui_mode = !state->ui_mode; }
    b32 alt_down = input->key_down[DOT_KeyKind_AltL] || input->key_down[DOT_KeyKind_AltR];
    dot_window_mouse_capture_set(app->window, !(state->ui_mode || alt_down));

    dot_camera_update(&state->camera, input, app->dt);

    if(renderer->current_frame_valid){
        game_render(app);
    }
    return(!exit_point_requested());
}

internal void
game_render(DOT_AppState *app)
{
    RN_RenderCtx *renderer = app->renderer;
    DOT_GameState *state   = app->game;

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
        RN_GPU_PROFILE_BLOCK(renderer, "Shadow"){ dot_shadow_draw(&state->shadow, renderer, &state->model, light_view_proj, model_world); }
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

    RN_GPU_PROFILE_BLOCK(renderer, "Opaque"){
        // Orders this pass after the background clear (same color target) and the previous frame's
        // use of the shared depth texture.
        rn_barrier(renderer,
            RB_StageBit_ColorOutput | RB_StageBit_DepthStencilTests | RB_StageBit_Fragment,
            RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilWrite,
            RB_StageBit_ColorOutput | RB_StageBit_DepthStencilTests,
            RB_AccessBit_ColorRead | RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilRead | RB_AccessBit_DepthStencilWrite);

        rn_render_pass_begin(renderer, &desc, RB_RenderingBit_None);
        rn_set_depth_stencil_state(renderer,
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

        rn_set_viewport(renderer, viewport);
        rn_set_scissor(renderer,
            (RB_Extent2D16){
                .x = 0,
                .y = 0,
                .w = cast(u16)renderer->current_extent.x,
                .h = cast(u16)renderer->current_extent.y
            }
        );

        rn_bind_pso(renderer, state->triangle_pipeline);

        TriangleRoot triangle_root = {0};
        triangle_root.mvp         = f32x4x4_identity();
        triangle_root.vertex_addr = state->triangle_mesh;

        // rn_draw(renderer, rn_frame_push(renderer, triangle_root).gpu, 9, 1, 0, 0);

        RB_GpuAddress sun_addr = rn_frame_push(renderer, state->sun).gpu;
        rn_bind_pso(renderer, state->model_pipeline);
        for EACH_INDEX(i, state->model.submesh_count){
            DOT_Submesh *sub_mesh = &state->model.submeshes[i];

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
            // rn_draw_indexed(renderer, root, sub_mesh->index_addr, RB_IndexKind_U32, sub_mesh->index_count, 1, 0, 0, 0);
            rn_draw_indexed(renderer, rn_frame_push(renderer, model_root).gpu, indices, RB_IndexKind_U32, sub_mesh->index_count, 1, 0, 0, 0);
        }

        rn_bind_pso(renderer, state->cube_pipeline);
        TriangleRoot cube_root = {0};
        f32x4x4 cube_transform  = f32x4x4_from_trs(v3(1.5f, 0.5f, 0.0f), quat_identity(), f32x3_one);
        cube_root.mvp           = f32x4x4_mul(view_proj, cube_transform);
        cube_root.vertex_addr = state->cube_mesh;
        rn_draw(renderer, rn_frame_push(renderer, cube_root).gpu, 36, 1, 0, 0);

        rn_render_pass_end(renderer);
    }

    RN_GPU_PROFILE_BLOCK(renderer, "Clouds"){ 
        dot_clouds_draw(&state->clouds, renderer, &state->camera, &state->sun, aspect, z_near, z_far); 
    }
}

internal void
game_ui(DOT_AppState *app, DOT_UI *ui)
{
    DOT_GameState *state = app->game;
    dot_ui_stats(ui, dot_window_get_size(app->window), app->fps, app->frame_ms);
    dot_ui_demo(ui);
    if(!dot_ui_push_window(ui, str8("Inspector"), 300.0f, 50.0f, 320.0f, 400.0f)){
        return;
    }
    if(dot_ui_push_scope(ui, str8("Camera"), true)){
        dot_ui_inspect(ui, rfl_any(DOT_Camera, &state->camera));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Sun"), false)){
        dot_ui_inspect(ui, rfl_any(DOT_SunLight, &state->sun));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Shadows"), false)){
        dot_ui_inspect(ui, rfl_any(DOT_ShadowParams, &state->shadow.params));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Clouds"), false)){
        dot_ui_inspect(ui, rfl_any(DOT_CloudParams, &state->clouds.params));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Tonemap"), false)){
        dot_ui_value(ui, str8("exposure"), rfl_any(f32, &app->renderer->exposure));
        dot_ui_pop_scope(ui);
    }
    if(dot_ui_push_scope(ui, str8("Settings"), false)){
        dot_ui_settings(ui);
        dot_ui_pop_scope(ui);
    }
    dot_ui_pop_window(ui);
}
