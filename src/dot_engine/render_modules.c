////////////////////////////////////////////////////////////////
/// DOT_RENDER_MODULES_FUNCTIONS

internal void
dot_render_modules_init(DOT_RenderModules *modules, RN_RenderCtx *renderer, DOT_UI *ui)
{
    rn_shadow_init(renderer, &modules->shadow);
    rn_opaque_init(renderer, &modules->opaque);
    rn_clouds_init(renderer, &modules->clouds);
    rn_tonemap_init(renderer, &modules->tonemap);

    RN_Pass passes[] = {
        { .name = str8_lit("Shadow"),  .stage = RN_PassStageKind_Shadow,      .record = rn_shadow_record,  .module = &modules->shadow },
        { .name = str8_lit("Opaque"),  .stage = RN_PassStageKind_Opaque,      .record = rn_opaque_record,  .module = &modules->opaque },
        { .name = str8_lit("Clouds"),  .stage = RN_PassStageKind_Sky,         .record = rn_clouds_record,  .module = &modules->clouds },
        { .name = str8_lit("Tonemap"), .stage = RN_PassStageKind_PostProcess, .record = rn_tonemap_record, .module = &modules->tonemap },
        { .name = str8_lit("UI"),      .stage = RN_PassStageKind_UI,          .record = dot_ui_record,     .module = ui },
    };
    for EACH_INDEX(i, CountOfArray(passes)){
        rn_pass_register(&modules->passes, &passes[i]);
    }
}

internal void
dot_render_modules_shutdown(DOT_RenderModules *modules, RN_RenderCtx *renderer)
{
    rn_tonemap_shutdown(renderer, &modules->tonemap);
    rn_clouds_shutdown(renderer, &modules->clouds);
    rn_opaque_shutdown(renderer, &modules->opaque);
    rn_shadow_shutdown(renderer, &modules->shadow);
}

internal void
dot_render_modules_record(DOT_RenderModules *modules, RN_RenderCtx *renderer, DOT_Scene *scene)
{
    RN_CloudDebugView clouds_debug_view = rn_g_clouds_data->debug_view;
    rn_g_tonemap_data->bypass = clouds_debug_view != RN_CloudDebugView_Final
                                && clouds_debug_view != RN_CloudDebugView_CloudColor;

    Scratch s = scratch_begin(0, NULL);
    b32 swapchain_image_acquired = RB_HANDLE_VALID(renderer->frame_render_targets.swapchain_view);
    if(swapchain_image_acquired){
        RN_FrameRenderTargets *targets = &renderer->frame_render_targets;
        RN_PassBlackboard blackboard = {
            .targets = targets,
            .view    = dot_scene_frame_view(scene, targets->extent),
            .sun     = scene->sun,
        };
        blackboard.mesh_draws = dot_scene_mesh_draws(s.arena, scene, &blackboard.mesh_draw_count);
        rn_passes_record(&renderer->current_record, &modules->passes, &blackboard);
    }
    scratch_end(s);
}
