////////////////////////////////////////////////////////////////
/// RN_CLOUDS

internal f32
rn_clouds_smoothstep(f32 edge0, f32 edge1, f32 x)
{
    f32 t = DOT_CLAMP01((x - edge0) / (edge1 - edge0));
    return t * t * (3.0f - 2.0f * t);
}

internal f32
rn_clouds_hash01(u32 x, u32 y, u32 seed)
{
    u32 h = x * 73856093u ^ y * 19349663u ^ seed * 83492791u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return cast(f32)(h & 0xFFFFu) / 65535.0f;
}

internal RN_Texture
rn_clouds_texture_create(RN_RenderCtx *renderer, RB_TextureDimensionKind dimension_kind, RB_FormatKind format_kind, u16 width, u16 height, u16 depth, void *data, String8 name)
{
    RB_TextureDesc desc = {0};
    desc.dimension_kind = dimension_kind;
    desc.format_kind    = format_kind;
    desc.width          = width;
    desc.height         = height;
    desc.depth          = depth;
    desc.array_layers   = 1;
    desc.mip_levels     = 1;
    desc.debug_name     = name;
    return rn_texture_create(renderer, &desc, data);
}

internal void
rn_clouds_init(RN_RenderCtx *renderer, RN_CloudsModule *clouds)
{
    rn_g_clouds_data  = push_struct(renderer->permanent_arena, RN_CloudsData);
    *rn_g_clouds_data = (RN_CloudsData){
        .fast_march_transmittance_thresh = 0.01f,
        .min_marching_steps              = 35,
        .max_marching_steps              = 60,
        .stop_distance                   = 35000.0f,

        .max_steps_lights = 5,
        .light_step_short = 100.0f,
        .light_step_long  = 400.0f,

        .scattering_aniso_fw           = 0.8f,
        .scattering_aniso_bw           = 0.5f,
        .extinction_coefficient_sky    = 0.000015f,
        .scattering_coefficient_clouds = 0.3f,
        .scattering_coefficient_sugar  = 0.004f,

        .wind_speed = 10.0f,

        .map_density            = 1.0f,
        .clouds_min_height      = 1400.0f,
        .clouds_max_height      = 4000.0f,
        .weathermap_tile_radius = 50000.0f,

        .noise_weight             = 0.5f,
        .clouds_noise_scale       = 30000.0f,
        .clouds_noise_fbm_weights = { .x = 0.8f, .y = 0.32f, .z = 0.8f, .w = 1.0f },

        .detail_noise_weight      = 0.1f,
        .detail_noise_scale       = 1500.0f,
        .detail_noise_fbm_weights = { .x = 0.4f, .y = 0.8f, .z = 0.8f },

        .cirrus_height   = 10000.0f,
        .cirrus_scale    = 30000.0f,
        .cirrus_density  = 3.0f,
        .cirrus_coverage = 1.0f,

        .sky_color                    = { .x = 0.126f, .y = 0.307f, .z = 0.656f },
        .sky_brightness               = 1.0f,
        .brightness_gradient_strength = 2.5f,

        .sun_radius = 0.0002f,
    };

    RN_PSOGraphicsDesc pso = {
        .vs_path                = ShaderPathEngine("fullscreen.vert"),
        .fs_path                = ShaderPathModule("clouds.frag"),
        .topology               = RB_PrimitiveTopologyKind_TriangleList,
        .raster_state.cull_mode = RB_CullModeKind_None,
        .color_targets          = { {
            .format = RN_FormatKind_OutputColor,
            .blend  = {
                .blend_enabled  = true,
                .separate_blend = true,
                .src_color      = RB_BlendFactorKind_One,
                .dst_color      = RB_BlendFactorKind_SrcAlpha,
                .blend_op       = RB_BlendOpKind_Add,
                .src_alpha      = RB_BlendFactorKind_Zero,
                .dst_alpha      = RB_BlendFactorKind_One,
                .alpha_blend_op = RB_BlendOpKind_Add,
            },
        } },
    };
    clouds->pso = rn_pso_graphics_create(renderer, &pso);

    RB_SamplerDesc repeat_sampler = {
        .min_filter     = RB_SamplerFilterKind_Linear,
        .mag_filter     = RB_SamplerFilterKind_Linear,
        .mipmap_filter  = RB_SamplerMipmapFilterKind_Linear,
        .address_mode_u = RB_SamplerAddressModeKind_Repeat,
        .address_mode_v = RB_SamplerAddressModeKind_Repeat,
        .address_mode_w = RB_SamplerAddressModeKind_Repeat,
        .debug_name     = str8("Clouds repeat"),
    };
    RB_SamplerDesc clamp_sampler = repeat_sampler;
    clamp_sampler.address_mode_u = RB_SamplerAddressModeKind_ClampToEdge;
    clamp_sampler.address_mode_v = RB_SamplerAddressModeKind_ClampToEdge;
    clamp_sampler.address_mode_w = RB_SamplerAddressModeKind_ClampToEdge;
    clamp_sampler.debug_name     = str8("Clouds clamp");
    clouds->repeat_sampler_slot = rn_sampler_slot_get_or_create(renderer, &repeat_sampler);
    clouds->clamp_sampler_slot  = rn_sampler_slot_get_or_create(renderer, &clamp_sampler);

    enum { WEATHER_MAP_SIZE = 256, WEATHER_MAP_CELLS = 8, HEIGHT_DENSITY_SIZE = 64 };
    TempArena temp = temp_arena_start(renderer->transient_arena);

    u8 *weather_map = push_array(temp.arena, u8, WEATHER_MAP_SIZE * WEATHER_MAP_SIZE);
    for(u32 y = 0; y < WEATHER_MAP_SIZE; ++y){
        for(u32 x = 0; x < WEATHER_MAP_SIZE; ++x){
            f32 cell_u = (cast(f32)x + 0.5f) * cast(f32)WEATHER_MAP_CELLS / cast(f32)WEATHER_MAP_SIZE;
            f32 cell_v = (cast(f32)y + 0.5f) * cast(f32)WEATHER_MAP_CELLS / cast(f32)WEATHER_MAP_SIZE;
            u32 cell_x = cast(u32)cell_u;
            u32 cell_y = cast(u32)cell_v;
            f32 center_u = 0.35f + 0.3f * rn_clouds_hash01(cell_x, cell_y, 1);
            f32 center_v = 0.35f + 0.3f * rn_clouds_hash01(cell_x, cell_y, 2);
            f32 radius   = 0.15f + 0.2f * rn_clouds_hash01(cell_x, cell_y, 3);
            f32 du = cell_u - cast(f32)cell_x - center_u;
            f32 dv = cell_v - cast(f32)cell_y - center_v;
            f32 coverage = 1.0f - rn_clouds_smoothstep(radius * 0.4f, radius, sqrtf(du*du + dv*dv));
            weather_map[y * WEATHER_MAP_SIZE + x] = cast(u8)(coverage * 255.0f + 0.5f);
        }
    }

    u8 *height_density = push_array(temp.arena, u8, HEIGHT_DENSITY_SIZE);
    for(u32 x = 0; x < HEIGHT_DENSITY_SIZE; ++x){
        f32 h = cast(f32)x / cast(f32)(HEIGHT_DENSITY_SIZE - 1);
        f32 density = rn_clouds_smoothstep(0.0f, 0.15f, h) * (1.0f - rn_clouds_smoothstep(0.4f, 1.0f, h));
        height_density[x] = cast(u8)(density * 255.0f + 0.5f);
    }

    clouds->weather_map    = rn_clouds_texture_create(renderer, RB_TextureDimensionKind_2D, RB_FormatKind_R8_Unorm, WEATHER_MAP_SIZE, WEATHER_MAP_SIZE, 1, weather_map, str8("Cloud weather"));
    clouds->height_density = rn_clouds_texture_create(renderer, RB_TextureDimensionKind_2D, RB_FormatKind_R8_Unorm, HEIGHT_DENSITY_SIZE, 1, 1, height_density, str8("Cloud height"));
    clouds->noise          = rn_clouds_texture_create(renderer, RB_TextureDimensionKind_3D, RB_FormatKind_Rgba8_Unorm, 1, 1, 1, (u8[]){255, 255, 255, 255}, str8("Clouds noise"));
    clouds->detail_noise   = rn_clouds_texture_create(renderer, RB_TextureDimensionKind_3D, RB_FormatKind_Rgba8_Unorm, 1, 1, 1, (u8[]){0, 0, 0, 0}, str8("Cloud detail"));
    clouds->cirrus         = rn_clouds_texture_create(renderer, RB_TextureDimensionKind_3D, RB_FormatKind_Rgba8_Unorm, 1, 1, 1, (u8[]){0, 0, 0, 0}, str8("Clouds cirrus"));

    temp_arena_restore(temp);
    clouds->start_time_ns = os_time_ns();
}

internal void
rn_clouds_shutdown(RN_RenderCtx *renderer, RN_CloudsModule *clouds)
{
    rn_texture_destroy(renderer, clouds->weather_map);
    rn_texture_destroy(renderer, clouds->height_density);
    rn_texture_destroy(renderer, clouds->noise);
    rn_texture_destroy(renderer, clouds->detail_noise);
    rn_texture_destroy(renderer, clouds->cirrus);
    rn_pso_destroy(renderer, clouds->pso);
}

internal void
rn_clouds_setup(RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module)
{
    RN_RenderGraphPass *pass = rn_render_graph_pass_add(graph, str8("Clouds"), RN_RenderGraphPassKind_Raster, rn_clouds_record, module);
    rn_render_graph_pass_use(pass, blackboard->output_color, RN_RenderGraphUseKind_ColorTarget);
    rn_render_graph_pass_use(pass, blackboard->depth, RN_RenderGraphUseKind_Read);
}

internal void
rn_clouds_record(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module)
{
    RB_CommandList   cmd    = record->cmd;
    RN_CloudsModule *clouds = module;
    RN_FrameView    *view   = &blackboard->view;
    f32 tan_half_fov_y = tanf(view->fov_y * 0.5f);

    RN_CloudsRoot root = {0};
    root.camera_position     = view->position;
    root.time                = cast(f32)(os_time_ns() - clouds->start_time_ns) / 1e9f;
    root.camera_forward      = view->forward;
    root.tan_half_fov_x      = tan_half_fov_y * view->aspect;
    root.camera_right        = view->right;
    root.tan_half_fov_y      = tan_half_fov_y;
    root.camera_up           = view->up;
    root.z_near              = view->z_near;
    root.z_far               = view->z_far;
    root.depth_slot          = rn_render_graph_sampled_slot(graph, blackboard->depth);
    root.repeat_sampler_slot = clouds->repeat_sampler_slot;
    root.clamp_sampler_slot  = clouds->clamp_sampler_slot;
    root.weather_map_slot    = clouds->weather_map.slot;
    root.height_density_slot = clouds->height_density.slot;
    root.noise_slot          = clouds->noise.slot;
    root.detail_noise_slot   = clouds->detail_noise.slot;
    root.cirrus_slot         = clouds->cirrus.slot;
    root.sun                 = blackboard->sun;
    root.data                = *rn_g_clouds_data;

    RB_RenderingDesc desc = {
        .extent = blackboard->extent,
        .color_attachments = {
            {
                .view     = rn_render_graph_render_view(graph, blackboard->output_color),
                .load_op  = RB_LoadOpKind_Load,
                .store_op = RB_StoreOpKind_Store,
            }
        },
    };
    rb_cmd_list_render_pass_begin(cmd, &desc, RB_RenderingBit_None);
    rb_cmd_list_set_depth_stencil_state(cmd, &(RB_DepthStencilState){0});
    rn_bind_pso(cmd, clouds->pso);

    RB_GpuRange root_range = rn_frame_push(record, root);
    rb_cmd_list_draw(cmd, root_range.gpu, 3, 1, 0, 0);
    rb_cmd_list_render_pass_end(cmd);
}

internal void
rn_clouds_register(RN_PassList *passes, RN_CloudsModule *clouds)
{
    RN_Pass pass = {
        .name   = str8_lit("Clouds"),
        .stage  = RN_PassStageKind_Sky,
        .setup  = rn_clouds_setup,
        .module = clouds,
    };
    rn_pass_register(passes, &pass);
}
