////////////////////////////////////////////////////////////////
/// RN_TONEMAP

internal void
rn_tonemap_init(RN_RenderCtx *renderer, RN_TonemapModule *tonemap)
{
  rn_g_tonemap_data  = push_struct(renderer->permanent_arena, RN_TonemapData);
  *rn_g_tonemap_data = (RN_TonemapData){
    .exposure = 0.2f,
  };
  RN_PSOGraphicsDesc pso = {
    .vs_path                = ShaderPathEngine("fullscreen.vert"),
    .fs_path                = ShaderPathModule("tonemap.frag"),
    .topology               = RB_PrimitiveTopologyKind_TriangleList,
    .raster_state.cull_mode = RB_CullModeKind_None,
    .color_targets          = { {.format = RN_FormatKind_SwapchainColor} },
  };
  tonemap->pso = rn_pso_graphics_create(renderer, &pso);
}

internal void
rn_tonemap_shutdown(RN_RenderCtx *renderer, RN_TonemapModule *tonemap)
{
  rn_pso_destroy(renderer, tonemap->pso);
}

internal void
rn_tonemap_setup(RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module)
{
  rn_render_graph_pass_add(graph, &(RN_RenderGraphPassDesc){
    .name   = str8("Tonemap"),
    .kind   = RN_RenderGraphPassKind_Raster,
    .record = rn_tonemap_record,
    .module = module,
    .uses   = {
      { blackboard->output_color, RN_RenderGraphUseKind_Read },
      { blackboard->swapchain,    RN_RenderGraphUseKind_ColorTarget },
    },
  });
}

internal void
rn_tonemap_record(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module)
{
  RB_CommandList    cmd     = record->cmd;
  RN_TonemapModule *tonemap = module;

  RB_RenderingDesc desc = {
    .extent = blackboard->extent,
    .color_attachments = {
      {
        .view     = rn_render_graph_render_view(graph, blackboard->swapchain),
        .load_op  = RB_LoadOpKind_DontCare,
        .store_op = RB_StoreOpKind_Store,
      }
    }
  };
  rb_cmd_list_render_pass_begin(cmd, &desc, RB_RenderingBit_None);
  rn_bind_pso(cmd, tonemap->pso);

  RN_TonemapRoot root = {
    .hdr_slot = rn_render_graph_sampled_slot(graph, blackboard->output_color),
    .exposure = rn_g_tonemap_data->exposure,
    .bypass   = rn_g_tonemap_data->bypass ? 1u : 0u,
  };
  RB_GpuRange root_range = rn_frame_push(record, root);
  rb_cmd_list_draw(cmd, root_range.gpu, 3, 1, 0, 0);
  rb_cmd_list_render_pass_end(cmd);
}

internal void
rn_tonemap_register(RN_PassList *passes, RN_TonemapModule *tonemap)
{
  RN_Pass pass = {
    .name   = str8_lit("Tonemap"),
    .stage  = RN_PassStageKind_PostProcess,
    .setup  = rn_tonemap_setup,
    .module = tonemap,
  };
  rn_pass_register(passes, &pass);
}
