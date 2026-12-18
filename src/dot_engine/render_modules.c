BASE_STATE_HOOK(dot_render_modules_reload); // Hot reload hook entry
                                            //
////////////////////////////////////////////////////////////////
/// DOT_RENDER_MODULES_FUNCTIONS

// The list holds function pointers, so it's rebuilt on every load instead of kept across one
internal void
dot_render_modules_register(DOT_RenderModules *modules, DOT_UI *ui)
{
    MemoryZeroStruct(&modules->passes);
    rn_shadow_register(&modules->passes, &modules->shadow);
    rn_opaque_register(&modules->passes, &modules->opaque);
    rn_clouds_register(&modules->passes, &modules->clouds);
    rn_tonemap_register(&modules->passes, &modules->tonemap);
    dot_ui_register(&modules->passes, ui);
}

// BASE_STATE_HOOK
internal void
dot_render_modules_reload(void)
{
    b32 has_render_modules = g_engine != NULL && g_engine->renderer != NULL;
    if(!has_render_modules){
        return;
    }
    dot_render_modules_register(&g_engine->render_modules, &g_engine->ui);
}

internal void
dot_render_modules_init(DOT_RenderModules *modules, RN_RenderCtx *renderer, DOT_UI *ui)
{
    rn_shadow_init(renderer, &modules->shadow);
    rn_opaque_init(renderer, &modules->opaque);
    rn_clouds_init(renderer, &modules->clouds);
    rn_tonemap_init(renderer, &modules->tonemap);
    rn_render_graph_init(&modules->graph);
    dot_render_modules_register(modules, ui);
}

internal void
dot_render_modules_shutdown(DOT_RenderModules *modules, RN_RenderCtx *renderer)
{
    rn_render_graph_shutdown(renderer, &modules->graph);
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
    RB_SwapchainFrame swapchain_frame = renderer->swapchain_frame;
    b32 swapchain_image_acquired = RB_HANDLE_VALID(swapchain_frame.view);
    if(swapchain_image_acquired){
        RN_RenderGraph    *graph  = &modules->graph;
        RN_FrameRecordCtx *record = &renderer->current_record;
        RN_RenderGraphBlackboard blackboard = {
            .extent = swapchain_frame.extent,
            .view   = dot_scene_frame_view(scene, swapchain_frame.extent),
            .sun    = scene->sun,
        };
        blackboard.mesh_draws = dot_scene_mesh_draws(s.arena, scene, &blackboard.mesh_draw_count);

        rn_render_graph_begin(graph);
        rn_frame_targets_add(renderer, graph, &blackboard);
        rn_passes_setup(graph, &modules->passes, &blackboard);
        rn_render_graph_compile(graph);
        rn_render_graph_realize(renderer, graph);
        rn_passes_prepare(record, graph, &modules->passes, &blackboard);
        rn_render_graph_execute(graph, record, &blackboard);
    }
    scratch_end(s);
}
