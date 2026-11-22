////////////////////////////////////////////////////////////////
/// DOT_CLOUDS_FUNCTIONS

internal f32
dot_clouds_smoothstep(f32 edge0, f32 edge1, f32 x)
{
    f32 t = DOT_CLAMP01((x - edge0) / (edge1 - edge0));
    return t * t * (3.0f - 2.0f * t);
}

internal f32
dot_clouds_hash01(u32 x, u32 y, u32 seed)
{
    u32 h = x * 73856093u ^ y * 19349663u ^ seed * 83492791u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return cast(f32)(h & 0xFFFFu) / 65535.0f;
}

internal RN_BindlessTexture
dot_clouds_texture_create(RN_RenderCtx *renderer, RB_TextureDimensionKind dimension_kind, RB_FormatKind format_kind, u16 width, u16 height, u16 depth, void *data, String8 name)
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
    return rn_texture_create_bindless(renderer, &desc, data);
}

internal void
dot_clouds_init(DOT_CloudsCtx *clouds, RN_RenderCtx *renderer)
{
    clouds->params = (DOT_CloudParams){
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

    RB_RasterDesc clouds_raster = {
        .raster_state.topology  = RB_PrimitiveTopologyKind_TriangleList,
        .raster_state.cull_mode = RB_CullModeKind_None,
        .color_targets          = { {
            .format = renderer->hdr_format,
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
        .debug_name = str8("Clouds"),
    };
    clouds->pipeline = rn_pipeline_create(renderer,
        str8(RN_SHADER_PATH"fullscreen.vert"),
        str8(DOT_GAME_SHADER_PATH"clouds.frag"),
        &clouds_raster);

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
    clouds->repeat_sampler_slot = rn_sampler_bindless_slot_create(renderer, &repeat_sampler);
    clouds->clamp_sampler_slot  = rn_sampler_bindless_slot_create(renderer, &clamp_sampler);

    enum { WEATHER_MAP_SIZE = 256, WEATHER_MAP_CELLS = 8, HEIGHT_DENSITY_SIZE = 64 };
    TempArena temp = temp_arena_start(renderer->transient_arena);

    u8 *weather_map = PUSH_ARRAY(temp.arena, u8, WEATHER_MAP_SIZE * WEATHER_MAP_SIZE);
    for(u32 y = 0; y < WEATHER_MAP_SIZE; ++y){
        for(u32 x = 0; x < WEATHER_MAP_SIZE; ++x){
            f32 cell_u = (cast(f32)x + 0.5f) * cast(f32)WEATHER_MAP_CELLS / cast(f32)WEATHER_MAP_SIZE;
            f32 cell_v = (cast(f32)y + 0.5f) * cast(f32)WEATHER_MAP_CELLS / cast(f32)WEATHER_MAP_SIZE;
            u32 cell_x = cast(u32)cell_u;
            u32 cell_y = cast(u32)cell_v;
            f32 center_u = 0.35f + 0.3f * dot_clouds_hash01(cell_x, cell_y, 1);
            f32 center_v = 0.35f + 0.3f * dot_clouds_hash01(cell_x, cell_y, 2);
            f32 radius   = 0.15f + 0.2f * dot_clouds_hash01(cell_x, cell_y, 3);
            f32 du = cell_u - cast(f32)cell_x - center_u;
            f32 dv = cell_v - cast(f32)cell_y - center_v;
            f32 coverage = 1.0f - dot_clouds_smoothstep(radius * 0.4f, radius, sqrtf(du*du + dv*dv));
            weather_map[y * WEATHER_MAP_SIZE + x] = cast(u8)(coverage * 255.0f + 0.5f);
        }
    }

    u8 *height_density = PUSH_ARRAY(temp.arena, u8, HEIGHT_DENSITY_SIZE);
    for(u32 x = 0; x < HEIGHT_DENSITY_SIZE; ++x){
        f32 h = cast(f32)x / cast(f32)(HEIGHT_DENSITY_SIZE - 1);
        f32 density = dot_clouds_smoothstep(0.0f, 0.15f, h) * (1.0f - dot_clouds_smoothstep(0.4f, 1.0f, h));
        height_density[x] = cast(u8)(density * 255.0f + 0.5f);
    }

    clouds->weather_map    = dot_clouds_texture_create(renderer, RB_TextureDimensionKind_2D, RB_FormatKind_R8_Unorm, WEATHER_MAP_SIZE, WEATHER_MAP_SIZE, 1, weather_map, str8("Cloud weather"));
    clouds->height_density = dot_clouds_texture_create(renderer, RB_TextureDimensionKind_2D, RB_FormatKind_R8_Unorm, HEIGHT_DENSITY_SIZE, 1, 1, height_density, str8("Cloud height"));
    clouds->noise          = dot_clouds_texture_create(renderer, RB_TextureDimensionKind_3D, RB_FormatKind_Rgba8_Unorm, 1, 1, 1, (u8[]){255, 255, 255, 255}, str8("Clouds noise"));
    clouds->detail_noise   = dot_clouds_texture_create(renderer, RB_TextureDimensionKind_3D, RB_FormatKind_Rgba8_Unorm, 1, 1, 1, (u8[]){0, 0, 0, 0}, str8("Cloud detail"));
    clouds->cirrus         = dot_clouds_texture_create(renderer, RB_TextureDimensionKind_3D, RB_FormatKind_Rgba8_Unorm, 1, 1, 1, (u8[]){0, 0, 0, 0}, str8("Clouds cirrus"));

    temp_arena_restore(temp);
    clouds->start_time_ns = os_time_ns();
}

internal void
dot_clouds_shutdown(DOT_CloudsCtx *clouds, RN_RenderCtx *renderer)
{
    rn_texture_destroy(renderer, clouds->weather_map.handle);
    rn_texture_destroy(renderer, clouds->height_density.handle);
    rn_texture_destroy(renderer, clouds->noise.handle);
    rn_texture_destroy(renderer, clouds->detail_noise.handle);
    rn_texture_destroy(renderer, clouds->cirrus.handle);
    rn_pipeline_destroy(renderer, clouds->pipeline);
}

internal void
dot_clouds_draw(DOT_CloudsCtx *clouds, RN_RenderCtx *renderer, DOT_Camera *camera, DOT_SunLight *sun, f32 aspect, f32 z_near, f32 z_far)
{
    f32x3 forward = dot_camera_forward(camera);
    f32x3 right   = f32x3_normalize(f32x3_cross(forward, f32x3_up));
    f32x3 up      = f32x3_cross(right, forward);
    f32   tan_half_fov_y = tanf(camera->fov_y * 0.5f);

    DOT_CloudsRoot root = {0};
    root.camera_position     = camera->position;
    root.time                = cast(f32)(os_time_ns() - clouds->start_time_ns) / 1e9f;
    root.camera_forward      = forward;
    root.tan_half_fov_x      = tan_half_fov_y * aspect;
    root.camera_right        = right;
    root.tan_half_fov_y      = tan_half_fov_y;
    root.camera_up           = up;
    root.z_near              = z_near;
    root.z_far               = z_far;
    root.depth_slot          = renderer->depth_bindless_slot;
    root.repeat_sampler_slot = clouds->repeat_sampler_slot;
    root.clamp_sampler_slot  = clouds->clamp_sampler_slot;
    root.weather_map_slot    = clouds->weather_map.bindless_slot;
    root.height_density_slot = clouds->height_density.bindless_slot;
    root.noise_slot          = clouds->noise.bindless_slot;
    root.detail_noise_slot   = clouds->detail_noise.bindless_slot;
    root.cirrus_slot         = clouds->cirrus.bindless_slot;
    root.sun                 = *sun;
    root.params              = clouds->params;

    rb_barrier(renderer->current_cmd,
        RB_StageBit_ColorOutput | RB_StageBit_DepthStencilTests,
        RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilWrite,
        RB_StageBit_Fragment | RB_StageBit_ColorOutput,
        RB_AccessBit_ShaderRead | RB_AccessBit_ColorRead | RB_AccessBit_ColorWrite);

    RB_RenderingDesc desc = {
        .render_extent = renderer->current_extent,
        .color_attachments = {
            {
                .view     = renderer->hdr_view,
                .load_op  = RB_LoadOpKind_Load,
                .store_op = RB_StoreOpKind_Store,
            }
        },
    };
    rb_render_pass_begin(renderer->current_cmd, desc, RB_RenderingBit_None);
    rb_set_depth_stencil_state(renderer->current_cmd, &(RB_DepthStencilState){0});
    rb_bind_pso(renderer->current_cmd, clouds->pipeline);

    renderer->tonemap_bypass = clouds->params.debug_view != DOT_CloudDebugView_Final
                            && clouds->params.debug_view != DOT_CloudDebugView_CloudColor;
    rb_draw(renderer->current_cmd, rn_frame_push(renderer, root).gpu, 3, 1, 0, 0);
    rb_render_pass_end(renderer->current_cmd);
}
