DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_arena_size_b, DOT_MB(4));
DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_pass_max, 64);
DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_resource_max, 64);
DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_cached_texture_max, 64);
DOT_SETTING(u32,"RenderGraph", rn_g_render_graph_unused_builds_max, 60);
DOT_SETTING(b32,"RenderGraph", rn_g_render_graph_aliasing_enabled, true);
DOT_SETTING(u32,"RenderGraph", rn_g_render_graph_heap_shrink_builds, 300);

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
    b32 is_known_resource = rn_render_graph_resource_valid(resource) && resource.h <= cast(u64)graph->resource_count;
    Assert(is_known_resource, "Unknown render graph resource {}", fmt_uint(resource.h));
    return(&graph->resources[resource.h - 1]);
}

internal RN_RenderGraphResource
rn_render_graph_resource_add(RN_RenderGraph *graph, RN_RenderGraphResourceData *data)
{
    Assert(graph->resource_count < rn_g_render_graph_resource_max, "Too many render graph resources ({})", fmt_uint(rn_g_render_graph_resource_max));
    Assert(data->name.size > 0 && data->name.size <= RN_RENDER_GRAPH_NAME_MAX, "Render graph resource names are 1 to {} bytes", fmt_int(RN_RENDER_GRAPH_NAME_MAX));
    for(i64 i = 0; i < graph->resource_count; ++i){
        b32 is_name_taken = str8_equal(graph->resources[i].name, data->name);
        Assert(!is_name_taken, "Render graph resource {} added twice", fmt_str8(data->name));
    }
    data->first_timeline_entry_index = -1;
    data->last_timeline_entry_index  = -1;
    graph->resources[graph->resource_count] = *data;
    graph->resource_count += 1;
    RN_RenderGraphResource resource = { .h = cast(u64)graph->resource_count };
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
    RN_RenderGraphTimelineEntry *last_entry = &graph->timeline_entries[data->last_timeline_entry_index];
    i64 dependency_entry = data->last_timeline_entry_index;
    b32 joins_last_entry = rn_render_graph_use_joins_entry(last_entry, use);
    if(joins_last_entry){
        dependency_entry = last_entry->previous_timeline_entry_index;
    }
    if(dependency_entry < 0){
        return(-1);
    }
    return(graph->timeline_entries[dependency_entry].last_batch_index);
}

internal void
rn_render_graph_timeline_append(RN_RenderGraph *graph, RN_RenderGraphResourceData *data, RN_RenderGraphPassUse *use, i64 batch)
{
    b32 joins_last_entry = data->last_timeline_entry_index >= 0 && rn_render_graph_use_joins_entry(&graph->timeline_entries[data->last_timeline_entry_index], use);
    if(joins_last_entry){
        RN_RenderGraphTimelineEntry *entry = &graph->timeline_entries[data->last_timeline_entry_index];
        entry->access.stage_flags  |= use->access.stage_flags;
        entry->access.access_flags |= use->access.access_flags;
        entry->first_batch_index = DOT_MIN(entry->first_batch_index, batch);
        entry->last_batch_index  = DOT_MAX(entry->last_batch_index, batch);
        return;
    }
    b32 is_first_entry = data->last_timeline_entry_index < 0;
    if(is_first_entry){
        data->first_timeline_entry_index = graph->timeline_entry_count;
    }
    RN_RenderGraphTimelineEntry *entry = &graph->timeline_entries[graph->timeline_entry_count];
    entry->previous_timeline_entry_index = data->last_timeline_entry_index;
    entry->access                        = use->access;
    entry->order                         = use->order;
    entry->first_batch_index             = batch;
    entry->last_batch_index              = batch;
    data->last_timeline_entry_index      = graph->timeline_entry_count;
    graph->timeline_entry_count         += 1;
}

internal b32
rn_render_graph_is_used_transient(RN_RenderGraphResourceData *data)
{
    b32 is_transient = data->kind == RN_RenderGraphResourceKind_Transient;
    b32 is_used      = data->first_timeline_entry_index >= 0;
    return(is_transient && is_used);
}

internal b32
rn_render_graph_texture_desc_equal(RB_TextureDesc *a, RB_TextureDesc *b)
{
    b32 is_match = a->dimension_kind == b->dimension_kind
        && a->format_kind         == b->format_kind
        && a->texture_usage_flags == b->texture_usage_flags
        && a->width               == b->width
        && a->height              == b->height
        && a->depth               == b->depth
        && a->array_layers        == b->array_layers
        && a->mip_levels          == b->mip_levels
        && a->is_format_mutable   == b->is_format_mutable;
    return(is_match);
}

internal void
rn_render_graph_cached_texture_destroy(RN_RenderCtx *renderer, RN_RenderGraphCachedTexture *cached)
{
    if(RB_HANDLE_VALID(cached->render_view)){
        rn_render_view_destroy(renderer, cached->render_view);
    }
    rn_texture_destroy(renderer, cached->texture);
    cached->render_view = (RB_RenderView){0};
    cached->texture     = (RN_Texture){0};
}

internal RN_RenderGraphCachedTexture *
rn_render_graph_cached_texture_find(RN_RenderGraph *graph, String8 name)
{
    for(i64 i = 0; i < graph->cached_texture_count; ++i){
        RN_RenderGraphCachedTexture *cached = &graph->cached_textures[i];
        String8 cached_name = str8_make(cached->name_storage, cast(u64)cached->name_size);
        if(str8_equal(cached_name, name)){
            return(cached);
        }
    }
    return(NULL);
}

internal void
rn_render_graph_use_declared_assert(RN_RenderGraph *graph, RN_RenderGraphResource resource)
{
    b32 is_executing = graph->executing_pass_index >= 0;
    if(!is_executing){
        return;
    }
    RN_RenderGraphPass *pass = &graph->passes[graph->executing_pass_index];
    b32 is_declared = false;
    for(i64 i = 0; i < pass->use_count; ++i){
        is_declared = is_declared || pass->uses[i].resource.h == resource.h;
    }
    RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, resource);
    Assert(is_declared, "Pass {} didn't declare a use of {}", fmt_str8(pass->name), fmt_str8(data->name));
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

    u64 entry_max = cast(u64)rn_g_render_graph_pass_max * RN_RENDER_GRAPH_USES_PER_PASS_MAX;
    graph->passes           = push_array(graph->arena, RN_RenderGraphPass, rn_g_render_graph_pass_max);
    graph->resources        = push_array(graph->arena, RN_RenderGraphResourceData, rn_g_render_graph_resource_max);
    graph->timeline_entries = push_array(graph->arena, RN_RenderGraphTimelineEntry, entry_max);
    graph->batch_barriers   = push_array(graph->arena, RN_RenderGraphBarrier, rn_g_render_graph_pass_max);
    graph->cached_textures  = push_array(graph->arena, RN_RenderGraphCachedTexture, rn_g_render_graph_cached_texture_max);
    graph->executing_pass_index = -1;
}

internal void
rn_render_graph_shutdown(RN_RenderCtx *renderer, RN_RenderGraph *graph)
{
    for(i64 i = 0; i < graph->cached_texture_count; ++i){
        rn_render_graph_cached_texture_destroy(renderer, &graph->cached_textures[i]);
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
    graph->build_count              += 1;
    graph->pass_count                = 0;
    graph->resource_count            = 0;
    graph->timeline_entry_count      = 0;
    graph->batch_count               = 0;
    graph->current_build_last_access = (RN_RenderGraphAccess){0};
}

internal RN_RenderGraphResource
rn_render_graph_texture_add(RN_RenderGraph *graph, RB_TextureDesc *desc)
{
    Assert(desc->texture_usage_flags == RB_TextureUsageBit_Default, "Render graph texture {} sets usage flags; they come from its uses", fmt_str8(desc->debug_name));
    RN_RenderGraphResourceData data = {
        .name = desc->debug_name,
        .kind = RN_RenderGraphResourceKind_Transient,
        .desc = *desc,
    };
    RN_RenderGraphResource resource = rn_render_graph_resource_add(graph, &data);
    return(resource);
}

internal RN_RenderGraphResource
rn_render_graph_texture_import(RN_RenderGraph *graph, String8 name, RN_RenderGraphTexture texture)
{
    RN_RenderGraphResourceData data = {
        .name    = name,
        .kind    = RN_RenderGraphResourceKind_Imported,
        .texture = texture,
    };
    RN_RenderGraphResource resource = rn_render_graph_resource_add(graph, &data);
    return(resource);
}

internal RN_RenderGraphPass *
rn_render_graph_pass_add(RN_RenderGraph *graph, String8 name, RN_RenderGraphPassKind kind, RN_RenderGraphRecordFn *record, void *module)
{
    Assert(graph->pass_count < rn_g_render_graph_pass_max, "Too many render graph passes ({})", fmt_uint(rn_g_render_graph_pass_max));
    RN_RenderGraphPass *pass = &graph->passes[graph->pass_count];
    MemoryZeroStruct(pass);
    pass->name   = name;
    pass->kind   = kind;
    pass->record = record;
    pass->module = module;
    graph->pass_count += 1;
    return(pass);
}

internal void
rn_render_graph_pass_use(RN_RenderGraphPass *pass, RN_RenderGraphResource resource, RN_RenderGraphUseKind use_kind)
{
    Assert(rn_render_graph_resource_valid(resource), "Pass {} uses no resource", fmt_str8(pass->name));
    RN_RenderGraphUseInfo use_info = rn_render_graph_use_infos[pass->kind][use_kind];
    b32 is_allowed_use = use_info.access.stage_flags != RB_StageBit_None;
    Assert(is_allowed_use, "Pass {} can't use a resource as use kind {}", fmt_str8(pass->name), fmt_int(use_kind));

    RN_RenderGraphPassUse *use = NULL;
    for(i64 i = 0; i < pass->use_count; ++i){
        if(pass->uses[i].resource.h == resource.h){
            use = &pass->uses[i];
        }
    }
    b32 is_first_use_of_resource = use == NULL;
    if(is_first_use_of_resource){
        Assert(pass->use_count < RN_RENDER_GRAPH_USES_PER_PASS_MAX, "Pass {} uses more than {} resources", fmt_str8(pass->name), fmt_int(RN_RENDER_GRAPH_USES_PER_PASS_MAX));
        use = &pass->uses[pass->use_count];
        pass->use_count += 1;
        MemoryZeroStruct(use);
        use->resource = resource;
        use->order    = use_info.order;
    }else{
        RN_RenderGraphOrderFlags write_order      = (use->order | use_info.order) & RN_RenderGraphOrderBit_Write;
        RN_RenderGraphOrderFlags concurrent_order = use->order & use_info.order & RN_RenderGraphOrderBit_Concurrent;
        use->order = write_order | concurrent_order;
    }
    use->access.stage_flags  |= use_info.access.stage_flags;
    use->access.access_flags |= use_info.access.access_flags;
    use->texture_usage_flags |= use_info.texture_usage_flags;
}

// As early as possible: a pass goes in the batch after the latest one it depends on, batch 0 without
// dependencies, so a later pass can land in an earlier batch than passes recorded before it
internal void
rn_render_graph_compile(RN_RenderGraph *graph)
{
    for(i64 i = 0; i < graph->resource_count; ++i){
        graph->resources[i].first_timeline_entry_index = -1;
        graph->resources[i].last_timeline_entry_index  = -1;
    }
    graph->timeline_entry_count = 0;
    graph->batch_count          = 0;

    for(i64 pass_index = 0; pass_index < graph->pass_count; ++pass_index){
        RN_RenderGraphPass *pass = &graph->passes[pass_index];

        i64 batch = 0;
        for(i64 i = 0; i < pass->use_count; ++i){
            RN_RenderGraphPassUse      *use  = &pass->uses[i];
            RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, use->resource);
            i64 dependency_batch = rn_render_graph_dependency_batch(graph, data, use);
            batch = DOT_MAX(batch, dependency_batch + 1);
        }
        pass->batch_index  = batch;
        graph->batch_count = DOT_MAX(graph->batch_count, batch + 1);

        for(i64 i = 0; i < pass->use_count; ++i){
            RN_RenderGraphPassUse      *use  = &pass->uses[i];
            RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, use->resource);
            rn_render_graph_timeline_append(graph, data, use, batch);
            data->desc.texture_usage_flags |= use->texture_usage_flags;
        }
    }

    for(i64 i = 0; i < graph->batch_count; ++i){
        graph->batch_barriers[i] = (RN_RenderGraphBarrier){0};
    }
    RN_RenderGraphAccess first_use_access = {0};
    for(i64 i = 0; i < graph->timeline_entry_count; ++i){
        RN_RenderGraphTimelineEntry *entry = &graph->timeline_entries[i];
        b32 is_first_entry = entry->previous_timeline_entry_index < 0;
        if(is_first_entry){
            first_use_access.stage_flags  |= entry->access.stage_flags;
            first_use_access.access_flags |= entry->access.access_flags;
            continue;
        }
        RN_RenderGraphTimelineEntry *previous = &graph->timeline_entries[entry->previous_timeline_entry_index];
        RN_RenderGraphBarrier       *barrier  = &graph->batch_barriers[entry->first_batch_index];
        barrier->before.stage_flags  |= previous->access.stage_flags;
        barrier->before.access_flags |= previous->access.access_flags & RN_RenderGraphAccessMask_Write;
        barrier->after.stage_flags   |= entry->access.stage_flags;
        barrier->after.access_flags  |= entry->access.access_flags;
    }

    b32 has_previous_execution = graph->previous_execution_last_access.stage_flags != 0;
    if(has_previous_execution && graph->batch_count > 0){
        RN_RenderGraphBarrier *barrier = &graph->batch_barriers[0];
        barrier->before.stage_flags  |= graph->previous_execution_last_access.stage_flags;
        barrier->before.access_flags |= graph->previous_execution_last_access.access_flags;
        barrier->after.stage_flags   |= first_use_access.stage_flags;
        barrier->after.access_flags  |= first_use_access.access_flags;
    }

    graph->current_build_last_access = (RN_RenderGraphAccess){0};
    for(i64 i = 0; i < graph->resource_count; ++i){
        RN_RenderGraphResourceData *data = &graph->resources[i];
        if(data->last_timeline_entry_index < 0){
            continue;
        }
        RN_RenderGraphTimelineEntry *first_entry = &graph->timeline_entries[data->first_timeline_entry_index];
        RN_RenderGraphTimelineEntry *entry       = &graph->timeline_entries[data->last_timeline_entry_index];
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
    i64 *placement_order       = push_array(s.arena, i64, cast(u64)graph->resource_count);
    i64  placement_order_count = 0;
    for(i64 i = 0; i < graph->resource_count; ++i){
        RN_RenderGraphResourceData *data = &graph->resources[i];
        b32 is_used_transient = rn_render_graph_is_used_transient(data);
        if(!is_used_transient){
            continue;
        }
        i64 index = placement_order_count;
        while(index > 0){
            RN_RenderGraphResourceData *previous = &graph->resources[placement_order[index - 1]];
            b32 goes_before_previous = rn_render_graph_placed_before(data, previous);
            if(!goes_before_previous){
                break;
            }
            placement_order[index] = placement_order[index - 1];
            index -= 1;
        }
        placement_order[index] = i;
        placement_order_count += 1;
    }

    i64 heap_size_needed = 0;
    for(i64 i = 0; i < placement_order_count; ++i){
        RN_RenderGraphResourceData *data = &graph->resources[placement_order[i]];
        i64 offset         = 0;
        b32 is_offset_free = false;
        while(!is_offset_free){
            is_offset_free = true;
            for(i64 j = 0; j < i; ++j){
                RN_RenderGraphResourceData *placed = &graph->resources[placement_order[j]];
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
        heap_size_needed  = DOT_MAX(heap_size_needed, offset + data->heap_size_align.size);
    }

    for(i64 i = 0; i < placement_order_count; ++i){
        RN_RenderGraphResourceData *data = &graph->resources[placement_order[i]];
        data->is_aliased = false;
        for(i64 j = 0; j < placement_order_count; ++j){
            RN_RenderGraphResourceData *other = &graph->resources[placement_order[j]];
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

// Transients reuse the cached texture of the same name while its description and heap offset match.
// The heap is recreated, with every cached texture, when it's too small or has been under half used
// for rn_g_render_graph_heap_shrink_builds builds
internal void
rn_render_graph_realize(RN_RenderCtx *renderer, RN_RenderGraph *graph)
{
    i64 unaliased_size = 0;
    for(i64 i = 0; i < graph->resource_count; ++i){
        RN_RenderGraphResourceData *data = &graph->resources[i];
        b32 is_used_transient = rn_render_graph_is_used_transient(data);
        if(!is_used_transient){
            continue;
        }
        data->heap_size_align = rb_texture_size_align(renderer->device, &data->desc);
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
    b32 is_underused_too_long = graph->transient_heap_underused_build_count > rn_g_render_graph_heap_shrink_builds;
    if(is_heap_too_small || is_underused_too_long){
        for(i64 i = 0; i < graph->cached_texture_count; ++i){
            rn_render_graph_cached_texture_destroy(renderer, &graph->cached_textures[i]);
        }
        graph->cached_texture_count = 0;
        if(RB_HANDLE_VALID(graph->transient_heap)){
            rn_texture_heap_destroy(renderer, graph->transient_heap);
        }
        graph->transient_heap                       = (RB_TextureHeap){0};
        graph->transient_heap_size                  = 0;
        graph->transient_heap_underused_build_count = 0;
        if(heap_size_needed > 0){
            graph->transient_heap      = rn_texture_heap_create(renderer, heap_size_needed);
            graph->transient_heap_size = heap_size_needed;
        }
        log_info("Render graph transient heap: {} ({} without aliasing)", fmt_mem_size(cast(u64)heap_size_needed), fmt_mem_size(cast(u64)unaliased_size));
    }

    for(i64 i = 0; i < graph->resource_count; ++i){
        RN_RenderGraphResourceData *data = &graph->resources[i];
        b32 is_used_transient = rn_render_graph_is_used_transient(data);
        if(!is_used_transient){
            continue;
        }
        RB_TextureDesc desc = data->desc;
        desc.debug_name = str8();

        RN_RenderGraphCachedTexture *cached = rn_render_graph_cached_texture_find(graph, data->name);
        b32 is_cached      = cached != NULL;
        b32 cached_matches = is_cached && rn_render_graph_texture_desc_equal(&cached->desc, &desc) && cached->heap_offset == data->heap_offset;
        if(is_cached && !cached_matches){
            rn_render_graph_cached_texture_destroy(renderer, cached);
        }
        if(!is_cached){
            Assert(graph->cached_texture_count < rn_g_render_graph_cached_texture_max, "Too many cached render graph textures ({})", fmt_uint(rn_g_render_graph_cached_texture_max));
            cached = &graph->cached_textures[graph->cached_texture_count];
            graph->cached_texture_count += 1;
            MemoryZeroStruct(cached);
            MemoryCopy(cached->name_storage, data->name.str, cast(u64)data->name.size);
            cached->name_size = data->name.size;
        }
        if(!cached_matches){
            RB_TextureDesc create_desc = data->desc;
            cached->desc        = desc;
            cached->heap_offset = data->heap_offset;
            cached->texture     = rn_texture_create_placed(renderer, &create_desc, graph->transient_heap, data->heap_offset);
            b32 is_render_target = DOT_BITS_MATCH(desc.texture_usage_flags, RB_TextureUsageBit_RenderTarget);
            if(is_render_target){
                cached->render_view = rn_render_view_create(renderer, cached->texture.handle, (RB_RenderViewDesc){0});
            }
        }
        b32 is_new_texture        = !cached_matches;
        b32 was_unused_last_build = cached->last_used_build + 1 != graph->build_count;
        b32 shared_bytes_recently = data->is_aliased || cached->was_aliased_in_last_used_build;
        data->needs_initialize    = cast(b8)(is_new_texture || was_unused_last_build || shared_bytes_recently);

        cached->last_used_build                = graph->build_count;
        cached->was_aliased_in_last_used_build = data->is_aliased;
        data->texture = (RN_RenderGraphTexture){
            .texture      = cached->texture.handle,
            .render_view  = cached->render_view,
            .sampled_slot = cached->texture.slot,
        };
    }

    for(i64 i = 0; i < graph->cached_texture_count; ++i){
        RN_RenderGraphCachedTexture *cached = &graph->cached_textures[i];
        b32 is_unused_too_long = graph->build_count - cached->last_used_build > rn_g_render_graph_unused_builds_max;
        if(is_unused_too_long){
            rn_render_graph_cached_texture_destroy(renderer, cached);
            SWAP_REMOVE_AT(graph->cached_textures, &graph->cached_texture_count, i);
            i -= 1;
        }
    }
}

internal void
rn_render_graph_execute(RN_RenderGraph *graph, RN_FrameRecordCtx *record, RN_RenderGraphBlackboard *blackboard)
{
    Scratch s = scratch_begin(0, 0);
    RB_CommandList cmd = record->cmd;
    RB_Texture *textures_to_initialize = push_array(s.arena, RB_Texture, cast(u64)graph->resource_count);
    for(i64 batch = 0; batch < graph->batch_count; ++batch){
        RN_RenderGraphBarrier *barrier = &graph->batch_barriers[batch];
        b32 needs_barrier = barrier->before.stage_flags != 0;
        if(needs_barrier){
            rb_cmd_list_barrier(cmd, barrier->before.stage_flags, barrier->before.access_flags, barrier->after.stage_flags, barrier->after.access_flags);
        }
        i64 texture_to_initialize_count = 0;
        for(i64 i = 0; i < graph->resource_count; ++i){
            RN_RenderGraphResourceData *data = &graph->resources[i];
            b32 lifetime_starts_in_batch = rn_render_graph_is_used_transient(data) && data->first_batch_index == batch;
            if(lifetime_starts_in_batch && data->needs_initialize){
                textures_to_initialize[texture_to_initialize_count] = data->texture.texture;
                texture_to_initialize_count += 1;
            }
        }
        rb_cmd_list_texture_initialize(cmd, textures_to_initialize, cast(u32)texture_to_initialize_count);
        for(i64 i = 0; i < graph->pass_count; ++i){
            RN_RenderGraphPass *pass = &graph->passes[i];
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
    return(data->texture.render_view);
}

internal RN_TextureSlot
rn_render_graph_sampled_slot(RN_RenderGraph *graph, RN_RenderGraphResource resource)
{
    rn_render_graph_use_declared_assert(graph, resource);
    RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, resource);
    return(data->texture.sampled_slot);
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
        RN_RenderGraphResource swapchain    = rn_render_graph_texture_import(&graph, str8("Swapchain"), (RN_RenderGraphTexture){0});

        RN_RenderGraphPass *shadow = rn_render_graph_pass_add(&graph, str8("Shadow"), RN_RenderGraphPassKind_Raster, NULL, NULL);
        rn_render_graph_pass_use(shadow, shadow_map, RN_RenderGraphUseKind_DepthTarget);
        RN_RenderGraphPass *opaque = rn_render_graph_pass_add(&graph, str8("Opaque"), RN_RenderGraphPassKind_Raster, NULL, NULL);
        rn_render_graph_pass_use(opaque, output_color, RN_RenderGraphUseKind_ColorTarget);
        rn_render_graph_pass_use(opaque, depth, RN_RenderGraphUseKind_DepthTarget);
        rn_render_graph_pass_use(opaque, shadow_map, RN_RenderGraphUseKind_Read);
        RN_RenderGraphPass *clouds = rn_render_graph_pass_add(&graph, str8("Clouds"), RN_RenderGraphPassKind_Raster, NULL, NULL);
        rn_render_graph_pass_use(clouds, output_color, RN_RenderGraphUseKind_ColorTarget);
        rn_render_graph_pass_use(clouds, depth, RN_RenderGraphUseKind_Read);
        RN_RenderGraphPass *tonemap = rn_render_graph_pass_add(&graph, str8("Tonemap"), RN_RenderGraphPassKind_Raster, NULL, NULL);
        rn_render_graph_pass_use(tonemap, output_color, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(tonemap, swapchain, RN_RenderGraphUseKind_ColorTarget);
        RN_RenderGraphPass *ui = rn_render_graph_pass_add(&graph, str8("UI"), RN_RenderGraphPassKind_Raster, NULL, NULL);
        rn_render_graph_pass_use(ui, swapchain, RN_RenderGraphUseKind_ColorTarget);
        rn_render_graph_compile(&graph);

        b32 batches_in_order = shadow->batch_index == 0 && opaque->batch_index == 1 && clouds->batch_index == 2 && tonemap->batch_index == 3 && ui->batch_index == 4;
        DOT_TEST_CHECK(test, "Chain gets one batch per pass", batches_in_order && graph.batch_count == 5);
        DOT_TEST_CHECK(test, "First build has no barrier before batch 0", graph.batch_barriers[0].before.stage_flags == 0);

        RN_RenderGraphBarrier *after_shadow = &graph.batch_barriers[1];
        DOT_TEST_CHECK(test, "Shadow write -> opaque read",
            after_shadow->before.stage_flags == RB_StageBit_DepthStencilTests
            && after_shadow->before.access_flags == RB_AccessBit_DepthStencilWrite
            && DOT_BITS_MATCH(after_shadow->after.stage_flags, RB_StageBit_Fragment)
            && DOT_BITS_MATCH(after_shadow->after.access_flags, RB_AccessBit_ShaderRead));

        RN_RenderGraphBarrier *after_opaque = &graph.batch_barriers[2];
        DOT_TEST_CHECK(test, "Opaque writes -> clouds color and depth read",
            after_opaque->before.stage_flags == (RB_StageBit_ColorOutput | RB_StageBit_DepthStencilTests)
            && after_opaque->before.access_flags == (RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilWrite)
            && DOT_BITS_MATCH(after_opaque->after.access_flags,RB_AccessBit_ColorWrite | RB_AccessBit_ShaderRead));

        RN_RenderGraphResourceData *output_color_data = rn_render_graph_resource_data(&graph, output_color);
        RN_RenderGraphResourceData *shadow_map_data   = rn_render_graph_resource_data(&graph, shadow_map);
        DOT_TEST_CHECK(test, "Color target use makes a render target", output_color_data->desc.texture_usage_flags == RB_TextureUsageBit_RenderTarget);
        DOT_TEST_CHECK(test, "Depth target use makes a render target", shadow_map_data->desc.texture_usage_flags == RB_TextureUsageBit_RenderTarget);

        // Pretend it ran, the next build waits on its last uses first
        graph.previous_execution_last_access = graph.current_build_last_access;
        rn_render_graph_compile(&graph);
        RN_RenderGraphBarrier *frame_start = &graph.batch_barriers[0];
        DOT_TEST_CHECK(test, "Next build waits on the previous one's last uses",
            DOT_BITS_MATCH(frame_start->before.stage_flags, RB_StageBit_ColorOutput | RB_StageBit_Fragment)
            && DOT_BITS_MATCH(frame_start->before.access_flags, RB_AccessBit_ColorWrite)
            && DOT_BITS_MATCH(frame_start->after.stage_flags,RB_StageBit_DepthStencilTests | RB_StageBit_ColorOutput));
        graph.previous_execution_last_access = (RN_RenderGraphAccess){0};
    }

    // Independent passes share a batch, and a later independent pass moves into an earlier batch
    {
        rn_render_graph_begin(&graph);
        RN_RenderGraphResource a = rn_render_graph_test_texture_add(&graph, str8("A"), RB_FormatKind_Rgba8_Unorm);
        RN_RenderGraphResource b = rn_render_graph_test_texture_add(&graph, str8("B"), RB_FormatKind_Rgba8_Unorm);
        RN_RenderGraphResource c = rn_render_graph_test_texture_add(&graph, str8("C"), RB_FormatKind_Rgba8_Unorm);

        RN_RenderGraphPass *write_a = rn_render_graph_pass_add(&graph, str8("Write A"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(write_a, a, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *write_b = rn_render_graph_pass_add(&graph, str8("Write B"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(write_b, b, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *rewrite_a = rn_render_graph_pass_add(&graph, str8("Rewrite A"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(rewrite_a, a, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *write_c = rn_render_graph_pass_add(&graph, str8("Write C"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(write_c, c, RN_RenderGraphUseKind_Write);
        rn_render_graph_compile(&graph);

        DOT_TEST_CHECK(test, "Independent passes share a batch", write_a->batch_index == 0 && write_b->batch_index == 0);
        DOT_TEST_CHECK(test, "Write after write starts a batch", rewrite_a->batch_index == 1);
        DOT_TEST_CHECK(test, "Later independent pass goes in batch 0", write_c->batch_index == 0 && graph.batch_count == 2);

        RN_RenderGraphResourceData *a_data = rn_render_graph_resource_data(&graph, a);
        DOT_TEST_CHECK(test, "Compute write makes a storage texture", a_data->desc.texture_usage_flags == RB_TextureUsageBit_Compute);
        DOT_TEST_CHECK(test, "Write after write barrier",
            graph.batch_barriers[1].before.stage_flags == RB_StageBit_Compute
            && graph.batch_barriers[1].before.access_flags == RB_AccessBit_ShaderWrite
            && graph.batch_barriers[1].after.access_flags == RB_AccessBit_ShaderWrite);
    }

    // The blog's two chains: recording order needs 3 batches, as early as possible 2
    {
        rn_render_graph_begin(&graph);
        RN_RenderGraphResource gbuffer    = rn_render_graph_test_texture_add(&graph, str8("GBuffer"), RB_FormatKind_Rgba8_Unorm);
        RN_RenderGraphResource light_list = rn_render_graph_test_texture_add(&graph, str8("Light list"), RB_FormatKind_Rgba8_Unorm);

        RN_RenderGraphPass *gbuf = rn_render_graph_pass_add(&graph, str8("GBuf"), RN_RenderGraphPassKind_Raster, NULL, NULL);
        rn_render_graph_pass_use(gbuf, gbuffer, RN_RenderGraphUseKind_ColorTarget);
        RN_RenderGraphPass *ao = rn_render_graph_pass_add(&graph, str8("AO"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(ao, gbuffer, RN_RenderGraphUseKind_Read);
        RN_RenderGraphPass *cull = rn_render_graph_pass_add(&graph, str8("Cull"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(cull, light_list, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *shadow = rn_render_graph_pass_add(&graph, str8("Shadow"), RN_RenderGraphPassKind_Raster, NULL, NULL);
        rn_render_graph_pass_use(shadow, light_list, RN_RenderGraphUseKind_Read);
        rn_render_graph_compile(&graph);

        b32 chain_heads_in_batch_0 = gbuf->batch_index == 0 && cull->batch_index == 0;
        b32 chain_tails_in_batch_1 = ao->batch_index == 1 && shadow->batch_index == 1;
        DOT_TEST_CHECK(test, "Two chains take 2 batches", chain_heads_in_batch_0 && chain_tails_in_batch_1 && graph.batch_count == 2);
        DOT_TEST_CHECK(test, "One barrier covers both chains",
            graph.batch_barriers[1].before.stage_flags == (RB_StageBit_ColorOutput | RB_StageBit_Compute)
            && graph.batch_barriers[1].before.access_flags == (RB_AccessBit_ColorWrite | RB_AccessBit_ShaderWrite));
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

        RN_RenderGraphPass *cull = rn_render_graph_pass_add(&graph, str8("Cull"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(cull, light_list, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *shadow = rn_render_graph_pass_add(&graph, str8("Shadow"), RN_RenderGraphPassKind_Raster, NULL, NULL);
        rn_render_graph_pass_use(shadow, light_list, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(shadow, shadow_maps, RN_RenderGraphUseKind_DepthTarget);
        RN_RenderGraphPass *vol = rn_render_graph_pass_add(&graph, str8("Vol"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(vol, light_list, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(vol, shadow_maps, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(vol, froxels, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *gbuf = rn_render_graph_pass_add(&graph, str8("GBuf"), RN_RenderGraphPassKind_Raster, NULL, NULL);
        rn_render_graph_pass_use(gbuf, gbuffer, RN_RenderGraphUseKind_ColorTarget);
        RN_RenderGraphPass *ao_pass = rn_render_graph_pass_add(&graph, str8("AO"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(ao_pass, gbuffer, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(ao_pass, ao, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *denoise = rn_render_graph_pass_add(&graph, str8("Denoise"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(denoise, ao, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(denoise, gbuffer, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(denoise, ao_denoised, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *light = rn_render_graph_pass_add(&graph, str8("Light"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(light, gbuffer, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(light, ao_denoised, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(light, light_list, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(light, shadow_maps, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(light, hdr, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *post = rn_render_graph_pass_add(&graph, str8("Post"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(post, hdr, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(post, froxels, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(post, final_color, RN_RenderGraphUseKind_Write);
        rn_render_graph_compile(&graph);

        b32 batch_0_matches = cull->batch_index == 0 && gbuf->batch_index == 0;
        b32 batch_1_matches = shadow->batch_index == 1 && ao_pass->batch_index == 1;
        b32 batch_2_matches = vol->batch_index == 2 && denoise->batch_index == 2;
        b32 batch_3_matches = light->batch_index == 3;
        b32 batch_4_matches = post->batch_index == 4;
        DOT_TEST_CHECK(test, "Deferred frame takes 5 batches",
            batch_0_matches && batch_1_matches && batch_2_matches && batch_3_matches && batch_4_matches && graph.batch_count == 5);
        DOT_TEST_CHECK(test, "Shadow map read group gets its barrier before its first reader",
            DOT_BITS_MATCH(graph.batch_barriers[2].before.stage_flags, RB_StageBit_DepthStencilTests)
            && DOT_BITS_MATCH(graph.batch_barriers[2].before.access_flags, RB_AccessBit_DepthStencilWrite));
        DOT_TEST_CHECK(test, "Light waits only on Denoise",
            graph.batch_barriers[3].before.stage_flags == RB_StageBit_Compute
            && graph.batch_barriers[3].before.access_flags == RB_AccessBit_ShaderWrite);
    }

    // Reads group: they share a batch, and the next write waits on all of them without a memory dependency
    {
        rn_render_graph_begin(&graph);
        RN_RenderGraphResource x = rn_render_graph_test_texture_add(&graph, str8("X"), RB_FormatKind_Rgba8_Unorm);

        RN_RenderGraphPass *write = rn_render_graph_pass_add(&graph, str8("Write"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(write, x, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *read_compute = rn_render_graph_pass_add(&graph, str8("Read compute"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(read_compute, x, RN_RenderGraphUseKind_Read);
        RN_RenderGraphPass *read_copy = rn_render_graph_pass_add(&graph, str8("Read copy"), RN_RenderGraphPassKind_Copy, NULL, NULL);
        rn_render_graph_pass_use(read_copy, x, RN_RenderGraphUseKind_Read);
        RN_RenderGraphPass *rewrite = rn_render_graph_pass_add(&graph, str8("Rewrite"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(rewrite, x, RN_RenderGraphUseKind_Write);
        rn_render_graph_compile(&graph);

        DOT_TEST_CHECK(test, "Reads share a batch", read_compute->batch_index == 1 && read_copy->batch_index == 1);
        DOT_TEST_CHECK(test, "Write after the read group", rewrite->batch_index == 2);
        DOT_TEST_CHECK(test, "Read group is one timeline entry", graph.timeline_entry_count == 3);
        DOT_TEST_CHECK(test, "Write after reads waits on every reader, no memory dependency",
            graph.batch_barriers[2].before.stage_flags == (RB_StageBit_Compute | RB_StageBit_Transfer)
            && graph.batch_barriers[2].before.access_flags == RB_AccessBit_None);
    }

    // Concurrent writers group like reads; uses of one resource in one pass merge
    {
        rn_render_graph_begin(&graph);
        RN_RenderGraphResource x = rn_render_graph_test_texture_add(&graph, str8("X"), RB_FormatKind_Rgba8_Unorm);

        RN_RenderGraphPass *first = rn_render_graph_pass_add(&graph, str8("First"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(first, x, RN_RenderGraphUseKind_WriteConcurrent);
        RN_RenderGraphPass *second = rn_render_graph_pass_add(&graph, str8("Second"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(second, x, RN_RenderGraphUseKind_WriteConcurrent);
        RN_RenderGraphPass *read_write = rn_render_graph_pass_add(&graph, str8("Read write"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(read_write, x, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(read_write, x, RN_RenderGraphUseKind_WriteConcurrent);
        rn_render_graph_compile(&graph);

        DOT_TEST_CHECK(test, "Concurrent writers share a batch", first->batch_index == 0 && second->batch_index == 0);
        DOT_TEST_CHECK(test, "Read and concurrent write in one pass is one plain write", read_write->use_count == 1 && read_write->uses[0].order == RN_RenderGraphOrderMask_Write);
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

        RN_RenderGraphPass *write_a = rn_render_graph_pass_add(&graph, str8("Write A"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(write_a, a, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *a_to_b = rn_render_graph_pass_add(&graph, str8("A to B"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(a_to_b, a, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(a_to_b, b, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *b_to_c = rn_render_graph_pass_add(&graph, str8("B to C"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(b_to_c, b, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(b_to_c, c, RN_RenderGraphUseKind_Write);
        RN_RenderGraphPass *c_to_d = rn_render_graph_pass_add(&graph, str8("C to D"), RN_RenderGraphPassKind_Compute, NULL, NULL);
        rn_render_graph_pass_use(c_to_d, c, RN_RenderGraphUseKind_Read);
        rn_render_graph_pass_use(c_to_d, d, RN_RenderGraphUseKind_Write);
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
        DOT_TEST_CHECK(test, "Unused transients aren't placed", !rn_render_graph_is_used_transient(unused_data));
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
