DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_arena_size_b, MiB(4));
DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_pass_max, 64);
DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_resource_max, 64);
DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_cached_texture_max, 64);

DOT_SETTING(b32,"RenderGraph", rn_g_render_graph_aliasing_enabled, true);
DOT_SETTING(u32,"RenderGraph", rn_g_render_graph_free_unused_texture_after_frames, 60);
DOT_SETTING(u32,"RenderGraph", rn_g_render_graph_shrink_heap_after_frames, 300);

#define RN_RenderGraphUseInfoLit_Read(stage_mask)                   { .access = { .stage_flags = (stage_mask), .access_flags = RB_AccessBit_ShaderRead } }
#define RN_RenderGraphUseInfoLit_Write(stage_mask)                  { .access = { .stage_flags = (stage_mask), .access_flags = RB_AccessBit_ShaderWrite }, .order = RN_RenderGraphOrderMask_Write, .texture_usage_flags = RB_TextureUsageBit_Compute }
#define RN_RenderGraphUseInfoLit_WriteConcurrent(stage_mask)        { .access = { .stage_flags = (stage_mask), .access_flags = RB_AccessBit_ShaderWrite }, .order = RN_RenderGraphOrderMask_Concurrent, .texture_usage_flags = RB_TextureUsageBit_Compute }
#define RN_RenderGraphUseInfoLit_ColorTarget                        { .access = { .stage_flags = RB_StageBit_ColorOutput, .access_flags = RN_RenderGraphAccessMask_ColorTarget }, .order = RN_RenderGraphOrderMask_Write, .texture_usage_flags = RB_TextureUsageBit_RenderTarget }
#define RN_RenderGraphUseInfoLit_DepthTarget                        { .access = { .stage_flags = RB_StageBit_DepthStencilTests, .access_flags = RN_RenderGraphAccessMask_DepthTarget }, .order = RN_RenderGraphOrderMask_Write, .texture_usage_flags = RB_TextureUsageBit_RenderTarget }
#define RN_RenderGraphUseInfoLit_DepthTargetReadOnly                { .access = { .stage_flags = RB_StageBit_DepthStencilTests, .access_flags = RB_AccessBit_DepthStencilRead }, .texture_usage_flags = RB_TextureUsageBit_RenderTarget }
#define RN_RenderGraphUseInfoLit_DrawInput(stage_mask, access_mask) { .access = { .stage_flags = (stage_mask), .access_flags = (access_mask) } }

// Uses missing for a pass kind are zero: it can't have them
read_only internal RN_RenderGraphUseInfo rn_render_graph_use_infos[RN_RenderGraphPassKind_Count][RN_RenderGraphUseKind_Count] = {
  [RN_RenderGraphPassKind_Raster] = {
    [RN_RenderGraphUseKind_Read]                = RN_RenderGraphUseInfoLit_Read(RN_RenderGraphShaderStageMask_Raster),
    [RN_RenderGraphUseKind_Write]               = RN_RenderGraphUseInfoLit_Write(RN_RenderGraphShaderStageMask_Raster),
    [RN_RenderGraphUseKind_WriteConcurrent]     = RN_RenderGraphUseInfoLit_WriteConcurrent(RN_RenderGraphShaderStageMask_Raster),
    [RN_RenderGraphUseKind_ColorTarget]         = RN_RenderGraphUseInfoLit_ColorTarget,
    [RN_RenderGraphUseKind_DepthTarget]         = RN_RenderGraphUseInfoLit_DepthTarget,
    [RN_RenderGraphUseKind_DepthTargetReadOnly] = RN_RenderGraphUseInfoLit_DepthTargetReadOnly,
    [RN_RenderGraphUseKind_DrawInput]           = RN_RenderGraphUseInfoLit_DrawInput(RB_StageBit_Indirect | RB_StageBit_IndexInput, RN_RenderGraphAccessMask_DrawInputIndexed),
  },
  [RN_RenderGraphPassKind_Task] = {
    [RN_RenderGraphUseKind_Read]                = RN_RenderGraphUseInfoLit_Read(RN_RenderGraphShaderStageMask_Task),
    [RN_RenderGraphUseKind_Write]               = RN_RenderGraphUseInfoLit_Write(RN_RenderGraphShaderStageMask_Task),
    [RN_RenderGraphUseKind_WriteConcurrent]     = RN_RenderGraphUseInfoLit_WriteConcurrent(RN_RenderGraphShaderStageMask_Task),
    [RN_RenderGraphUseKind_ColorTarget]         = RN_RenderGraphUseInfoLit_ColorTarget,
    [RN_RenderGraphUseKind_DepthTarget]         = RN_RenderGraphUseInfoLit_DepthTarget,
    [RN_RenderGraphUseKind_DepthTargetReadOnly] = RN_RenderGraphUseInfoLit_DepthTargetReadOnly,
    [RN_RenderGraphUseKind_DrawInput]           = RN_RenderGraphUseInfoLit_DrawInput(RB_StageBit_Indirect, RB_AccessBit_IndirectRead),
  },
  [RN_RenderGraphPassKind_Compute] = {
    [RN_RenderGraphUseKind_Read]                = RN_RenderGraphUseInfoLit_Read(RN_RenderGraphShaderStageMask_Compute),
    [RN_RenderGraphUseKind_Write]               = RN_RenderGraphUseInfoLit_Write(RN_RenderGraphShaderStageMask_Compute),
    [RN_RenderGraphUseKind_WriteConcurrent]     = RN_RenderGraphUseInfoLit_WriteConcurrent(RN_RenderGraphShaderStageMask_Compute),
    [RN_RenderGraphUseKind_DrawInput]           = RN_RenderGraphUseInfoLit_DrawInput(RB_StageBit_Indirect, RB_AccessBit_IndirectRead),
  },
  [RN_RenderGraphPassKind_Copy] = {
    [RN_RenderGraphUseKind_Read]                = { .access = { .stage_flags = RB_StageBit_Transfer, .access_flags = RB_AccessBit_TransferRead } },
    [RN_RenderGraphUseKind_Write]               = { .access = { .stage_flags = RB_StageBit_Transfer, .access_flags = RB_AccessBit_TransferWrite }, .order = RN_RenderGraphOrderMask_Write },
  },
};

////////////////////////////////////////////////////////////////
/// RN_RENDER_GRAPH_HELPERS

internal RN_RenderGraphResourceData *
rn_render_graph_resource_data(RN_RenderGraph *graph, RN_RenderGraphResource resource)
{
  b32 is_known_resource = rn_render_graph_resource_valid(resource) && resource.h <= cast(u64)graph->resources.count;
  Assert(is_known_resource, "Unknown render graph resource {}", fmt_uint(resource.h));
  RN_RenderGraphResourceData *ret = &arr_get(graph->resources, cast(i64)resource.h - 1);
  return(ret);
}

internal RN_RenderGraphResource
rn_render_graph_resource_add(RN_RenderGraph *graph, const RN_RenderGraphResourceDesc *desc)
{
  arr_push_copy(graph->resources, (RN_RenderGraphResourceData){
    .desc                       = *desc,
    .first_timeline_entry_index = -1,
    .last_timeline_entry_index  = -1,
  });
  RN_RenderGraphResource resource = { .h = cast(u64)graph->resources.count };
  return(resource);
}

// Reads join a read group and concurrent writes a concurrent group; a plain write starts a new entry
internal b32
rn_render_graph_use_joins_entry(RN_RenderGraphTimelineEntry *entry, RN_RenderGraphPassUse *use)
{
  b32 is_same_order  = entry->order == use->order;
  b32 is_plain_write = use->order == RN_RenderGraphOrderMask_Write;
  return(is_same_order && !is_plain_write);
}

// The batch the use has to come after, -1 when nothing earlier in the build touches the resource
internal i64
rn_render_graph_dependency_batch(RN_RenderGraph *graph, RN_RenderGraphResourceData *data, RN_RenderGraphPassUse *use)
{
  if(data->last_timeline_entry_index < 0){
    return(-1);
  }
  RN_RenderGraphTimelineEntry *last_entry = &arr_get(graph->timeline_entries, data->last_timeline_entry_index);
  i64 dependency_entry = data->last_timeline_entry_index;
  b32 joins_last_entry = rn_render_graph_use_joins_entry(last_entry, use);
  if(joins_last_entry){
    dependency_entry = last_entry->previous_timeline_entry_index;
  }
  if(dependency_entry < 0){
    return(-1);
  }
  i64 ret = arr_get(graph->timeline_entries, dependency_entry).last_batch_index;
  return(ret);
}

internal void
rn_render_graph_timeline_append(RN_RenderGraph *graph, RN_RenderGraphResourceData *data, RN_RenderGraphPassUse *use, i64 batch)
{
  b32 joins_last_entry = data->last_timeline_entry_index >= 0 && rn_render_graph_use_joins_entry(&arr_get(graph->timeline_entries, data->last_timeline_entry_index), use);
  if(joins_last_entry){
    RN_RenderGraphTimelineEntry *entry = &arr_get(graph->timeline_entries, data->last_timeline_entry_index);
    entry->access.stage_flags  |= use->access.stage_flags;
    entry->access.access_flags |= use->access.access_flags;
    entry->first_batch_index = Min(entry->first_batch_index, batch);
    entry->last_batch_index  = Max(entry->last_batch_index, batch);
    return;
  }
  i64 entry_index    = graph->timeline_entries.count;
  b32 is_first_entry = data->last_timeline_entry_index < 0;
  if(is_first_entry){
    data->first_timeline_entry_index = entry_index;
  }
  RN_RenderGraphTimelineEntry entry = {
    .previous_timeline_entry_index = data->last_timeline_entry_index,
    .access                        = use->access,
    .order                         = use->order,
    .first_batch_index             = batch,
    .last_batch_index              = batch,
  };
  arr_push_copy(graph->timeline_entries, entry);
  data->last_timeline_entry_index = entry_index;
}

internal b32
rn_render_graph_resource_used_and_transient(RN_RenderGraphResourceData *data)
{
  b32 is_transient = data->desc.kind == RN_RenderGraphResourceKind_Transient;
  b32 is_used      = data->first_timeline_entry_index >= 0;
  return(is_transient && is_used);
}

internal u64
rn_render_graph_cached_texture_key_hasheq(HashMapOpKind op, void *a, void *b, u64 key_size)
{
  DOT_UNUSED(key_size);
  RN_RenderGraphCachedTextureKey *ka = cast(RN_RenderGraphCachedTextureKey*) a;
  RN_RenderGraphCachedTextureKey *kb = cast(RN_RenderGraphCachedTextureKey*) b;
  u64 result = 0;
  switch(op){
  case HashMapOpKind_Hash:{
    RN_RenderGraphCachedTextureKey hashed = {0};
    hashed.desc.dimension_kind      = ka->desc.dimension_kind;
    hashed.desc.format_kind         = ka->desc.format_kind;
    hashed.desc.texture_usage_flags = ka->desc.texture_usage_flags;
    hashed.desc.width               = ka->desc.width;
    hashed.desc.height              = ka->desc.height;
    hashed.desc.depth               = ka->desc.depth;
    hashed.desc.array_layers        = ka->desc.array_layers;
    hashed.desc.mip_levels          = ka->desc.mip_levels;
    hashed.desc.is_format_mutable   = ka->desc.is_format_mutable;

    hashed.heap_offset              = ka->heap_offset;
    result = hash_xxh3_u64(&hashed, sizeof(hashed));
  }break;
  case HashMapOpKind_Equal:{
    result = ka->desc.dimension_kind == kb->desc.dimension_kind
      && ka->desc.format_kind         == kb->desc.format_kind
      && ka->desc.texture_usage_flags == kb->desc.texture_usage_flags
      && ka->desc.width               == kb->desc.width
      && ka->desc.height              == kb->desc.height
      && ka->desc.depth               == kb->desc.depth
      && ka->desc.array_layers        == kb->desc.array_layers
      && ka->desc.mip_levels          == kb->desc.mip_levels
      && ka->desc.is_format_mutable   == kb->desc.is_format_mutable
      && ka->heap_offset              == kb->heap_offset;
  }break;
  }
  return(result);
}

internal void
rn_render_graph_cached_texture_destroy(RN_RenderCtx *renderer, RN_RenderGraphCachedTexture *cached)
{
  if(RB_HANDLE_VALID(cached->render_view)){
    rn_render_view_destroy(renderer, cached->render_view);
  }
  rn_texture_destroy(renderer, cached->texture);
  MemoryZeroStruct(&cached->render_view);
  MemoryZeroStruct(&cached->texture);
}

internal void
rn_render_graph_cached_texture_remove(RN_RenderCtx *renderer, RN_RenderGraph *graph, RN_RenderGraphCachedTexture *cached)
{
  rn_render_graph_cached_texture_destroy(renderer, cached);
  RN_RenderGraphCachedTextureKey key = cached->key;
  HashMapNode *node = hm_remove(&graph->cached_textures, key);
  SLL_STACK_PUSH_NEXT(graph->cached_texture_free_nodes, node, header.next);
}

internal void
rn_render_graph_cached_textures_remove_all(RN_RenderCtx *renderer, RN_RenderGraph *graph)
{
  Scratch s = scratch_begin(0, 0);
  i64 cached_count = cast(i64)hm_count(&graph->cached_textures);
  Array(RN_RenderGraphCachedTexture*) removed = arr_create(s.arena, RN_RenderGraphCachedTexture*, cached_count);
  HashMapIter it = {0};
  for(RN_RenderGraphCachedTexture *cached = hm_iter_next(&graph->cached_textures, &it); cached; cached = hm_iter_next(&graph->cached_textures, &it)){
    arr_push_copy(removed, cached);
  }
  for(i64 i = 0; i < removed.count; ++i){
    RN_RenderGraphCachedTexture *cached = arr_get(removed, i);
    rn_render_graph_cached_texture_remove(renderer, graph, cached);
  }
  scratch_end(s);
}

// Removes entries this frame didn't use when a used texture now holds their bytes, or when they've gone unused
// for more than rn_g_render_graph_free_unused_texture_after_frames frames. The graph is built once per frame
internal void
rn_render_graph_cached_textures_remove_stale(RN_RenderCtx *renderer, RN_RenderGraph *graph)
{
  Scratch s = scratch_begin(0, 0);
  i64 cached_count = cast(i64)hm_count(&graph->cached_textures);
  Array(RN_RenderGraphCachedTexture*) used   = arr_create(s.arena, RN_RenderGraphCachedTexture*, cached_count);
  Array(RN_RenderGraphCachedTexture*) unused = arr_create(s.arena, RN_RenderGraphCachedTexture*, cached_count);
  HashMapIter it = {0};
  for(RN_RenderGraphCachedTexture *cached = hm_iter_next(&graph->cached_textures, &it); cached; cached = hm_iter_next(&graph->cached_textures, &it)){
    b32 is_used_this_build = cached->last_used_build == graph->build_count;
    if(is_used_this_build){
      arr_push_copy(used, cached);
    }else{
      arr_push_copy(unused, cached);
    }
  }
  for(i64 i = 0; i < unused.count; ++i){
    RN_RenderGraphCachedTexture *cached = arr_get(unused, i);
    i64 begin = cached->key.heap_offset;
    i64 end   = begin + cached->heap_size;
    b32 is_overwritten = false;
    for(i64 j = 0; j < used.count; ++j){
      RN_RenderGraphCachedTexture *used_cached = arr_get(used, j);
      i64 used_begin = used_cached->key.heap_offset;
      i64 used_end   = used_begin + used_cached->heap_size;
      b32 bytes_overlap = begin < used_end && used_begin < end;
      is_overwritten = is_overwritten || bytes_overlap;
    }
    b32 is_unused_too_long = graph->build_count - cached->last_used_build > rn_g_render_graph_free_unused_texture_after_frames;
    if(is_overwritten || is_unused_too_long){
      rn_render_graph_cached_texture_remove(renderer, graph, cached);
    }
  }
  scratch_end(s);
}

internal void
rn_render_graph_pass_use(RN_RenderGraphPass *pass, RN_RenderGraphResource resource, RN_RenderGraphUseKind use_kind)
{
  RN_RenderGraphUseInfo use_info = rn_render_graph_use_infos[pass->kind][use_kind];
  b32 is_allowed_use = use_info.access.stage_flags != RB_StageBit_None;
  Assert(is_allowed_use, "Pass {} can't use a resource as use kind {}", fmt_str8(pass->name), fmt_int(use_kind));

  RN_RenderGraphPassUse *use = NULL;
  for EachIn(i, pass->uses){
    RN_RenderGraphPassUse *existing = &arr_get(pass->uses, i);
    if(existing->resource.h == resource.h){
      use = existing;
      break;
    }
  }
  b32 is_first_use_of_resource = (use == NULL);
  if(is_first_use_of_resource){
    use = arr_push_copy(pass->uses, (RN_RenderGraphPassUse){
      .resource = resource,
      .order    = use_info.order,
    });
  }else{
    RN_RenderGraphOrderFlags write_order      = (use->order | use_info.order) & RN_RenderGraphOrderBit_Write;
    RN_RenderGraphOrderFlags concurrent_order = use->order & use_info.order & RN_RenderGraphOrderBit_Concurrent;
    use->order = write_order | concurrent_order;
  }
  use->access.stage_flags  |= use_info.access.stage_flags;
  use->access.access_flags |= use_info.access.access_flags;
  use->texture_usage_flags |= use_info.texture_usage_flags;
}

internal void
rn_render_graph_use_declared_assert(RN_RenderGraph *graph, RN_RenderGraphResource resource)
{
  b32 is_executing = graph->executing_pass_index >= 0;
  if(!is_executing){
    return;
  }
  RN_RenderGraphPass *pass = &arr_get(graph->passes, graph->executing_pass_index);
  b32 is_declared = false;
  for(i64 i = 0; i < pass->uses.count; ++i){
    RN_RenderGraphPassUse *use = &arr_get(pass->uses, i);
    is_declared = is_declared || use->resource.h == resource.h;
  }
  RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, resource);
  Assert(is_declared, "Pass {} didn't declare a use of {}", fmt_str8(pass->name), fmt_str8(data->desc.name));
}

////////////////////////////////////////////////////////////////
/// RN_RENDER_GRAPH

internal b32
rn_render_graph_resource_valid(RN_RenderGraphResource resource)
{
  return(resource.h != 0);
}

internal void
rn_render_graph_init(RN_RenderGraph *graph)
{
  MemoryZeroStruct(graph);
  graph->arena = arena_create(
    .reserve_size = rn_g_render_graph_arena_size_b,
    .name         = str8("Render graph"));

  i64 use_max = cast(i64)rn_g_render_graph_pass_max * RN_RENDER_GRAPH_USES_PER_PASS_MAX;
  slc_init(graph->arena, &graph->pass_uses, use_max);
  arr_init(graph->arena, &graph->passes, rn_g_render_graph_pass_max);
  arr_init(graph->arena, &graph->resources, rn_g_render_graph_resource_max);
  arr_init(graph->arena, &graph->timeline_entries, use_max);
  arr_init(graph->arena, &graph->batch_barriers, rn_g_render_graph_pass_max);
  hm_init(graph->arena, &graph->cached_textures, rn_g_render_graph_cached_texture_max, HM_HASHEQ(RN_RenderGraphCachedTextureKey, rn_render_graph_cached_texture_key_hasheq));
  graph->executing_pass_index = -1;
}

internal void
rn_render_graph_shutdown(RN_RenderCtx *renderer, RN_RenderGraph *graph)
{
  HashMapIter it = {0};
  for(RN_RenderGraphCachedTexture *cached = hm_iter_next(&graph->cached_textures, &it); cached; cached = hm_iter_next(&graph->cached_textures, &it)){
    rn_render_graph_cached_texture_destroy(renderer, cached);
  }
  if(RB_HANDLE_VALID(graph->transient_heap)){
    rn_texture_heap_destroy(renderer, graph->transient_heap);
  }
  arena_destroy(graph->arena);
  MemoryZeroStruct(graph);
}

internal void
rn_render_graph_begin(RN_RenderGraph *graph)
{
  graph->build_count            += 1;
  graph->passes.count            = 0;
  graph->resources.count         = 0;
  graph->timeline_entries.count  = 0;
  graph->batch_barriers.count    = 0;
  MemoryZeroStruct(&graph->current_build_last_access);
}

internal RN_RenderGraphResource
rn_render_graph_texture_add(RN_RenderGraph *graph, RB_TextureDesc *desc)
{
  Assert(desc->texture_usage_flags == RB_TextureUsageBit_Default, "Render graph texture {} sets usage flags; they come from its uses", fmt_str8(desc->debug_name));
  RN_RenderGraphResourceDesc resource_desc = {
    .name         = desc->debug_name,
    .kind         = RN_RenderGraphResourceKind_Transient,
    .texture_desc = *desc,
  };
  RN_RenderGraphResource resource = rn_render_graph_resource_add(graph, &resource_desc);
  return(resource);
}

internal RN_RenderGraphResource
rn_render_graph_texture_import(RN_RenderGraph *graph, String8 name, RN_RenderGraphTexture texture)
{
  RN_RenderGraphResourceDesc resource_desc = {
    .name    = name,
    .kind    = RN_RenderGraphResourceKind_Imported,
    .texture = texture,
  };
  RN_RenderGraphResource resource = rn_render_graph_resource_add(graph, &resource_desc);
  return(resource);
}

internal RN_RenderGraphPass *
rn_render_graph_pass_add(RN_RenderGraph *graph, RN_RenderGraphPassDesc *desc)
{
  i64 pass_index = graph->passes.count;
  RN_RenderGraphPass *pass = arr_push_copy(graph->passes, (RN_RenderGraphPass){
    .name   = desc->name,
    .kind   = desc->kind,
    .record = desc->record,
    .module = desc->module,
    .uses   = {
      .capacity = RN_RENDER_GRAPH_USES_PER_PASS_MAX,
      .data     = &slc_get(graph->pass_uses, pass_index * RN_RENDER_GRAPH_USES_PER_PASS_MAX),
    },
  });
  // (jd) 0 initialized resources are read and if not resource was specified (0)
  // we skip adding it
  for EachIndex(i ,RN_RENDER_GRAPH_USES_PER_PASS_MAX){
    RN_RenderGraphPassUseDesc use_desc = desc->uses[i];
    b32 has_resource = rn_render_graph_resource_valid(use_desc.resource);
    if(has_resource){
      rn_render_graph_pass_use(pass, use_desc.resource, use_desc.use_kind);
    }
  }
  return(pass);
}

// As early as possible: a pass goes in the batch after the latest one it depends on, batch 0 without
// dependencies, so a later pass can land in an earlier batch than passes recorded before it. Runs once per begin
internal void
rn_render_graph_compile(RN_RenderGraph *graph)
{
  b32 is_already_compiled = graph->batch_barriers.count > 0;
  Assert(!is_already_compiled, "Render graph compiled twice without a begin");

  for(i64 pass_index = 0; pass_index < graph->passes.count; ++pass_index){
    RN_RenderGraphPass *pass = &arr_get(graph->passes, pass_index);

    i64 batch = 0;
    for(i64 i = 0; i < pass->uses.count; ++i){
      RN_RenderGraphPassUse      *use  = &arr_get(pass->uses, i);
      RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, use->resource);
      i64 dependency_batch = rn_render_graph_dependency_batch(graph, data, use);
      batch = Max(batch, dependency_batch + 1);
    }
    pass->batch_index = batch;
    for(i64 i = graph->batch_barriers.count; i <= batch; ++i){
      RN_RenderGraphBarrier barrier = {0};
      arr_push_copy(graph->batch_barriers, barrier);
    }

    for(i64 i = 0; i < pass->uses.count; ++i){
      RN_RenderGraphPassUse      *use  = &arr_get(pass->uses, i);
      RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, use->resource);
      rn_render_graph_timeline_append(graph, data, use, batch);
      data->desc.texture_desc.texture_usage_flags |= use->texture_usage_flags;
    }
  }

  RN_RenderGraphAccess first_use_access = {0};
  for(i64 i = 0; i < graph->timeline_entries.count; ++i){
    RN_RenderGraphTimelineEntry *entry = &arr_get(graph->timeline_entries, i);
    b32 is_first_entry = entry->previous_timeline_entry_index < 0;
    if(is_first_entry){
      first_use_access.stage_flags  |= entry->access.stage_flags;
      first_use_access.access_flags |= entry->access.access_flags;
      continue;
    }
    RN_RenderGraphTimelineEntry *previous = &arr_get(graph->timeline_entries, entry->previous_timeline_entry_index);
    RN_RenderGraphBarrier       *barrier  = &arr_get(graph->batch_barriers, entry->first_batch_index);
    barrier->before.stage_flags  |= previous->access.stage_flags;
    barrier->before.access_flags |= previous->access.access_flags & RN_RenderGraphAccessMask_Write;
    barrier->after.stage_flags   |= entry->access.stage_flags;
    barrier->after.access_flags  |= entry->access.access_flags;
  }

  b32 has_previous_execution = graph->previous_execution_last_access.stage_flags != 0;
  if(has_previous_execution && graph->batch_barriers.count > 0){
    RN_RenderGraphBarrier *barrier = &arr_first(graph->batch_barriers);
    barrier->before.stage_flags  |= graph->previous_execution_last_access.stage_flags;
    barrier->before.access_flags |= graph->previous_execution_last_access.access_flags;
    barrier->after.stage_flags   |= first_use_access.stage_flags;
    barrier->after.access_flags  |= first_use_access.access_flags;
  }

  for(i64 i = 0; i < graph->resources.count; ++i){
    RN_RenderGraphResourceData *data = &arr_get(graph->resources, i);
    if(data->last_timeline_entry_index < 0){
      continue;
    }
    RN_RenderGraphTimelineEntry *first_entry = &arr_get(graph->timeline_entries, data->first_timeline_entry_index);
    RN_RenderGraphTimelineEntry *entry       = &arr_get(graph->timeline_entries, data->last_timeline_entry_index);
    data->first_batch_index = first_entry->first_batch_index;
    data->last_batch_index  = entry->last_batch_index;
    graph->current_build_last_access.stage_flags  |= entry->access.stage_flags;
    graph->current_build_last_access.access_flags |= entry->access.access_flags & RN_RenderGraphAccessMask_Write;
  }
}

// Placement order: longest lifetime first, then largest first
internal b32
rn_render_graph_placed_before(RN_RenderGraphResourceData *a, RN_RenderGraphResourceData *b)
{
  i64 a_lifetime = a->last_batch_index - a->first_batch_index;
  i64 b_lifetime = b->last_batch_index - b->first_batch_index;
  b32 is_longer                 = a_lifetime > b_lifetime;
  b32 is_same_length_and_larger = a_lifetime == b_lifetime && a->heap_size_align.size > b->heap_size_align.size;
  return(is_longer || is_same_length_and_larger);
}

// Each used transient goes at the lowest offset no already placed transient with an overlapping
// lifetime covers; with aliasing off every pair overlaps. Needs heap_size_align set, returns the
// heap size the placement needs
internal i64
rn_render_graph_place(RN_RenderGraph *graph)
{
  Scratch s = scratch_begin(0, 0);
  Array(i64) placement_order = arr_create(s.arena, i64, graph->resources.count);
  for(i64 i = 0; i < graph->resources.count; ++i){
    RN_RenderGraphResourceData *data = &arr_get(graph->resources, i);
    b32 is_used_transient = rn_render_graph_resource_used_and_transient(data);
    if(!is_used_transient){
      continue;
    }
    arr_push_copy(placement_order, i);
    i64 index = placement_order.count - 1;
    for(; index > 0; index -= 1){
      i64 previous_resource_index = arr_get(placement_order, index - 1);
      RN_RenderGraphResourceData *previous = &arr_get(graph->resources, previous_resource_index);
      b32 goes_before_previous = rn_render_graph_placed_before(data, previous);
      if(!goes_before_previous){
        break;
      }
      arr_set(placement_order, index, previous_resource_index);
    }
    arr_set(placement_order, index, i);
  }

  i64 heap_size_needed = 0;
  for(i64 i = 0; i < placement_order.count; ++i){
    i64 resource_index = arr_get(placement_order, i);
    RN_RenderGraphResourceData *data = &arr_get(graph->resources, resource_index);
    i64 offset = 0;
    for(b32 is_offset_free = false; !is_offset_free;){
      is_offset_free = true;
      for(i64 j = 0; j < i; ++j){
        i64 placed_resource_index = arr_get(placement_order, j);
        RN_RenderGraphResourceData *placed = &arr_get(graph->resources, placed_resource_index);
        b32 is_lifetime_shared = data->first_batch_index <= placed->last_batch_index && placed->first_batch_index <= data->last_batch_index;
        b32 lifetimes_overlap  = !rn_g_render_graph_aliasing_enabled || is_lifetime_shared;
        i64 placed_end         = placed->heap_offset + placed->heap_size_align.size;
        b32 bytes_overlap      = offset < placed_end && placed->heap_offset < offset + data->heap_size_align.size;
        if(lifetimes_overlap && bytes_overlap){
          offset         = AlignPow2(placed_end, data->heap_size_align.align);
          is_offset_free = false;
        }
      }
    }
    data->heap_offset = offset;
    heap_size_needed  = Max(heap_size_needed, offset + data->heap_size_align.size);
  }

  for(i64 i = 0; i < placement_order.count; ++i){
    i64 resource_index = arr_get(placement_order, i);
    RN_RenderGraphResourceData *data = &arr_get(graph->resources, resource_index);
    data->is_aliased = false;
    for(i64 j = 0; j < placement_order.count; ++j){
      i64 other_resource_index = arr_get(placement_order, j);
      RN_RenderGraphResourceData *other = &arr_get(graph->resources, other_resource_index);
      i64 data_end      = data->heap_offset + data->heap_size_align.size;
      i64 other_end     = other->heap_offset + other->heap_size_align.size;
      b32 bytes_overlap = i != j && data->heap_offset < other_end && other->heap_offset < data_end;
      if(bytes_overlap){
        data->is_aliased = true;
      }
    }
  }
  scratch_end(s);
  return(heap_size_needed);
}

// Transients reuse the cached texture with the same description and heap offset.
// The heap is recreated, with every cached texture, when it's too small or has been under half used
// for more than rn_g_render_graph_shrink_heap_after_frames frames
internal void
rn_render_graph_realize(RN_RenderCtx *renderer, RN_RenderGraph *graph)
{
  i64 unaliased_size = 0;
  for(i64 i = 0; i < graph->resources.count; ++i){
    RN_RenderGraphResourceData *data = &arr_get(graph->resources, i);
    b32 is_used_transient = rn_render_graph_resource_used_and_transient(data);
    if(!is_used_transient){
      continue;
    }
    data->heap_size_align = rb_texture_size_align(renderer->device, &data->desc.texture_desc);
    unaliased_size        = AlignPow2(unaliased_size, data->heap_size_align.align) + data->heap_size_align.size;
  }
  i64 heap_size_needed = rn_render_graph_place(graph);

  b32 is_heap_too_small = heap_size_needed > graph->transient_heap_size;
  b32 is_heap_underused = heap_size_needed < graph->transient_heap_size / 2;
  if(is_heap_underused){
    graph->transient_heap_underused_build_count += 1;
  }else{
    graph->transient_heap_underused_build_count = 0;
  }
  b32 is_underused_too_long = graph->transient_heap_underused_build_count > rn_g_render_graph_shrink_heap_after_frames;
  if(is_heap_too_small || is_underused_too_long){
    rn_render_graph_cached_textures_remove_all(renderer, graph);
    if(RB_HANDLE_VALID(graph->transient_heap)){
      rn_texture_heap_destroy(renderer, graph->transient_heap);
    }
    MemoryZeroStruct(&graph->transient_heap);
    graph->transient_heap_size                  = 0;
    graph->transient_heap_underused_build_count = 0;
    if(heap_size_needed > 0){
      graph->transient_heap      = rn_texture_heap_create(renderer, heap_size_needed);
      graph->transient_heap_size = heap_size_needed;
    }
    log_info("Render graph transient heap: {} ({} without aliasing)", fmt_mem_size(cast(u64)heap_size_needed), fmt_mem_size(cast(u64)unaliased_size));
  }

  for(i64 i = 0; i < graph->resources.count; ++i){
    RN_RenderGraphResourceData *data = &arr_get(graph->resources, i);
    b32 is_used_transient = rn_render_graph_resource_used_and_transient(data);
    if(!is_used_transient){
      continue;
    }
    RN_RenderGraphCachedTextureKey key = {
      .desc        = data->desc.texture_desc,
      .heap_offset = data->heap_offset,
    };
    key.desc.debug_name = str8();

    RN_RenderGraphCachedTexture *cached = hm_get(&graph->cached_textures, key);
    b32 is_new_texture = cached == NULL;
    if(is_new_texture){
      Assert(hm_count(&graph->cached_textures) < rn_g_render_graph_cached_texture_max, "Too many cached render graph textures ({})", fmt_uint(rn_g_render_graph_cached_texture_max));
      HashMapNode *node = SLL_STACK_POP_NEXT(graph->cached_texture_free_nodes, header.next);
      if(node == NULL){
        node = hm_entry_alloc(graph->arena, &graph->cached_textures);
      }
      cached            = hm_insert(&graph->cached_textures, key, node);
      cached->key       = key;
      cached->heap_size = data->heap_size_align.size;
      cached->texture   = rn_texture_create_placed(renderer, &data->desc.texture_desc, graph->transient_heap, data->heap_offset);
      b32 is_render_target = DOT_BITS_MATCH(data->desc.texture_desc.texture_usage_flags, RB_TextureUsageBit_RenderTarget);
      if(is_render_target){
        RB_RenderViewDesc render_view_desc = {0};
        cached->render_view = rn_render_view_create(renderer, cached->texture.handle, render_view_desc);
      }
    }
    b32 was_unused_last_build = cached->last_used_build + 1 != graph->build_count;
    b32 shared_bytes_recently = data->is_aliased || cached->was_aliased_in_last_used_build;
    data->needs_initialize    = cast(b8)(is_new_texture || was_unused_last_build || shared_bytes_recently);

    cached->last_used_build                = graph->build_count;
    cached->was_aliased_in_last_used_build = data->is_aliased;
    data->desc.texture = (RN_RenderGraphTexture){
      .texture      = cached->texture.handle,
      .render_view  = cached->render_view,
      .sampled_slot = cached->texture.slot,
    };
  }

  rn_render_graph_cached_textures_remove_stale(renderer, graph);
}

internal void
rn_render_graph_execute(RN_RenderGraph *graph, RN_FrameRecordCtx *record, RN_RenderGraphBlackboard *blackboard)
{
  Scratch s = scratch_begin(0, 0);
  RB_CommandList cmd = record->cmd;
  Array(RB_Texture) textures_to_initialize = arr_create(s.arena, RB_Texture, graph->resources.count);
  for(i64 batch = 0; batch < graph->batch_barriers.count; ++batch){
    RN_RenderGraphBarrier *barrier = &arr_get(graph->batch_barriers, batch);
    b32 needs_barrier = barrier->before.stage_flags != 0;
    if(needs_barrier){
      rb_cmd_list_barrier(cmd, barrier->before.stage_flags, barrier->before.access_flags, barrier->after.stage_flags, barrier->after.access_flags);
    }
    textures_to_initialize.count = 0;
    for(i64 i = 0; i < graph->resources.count; ++i){
      RN_RenderGraphResourceData *data = &arr_get(graph->resources, i);
      b32 lifetime_starts_in_batch = rn_render_graph_resource_used_and_transient(data) && data->first_batch_index == batch;
      if(lifetime_starts_in_batch && data->needs_initialize){
        arr_push_copy(textures_to_initialize, data->desc.texture.texture);
      }
    }
    rb_cmd_list_texture_initialize(cmd, textures_to_initialize.data, cast(u32)textures_to_initialize.count);
    for(i64 i = 0; i < graph->passes.count; ++i){
      RN_RenderGraphPass *pass = &arr_get(graph->passes, i);
      if(pass->batch_index != batch){
        continue;
      }
      graph->executing_pass_index = i;
      SourceLocation location = SourceLocation();
      String8        func     = DOT_FUNC;
      rn_gpu_profile_begin(record, pass->name, location, func);
      pass->record(record, graph, blackboard, pass->module);
      rn_gpu_profile_end(record);
    }
  }
  graph->executing_pass_index           = -1;
  graph->previous_execution_last_access = graph->current_build_last_access;
  scratch_end(s);
}

internal RB_RenderView
rn_render_graph_render_view(RN_RenderGraph *graph, RN_RenderGraphResource resource)
{
  rn_render_graph_use_declared_assert(graph, resource);
  RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, resource);
  return(data->desc.texture.render_view);
}

internal RN_TextureSlot
rn_render_graph_sampled_slot(RN_RenderGraph *graph, RN_RenderGraphResource resource)
{
  rn_render_graph_use_declared_assert(graph, resource);
  RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, resource);
  return(data->desc.texture.sampled_slot);
}

////////////////////////////////////////////////////////////////
/// RN_RENDER_GRAPH_TESTS

internal RN_RenderGraphResource
rn_render_graph_test_texture_add(RN_RenderGraph *graph, String8 name, RB_FormatKind format)
{
  RB_TextureDesc desc = {0};
  desc.dimension_kind = RB_TextureDimensionKind_2D;
  desc.format_kind    = format;
  desc.width          = 16;
  desc.height         = 16;
  desc.depth          = 1;
  desc.array_layers   = 1;
  desc.mip_levels     = 1;
  desc.debug_name     = name;
  RN_RenderGraphResource resource = rn_render_graph_texture_add(graph, &desc);
  return(resource);
}

DOT_TEST_SUITE(rn_render_graph_tests)
{
  DOT_TestResults test = {0};
  RN_RenderGraph graph = {0};
  rn_render_graph_init(&graph);

  // The engine's current frame: every pass depends on the one before it
  {
    rn_render_graph_begin(&graph);
    RN_RenderGraphResource shadow_map   = rn_render_graph_test_texture_add(&graph, str8("Shadow map"), RB_FormatKind_D32_Float);
    RN_RenderGraphResource depth        = rn_render_graph_test_texture_add(&graph, str8("Depth"), RB_FormatKind_D32_Float);
    RN_RenderGraphResource output_color = rn_render_graph_test_texture_add(&graph, str8("Output color"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphTexture  swapchain_texture = {0};
    RN_RenderGraphResource swapchain         = rn_render_graph_texture_import(&graph, str8("Swapchain"), swapchain_texture);

    RN_RenderGraphPass *shadow = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Shadow"),
      .kind = RN_RenderGraphPassKind_Raster,
      .uses = { { shadow_map, RN_RenderGraphUseKind_DepthTarget } },
    });
    RN_RenderGraphPass *opaque = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Opaque"),
      .kind = RN_RenderGraphPassKind_Raster,
      .uses = {
        { output_color, RN_RenderGraphUseKind_ColorTarget },
        { depth,        RN_RenderGraphUseKind_DepthTarget },
        { shadow_map,   RN_RenderGraphUseKind_Read },
      },
    });
    RN_RenderGraphPass *clouds = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Clouds"),
      .kind = RN_RenderGraphPassKind_Raster,
      .uses = {
        { output_color, RN_RenderGraphUseKind_ColorTarget },
        { depth,        RN_RenderGraphUseKind_Read },
      },
    });
    RN_RenderGraphPass *tonemap = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Tonemap"),
      .kind = RN_RenderGraphPassKind_Raster,
      .uses = {
        { output_color, RN_RenderGraphUseKind_Read },
        { swapchain,    RN_RenderGraphUseKind_ColorTarget },
      },
    });
    RN_RenderGraphPass *ui = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("UI"),
      .kind = RN_RenderGraphPassKind_Raster,
      .uses = { { swapchain, RN_RenderGraphUseKind_ColorTarget } },
    });
    rn_render_graph_compile(&graph);

    b32 batches_in_order = shadow->batch_index == 0 && opaque->batch_index == 1 && clouds->batch_index == 2 && tonemap->batch_index == 3 && ui->batch_index == 4;
    DOT_TEST_CHECK(test, "Chain gets one batch per pass", batches_in_order && graph.batch_barriers.count == 5);
    RN_RenderGraphBarrier *first_build_start = &arr_get(graph.batch_barriers, 0);
    DOT_TEST_CHECK(test, "First build has no barrier before batch 0", first_build_start->before.stage_flags == 0);

    RN_RenderGraphBarrier *after_shadow = &arr_get(graph.batch_barriers, 1);
    DOT_TEST_CHECK(test, "Shadow write -> opaque read",
      after_shadow->before.stage_flags == RB_StageBit_DepthStencilTests
      && after_shadow->before.access_flags == RB_AccessBit_DepthStencilWrite
      && DOT_BITS_MATCH(after_shadow->after.stage_flags, RB_StageBit_Fragment)
      && DOT_BITS_MATCH(after_shadow->after.access_flags, RB_AccessBit_ShaderRead));

    RN_RenderGraphBarrier *after_opaque = &arr_get(graph.batch_barriers, 2);
    DOT_TEST_CHECK(test, "Opaque writes -> clouds color and depth read",
      after_opaque->before.stage_flags == (RB_StageBit_ColorOutput | RB_StageBit_DepthStencilTests)
      && after_opaque->before.access_flags == (RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilWrite)
      && DOT_BITS_MATCH(after_opaque->after.access_flags,RB_AccessBit_ColorWrite | RB_AccessBit_ShaderRead));

    RN_RenderGraphResourceData *output_color_data = rn_render_graph_resource_data(&graph, output_color);
    RN_RenderGraphResourceData *shadow_map_data   = rn_render_graph_resource_data(&graph, shadow_map);
    DOT_TEST_CHECK(test, "Color target use makes a render target", output_color_data->desc.texture_desc.texture_usage_flags == RB_TextureUsageBit_RenderTarget);
    DOT_TEST_CHECK(test, "Depth target use makes a render target", shadow_map_data->desc.texture_desc.texture_usage_flags == RB_TextureUsageBit_RenderTarget);

    // Pretend it ran, the next build waits on its last uses first
    graph.previous_execution_last_access = graph.current_build_last_access;
    rn_render_graph_begin(&graph);
    depth        = rn_render_graph_test_texture_add(&graph, str8("Depth"), RB_FormatKind_D32_Float);
    output_color = rn_render_graph_test_texture_add(&graph, str8("Output color"), RB_FormatKind_Rgba8_Unorm);
    rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Opaque"),
      .kind = RN_RenderGraphPassKind_Raster,
      .uses = {
        { output_color, RN_RenderGraphUseKind_ColorTarget },
        { depth,        RN_RenderGraphUseKind_DepthTarget },
      },
    });
    rn_render_graph_compile(&graph);
    RN_RenderGraphBarrier *frame_start = &arr_get(graph.batch_barriers, 0);
    DOT_TEST_CHECK(test, "Next build waits on the previous one's last uses",
      DOT_BITS_MATCH(frame_start->before.stage_flags, RB_StageBit_ColorOutput | RB_StageBit_Fragment)
      && DOT_BITS_MATCH(frame_start->before.access_flags, RB_AccessBit_ColorWrite)
      && DOT_BITS_MATCH(frame_start->after.stage_flags,RB_StageBit_DepthStencilTests | RB_StageBit_ColorOutput));
    MemoryZeroStruct(&graph.previous_execution_last_access);
  }

  // Independent passes share a batch, and a later independent pass moves into an earlier batch
  {
    rn_render_graph_begin(&graph);
    RN_RenderGraphResource a = rn_render_graph_test_texture_add(&graph, str8("A"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource b = rn_render_graph_test_texture_add(&graph, str8("B"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource c = rn_render_graph_test_texture_add(&graph, str8("C"), RB_FormatKind_Rgba8_Unorm);

    RN_RenderGraphPass *write_a = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Write A"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { a, RN_RenderGraphUseKind_Write } },
    });
    RN_RenderGraphPass *write_b = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Write B"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { b, RN_RenderGraphUseKind_Write } },
    });
    RN_RenderGraphPass *rewrite_a = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Rewrite A"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { a, RN_RenderGraphUseKind_Write } },
    });
    RN_RenderGraphPass *write_c = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Write C"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { c, RN_RenderGraphUseKind_Write } },
    });
    rn_render_graph_compile(&graph);

    DOT_TEST_CHECK(test, "Independent passes share a batch", write_a->batch_index == 0 && write_b->batch_index == 0);
    DOT_TEST_CHECK(test, "Write after write starts a batch", rewrite_a->batch_index == 1);
    DOT_TEST_CHECK(test, "Later independent pass goes in batch 0", write_c->batch_index == 0 && graph.batch_barriers.count == 2);

    RN_RenderGraphResourceData *a_data = rn_render_graph_resource_data(&graph, a);
    DOT_TEST_CHECK(test, "Compute write makes a storage texture", a_data->desc.texture_desc.texture_usage_flags == RB_TextureUsageBit_Compute);
    RN_RenderGraphBarrier *after_write_a = &arr_get(graph.batch_barriers, 1);
    DOT_TEST_CHECK(test, "Write after write barrier",
      after_write_a->before.stage_flags == RB_StageBit_Compute
      && after_write_a->before.access_flags == RB_AccessBit_ShaderWrite
      && after_write_a->after.access_flags == RB_AccessBit_ShaderWrite);
  }

  // The blog's two chains: recording order needs 3 batches, as early as possible 2
  {
    rn_render_graph_begin(&graph);
    RN_RenderGraphResource gbuffer    = rn_render_graph_test_texture_add(&graph, str8("GBuffer"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource light_list = rn_render_graph_test_texture_add(&graph, str8("Light list"), RB_FormatKind_Rgba8_Unorm);

    RN_RenderGraphPass *gbuf = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("GBuf"),
      .kind = RN_RenderGraphPassKind_Raster,
      .uses = { { gbuffer, RN_RenderGraphUseKind_ColorTarget } },
    });
    RN_RenderGraphPass *ao = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("AO"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { gbuffer, RN_RenderGraphUseKind_Read } },
    });
    RN_RenderGraphPass *cull = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Cull"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { light_list, RN_RenderGraphUseKind_Write } },
    });
    RN_RenderGraphPass *shadow = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Shadow"),
      .kind = RN_RenderGraphPassKind_Raster,
      .uses = { { light_list, RN_RenderGraphUseKind_Read } },
    });
    rn_render_graph_compile(&graph);

    b32 chain_heads_in_batch_0 = gbuf->batch_index == 0 && cull->batch_index == 0;
    b32 chain_tails_in_batch_1 = ao->batch_index == 1 && shadow->batch_index == 1;
    DOT_TEST_CHECK(test, "Two chains take 2 batches", chain_heads_in_batch_0 && chain_tails_in_batch_1 && graph.batch_barriers.count == 2);
    RN_RenderGraphBarrier *after_chain_heads = &arr_get(graph.batch_barriers, 1);
    DOT_TEST_CHECK(test, "One barrier covers both chains",
      after_chain_heads->before.stage_flags == (RB_StageBit_ColorOutput | RB_StageBit_Compute)
      && after_chain_heads->before.access_flags == (RB_AccessBit_ColorWrite | RB_AccessBit_ShaderWrite));
  }

  // The blog's deferred frame: recording order needs 7 batches, as early as possible 5, the length
  // of its longest chain GBuf -> AO -> Denoise -> Light -> Post
  {
    rn_render_graph_begin(&graph);
    RN_RenderGraphResource light_list  = rn_render_graph_test_texture_add(&graph, str8("Light list"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource shadow_maps = rn_render_graph_test_texture_add(&graph, str8("Shadow maps"), RB_FormatKind_D32_Float);
    RN_RenderGraphResource froxels     = rn_render_graph_test_texture_add(&graph, str8("Froxels"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource gbuffer     = rn_render_graph_test_texture_add(&graph, str8("GBuffer"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource ao          = rn_render_graph_test_texture_add(&graph, str8("AO"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource ao_denoised = rn_render_graph_test_texture_add(&graph, str8("AO denoised"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource hdr         = rn_render_graph_test_texture_add(&graph, str8("HDR"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource final_color = rn_render_graph_test_texture_add(&graph, str8("Final color"), RB_FormatKind_Rgba8_Unorm);

    RN_RenderGraphPass *cull = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Cull"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { light_list, RN_RenderGraphUseKind_Write } },
    });
    RN_RenderGraphPass *shadow = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Shadow"),
      .kind = RN_RenderGraphPassKind_Raster,
      .uses = {
        { light_list,  RN_RenderGraphUseKind_Read },
        { shadow_maps, RN_RenderGraphUseKind_DepthTarget },
      },
    });
    RN_RenderGraphPass *vol = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Vol"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = {
        { light_list,  RN_RenderGraphUseKind_Read },
        { shadow_maps, RN_RenderGraphUseKind_Read },
        { froxels,     RN_RenderGraphUseKind_Write },
      },
    });
    RN_RenderGraphPass *gbuf = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("GBuf"),
      .kind = RN_RenderGraphPassKind_Raster,
      .uses = { { gbuffer, RN_RenderGraphUseKind_ColorTarget } },
    });
    RN_RenderGraphPass *ao_pass = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("AO"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = {
        { gbuffer, RN_RenderGraphUseKind_Read },
        { ao,      RN_RenderGraphUseKind_Write },
      },
    });
    RN_RenderGraphPass *denoise = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Denoise"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = {
        { ao,          RN_RenderGraphUseKind_Read },
        { gbuffer,     RN_RenderGraphUseKind_Read },
        { ao_denoised, RN_RenderGraphUseKind_Write },
      },
    });
    RN_RenderGraphPass *light = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Light"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = {
        { gbuffer,     RN_RenderGraphUseKind_Read },
        { ao_denoised, RN_RenderGraphUseKind_Read },
        { light_list,  RN_RenderGraphUseKind_Read },
        { shadow_maps, RN_RenderGraphUseKind_Read },
        { hdr,         RN_RenderGraphUseKind_Write },
      },
    });
    RN_RenderGraphPass *post = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Post"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = {
        { hdr,         RN_RenderGraphUseKind_Read },
        { froxels,     RN_RenderGraphUseKind_Read },
        { final_color, RN_RenderGraphUseKind_Write },
      },
    });
    rn_render_graph_compile(&graph);

    b32 batch_0_matches = cull->batch_index == 0 && gbuf->batch_index == 0;
    b32 batch_1_matches = shadow->batch_index == 1 && ao_pass->batch_index == 1;
    b32 batch_2_matches = vol->batch_index == 2 && denoise->batch_index == 2;
    b32 batch_3_matches = light->batch_index == 3;
    b32 batch_4_matches = post->batch_index == 4;
    DOT_TEST_CHECK(test, "Deferred frame takes 5 batches",
      batch_0_matches && batch_1_matches && batch_2_matches && batch_3_matches && batch_4_matches && graph.batch_barriers.count == 5);
    RN_RenderGraphBarrier *before_batch_2 = &arr_get(graph.batch_barriers, 2);
    RN_RenderGraphBarrier *before_batch_3 = &arr_get(graph.batch_barriers, 3);
    DOT_TEST_CHECK(test, "Shadow map read group gets its barrier before its first reader",
      DOT_BITS_MATCH(before_batch_2->before.stage_flags, RB_StageBit_DepthStencilTests)
      && DOT_BITS_MATCH(before_batch_2->before.access_flags, RB_AccessBit_DepthStencilWrite));
    DOT_TEST_CHECK(test, "Light waits only on Denoise",
      before_batch_3->before.stage_flags == RB_StageBit_Compute
      && before_batch_3->before.access_flags == RB_AccessBit_ShaderWrite);
  }

  // Reads group: they share a batch, and the next write waits on all of them without a memory dependency
  {
    rn_render_graph_begin(&graph);
    RN_RenderGraphResource x = rn_render_graph_test_texture_add(&graph, str8("X"), RB_FormatKind_Rgba8_Unorm);

    rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Write"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { x, RN_RenderGraphUseKind_Write } },
    });
    RN_RenderGraphPass *read_compute = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Read compute"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { x, RN_RenderGraphUseKind_Read } },
    });
    RN_RenderGraphPass *read_copy = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Read copy"),
      .kind = RN_RenderGraphPassKind_Copy,
      .uses = { { x, RN_RenderGraphUseKind_Read } },
    });
    RN_RenderGraphPass *rewrite = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Rewrite"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { x, RN_RenderGraphUseKind_Write } },
    });
    rn_render_graph_compile(&graph);

    DOT_TEST_CHECK(test, "Reads share a batch", read_compute->batch_index == 1 && read_copy->batch_index == 1);
    DOT_TEST_CHECK(test, "Write after the read group", rewrite->batch_index == 2);
    DOT_TEST_CHECK(test, "Read group is one timeline entry", graph.timeline_entries.count == 3);
    RN_RenderGraphBarrier *after_reads = &arr_get(graph.batch_barriers, 2);
    DOT_TEST_CHECK(test, "Write after reads waits on every reader, no memory dependency",
      after_reads->before.stage_flags == (RB_StageBit_Compute | RB_StageBit_Transfer)
      && after_reads->before.access_flags == RB_AccessBit_None);
  }

  // Concurrent writers group like reads; uses of one resource in one pass merge
  {
    rn_render_graph_begin(&graph);
    RN_RenderGraphResource x = rn_render_graph_test_texture_add(&graph, str8("X"), RB_FormatKind_Rgba8_Unorm);

    RN_RenderGraphPass *first = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("First"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { x, RN_RenderGraphUseKind_WriteConcurrent } },
    });
    RN_RenderGraphPass *second = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Second"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { x, RN_RenderGraphUseKind_WriteConcurrent } },
    });
    RN_RenderGraphPass *read_write = rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Read write"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = {
        { x, RN_RenderGraphUseKind_Read },
        { x, RN_RenderGraphUseKind_WriteConcurrent },
      },
    });
    rn_render_graph_compile(&graph);

    DOT_TEST_CHECK(test, "Concurrent writers share a batch", first->batch_index == 0 && second->batch_index == 0);
    DOT_TEST_CHECK(test, "Read and concurrent write in one pass is one plain write", read_write->uses.count == 1 && arr_get(read_write->uses, 0).order == RN_RenderGraphOrderMask_Write);
    DOT_TEST_CHECK(test, "Plain write after concurrent group", read_write->batch_index == 1);
  }

  // Lifetimes and placement: a chain A -> B -> C -> D, where each texture only lives while its
  // producer and consumer run, needs two slots of memory with aliasing and four without
  {
    rn_render_graph_begin(&graph);
    RN_RenderGraphResource a = rn_render_graph_test_texture_add(&graph, str8("A"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource b = rn_render_graph_test_texture_add(&graph, str8("B"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource c = rn_render_graph_test_texture_add(&graph, str8("C"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource d = rn_render_graph_test_texture_add(&graph, str8("D"), RB_FormatKind_Rgba8_Unorm);
    RN_RenderGraphResource unused = rn_render_graph_test_texture_add(&graph, str8("Unused"), RB_FormatKind_Rgba8_Unorm);

    rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("Write A"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = { { a, RN_RenderGraphUseKind_Write } },
    });
    rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("A to B"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = {
        { a, RN_RenderGraphUseKind_Read },
        { b, RN_RenderGraphUseKind_Write },
      },
    });
    rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("B to C"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = {
        { b, RN_RenderGraphUseKind_Read },
        { c, RN_RenderGraphUseKind_Write },
      },
    });
    rn_render_graph_pass_add(&graph, &(RN_RenderGraphPassDesc){
      .name = str8("C to D"),
      .kind = RN_RenderGraphPassKind_Compute,
      .uses = {
        { c, RN_RenderGraphUseKind_Read },
        { d, RN_RenderGraphUseKind_Write },
      },
    });
    rn_render_graph_compile(&graph);

    RN_RenderGraphResourceData *a_data = rn_render_graph_resource_data(&graph, a);
    RN_RenderGraphResourceData *b_data = rn_render_graph_resource_data(&graph, b);
    RN_RenderGraphResourceData *c_data = rn_render_graph_resource_data(&graph, c);
    RN_RenderGraphResourceData *d_data = rn_render_graph_resource_data(&graph, d);
    RN_RenderGraphResourceData *unused_data = rn_render_graph_resource_data(&graph, unused);
    b32 a_lifetime_matches = a_data->first_batch_index == 0 && a_data->last_batch_index == 1;
    b32 b_lifetime_matches = b_data->first_batch_index == 1 && b_data->last_batch_index == 2;
    b32 c_lifetime_matches = c_data->first_batch_index == 2 && c_data->last_batch_index == 3;
    b32 d_lifetime_matches = d_data->first_batch_index == 3 && d_data->last_batch_index == 3;
    DOT_TEST_CHECK(test, "Lifetimes run from first to last use", a_lifetime_matches && b_lifetime_matches && c_lifetime_matches && d_lifetime_matches);

    SizeAlign size_align = { .size = 1024, .align = 256 };
    a_data->heap_size_align = size_align;
    b_data->heap_size_align = size_align;
    c_data->heap_size_align = size_align;
    d_data->heap_size_align = size_align;
    i64 aliased_size = rn_render_graph_place(&graph);
    DOT_TEST_CHECK(test, "Aliasing packs the chain into two slots",
      aliased_size == 2048 && a_data->heap_offset == 0 && b_data->heap_offset == 1024 && c_data->heap_offset == 0 && d_data->heap_offset == 1024);
    DOT_TEST_CHECK(test, "Unused transients aren't placed", !rn_render_graph_resource_used_and_transient(unused_data));
    DOT_TEST_CHECK(test, "Textures sharing bytes are aliased", a_data->is_aliased && b_data->is_aliased && c_data->is_aliased && d_data->is_aliased);

    b32 aliasing_was_enabled = rn_g_render_graph_aliasing_enabled;
    rn_g_render_graph_aliasing_enabled = false;
    i64 unaliased_size = rn_render_graph_place(&graph);
    rn_g_render_graph_aliasing_enabled = aliasing_was_enabled;
    DOT_TEST_CHECK(test, "Aliasing off gives every texture its own bytes", unaliased_size == 4096);
    DOT_TEST_CHECK(test, "Aliasing off leaves nothing aliased", !a_data->is_aliased && !b_data->is_aliased && !c_data->is_aliased && !d_data->is_aliased);
  }

  rn_render_graph_shutdown(NULL, &graph);
  return(test);
}
