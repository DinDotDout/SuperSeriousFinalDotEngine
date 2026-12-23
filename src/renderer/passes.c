////////////////////////////////////////////////////////////////
/// RN_PASSES

// Kept sorted, a pass goes after the ones already registered with the same stage and priority
internal void
rn_pass_register(RN_PassList *list, const RN_Pass *pass)
{
  Assert(list->pass_count < RN_PASSES_MAX, "Too many passes ({})", fmt_int(RN_PASSES_MAX));
  i64 index = list->pass_count;
  for(;index > 0; --index){
    RN_Pass *previous = &list->passes[index - 1];

    b32 previous_runs_first = previous->stage < pass->stage
      || (previous->stage == pass->stage && previous->priority <= pass->priority);

    if(previous_runs_first){
      break;
    }
    list->passes[index] = *previous;
  }
  list->passes[index] = *pass;
  list->pass_count += 1;
}

// The swapchain plus the depth and output color every frame renders into
internal void
rn_frame_targets_add(RN_RenderCtx *renderer, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard)
{
  RN_RenderGraphTexture swapchain = { .render_view = renderer->swapchain_frame.view };
  blackboard->swapchain = rn_render_graph_texture_import(graph, str8("Swapchain"), swapchain);

  RB_TextureDesc depth_desc = {0};
  depth_desc.dimension_kind = RB_TextureDimensionKind_2D;
  depth_desc.format_kind    = rn_format_resolve(renderer, RN_FormatKind_DepthStencil);
  depth_desc.width          = cast(u16)blackboard->extent.x;
  depth_desc.height         = cast(u16)blackboard->extent.y;
  depth_desc.depth          = 1;
  depth_desc.array_layers   = 1;
  depth_desc.mip_levels     = 1;
  depth_desc.debug_name     = str8("Depth");
  blackboard->depth = rn_render_graph_texture_add(graph, &depth_desc);

  RB_TextureDesc output_color_desc = depth_desc;
  output_color_desc.format_kind = rn_format_resolve(renderer, RN_FormatKind_OutputColor);
  output_color_desc.debug_name  = str8("Output color");
  blackboard->output_color = rn_render_graph_texture_add(graph, &output_color_desc);
}

internal void
rn_passes_setup(RN_RenderGraph *graph, RN_PassList *list, RN_RenderGraphBlackboard *blackboard)
{
  for(i64 i = 0; i < list->pass_count; ++i){
    RN_Pass *pass = &list->passes[i];
    pass->setup(graph, blackboard, pass->module);
  }
}

internal void
rn_passes_prepare(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_PassList *list, RN_RenderGraphBlackboard *blackboard)
{
  for(i64 i = 0; i < list->pass_count; ++i){
    RN_Pass *pass = &list->passes[i];
    if(pass->prepare){
      pass->prepare(record, graph, blackboard, pass->module);
    }
  }
}

internal void
rn_draw_mesh(RB_CommandList cmd, RB_GpuAddress root, const RN_MeshDraw *draw)
{
  i64 index_size = rn_index_size_from_kind(draw->index_kind);
  RB_GpuRange indices = {
    .gpu  = draw->indices,
    .size = cast(i64)draw->index_count * index_size,
  };
  rb_cmd_list_draw_indexed(cmd, root, indices, draw->index_kind, draw->index_count, 1, 0, 0, 0);
}
