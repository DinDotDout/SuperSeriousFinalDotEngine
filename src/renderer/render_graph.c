DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_arena_size_b, DOT_MB(4));
DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_pass_max, 64);
DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_resource_max, 64);
DOT_BOOT_SETTING(u32,"RenderGraph", rn_g_render_graph_cached_texture_max, 64);
DOT_SETTING(u32,"RenderGraph", rn_g_render_graph_unused_builds_max, 60);

#define RN_RenderGraphUseInfoLit_Read(stage_mask)                   { .access = { .stages = (stage_mask), .access = RB_AccessBit_ShaderRead } }
#define RN_RenderGraphUseInfoLit_Write(stage_mask)                  { .access = { .stages = (stage_mask), .access = RB_AccessBit_ShaderWrite }, .order = RN_RenderGraphOrderMask_Write, .texture_usage = RB_TextureUsageBit_Compute }
#define RN_RenderGraphUseInfoLit_WriteConcurrent(stage_mask)        { .access = { .stages = (stage_mask), .access = RB_AccessBit_ShaderWrite }, .order = RN_RenderGraphOrderMask_Concurrent, .texture_usage = RB_TextureUsageBit_Compute }
#define RN_RenderGraphUseInfoLit_ColorTarget                        { .access = { .stages = RB_StageBit_ColorOutput, .access = RN_RenderGraphAccessMask_ColorTarget }, .order = RN_RenderGraphOrderMask_Write, .texture_usage = RB_TextureUsageBit_RenderTarget }
#define RN_RenderGraphUseInfoLit_DepthTarget                        { .access = { .stages = RB_StageBit_DepthStencilTests, .access = RN_RenderGraphAccessMask_DepthTarget }, .order = RN_RenderGraphOrderMask_Write, .texture_usage = RB_TextureUsageBit_RenderTarget }
#define RN_RenderGraphUseInfoLit_DepthTargetReadOnly                { .access = { .stages = RB_StageBit_DepthStencilTests, .access = RB_AccessBit_DepthStencilRead }, .texture_usage = RB_TextureUsageBit_RenderTarget }
#define RN_RenderGraphUseInfoLit_DrawInput(stage_mask, access_mask) { .access = { .stages = (stage_mask), .access = (access_mask) } }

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
        [RN_RenderGraphUseKind_Read]                = { .access = { .stages = RB_StageBit_Transfer, .access = RB_AccessBit_TransferRead } },
        [RN_RenderGraphUseKind_Write]               = { .access = { .stages = RB_StageBit_Transfer, .access = RB_AccessBit_TransferWrite }, .order = RN_RenderGraphOrderMask_Write },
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
    data->last_entry_index = -1;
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
    if(data->last_entry_index < 0){
        return(-1);
    }
    RN_RenderGraphTimelineEntry *last_entry = &graph->entries[data->last_entry_index];
    i64 dependency_entry = data->last_entry_index;
    b32 joins_last_entry = rn_render_graph_use_joins_entry(last_entry, use);
    if(joins_last_entry){
        dependency_entry = last_entry->previous_entry_index;
    }
    if(dependency_entry < 0){
        return(-1);
    }
    return(graph->entries[dependency_entry].last_batch_index);
}

internal void
rn_render_graph_timeline_append(RN_RenderGraph *graph, RN_RenderGraphResourceData *data, RN_RenderGraphPassUse *use, i64 batch)
{
    b32 joins_last_entry = data->last_entry_index >= 0 && rn_render_graph_use_joins_entry(&graph->entries[data->last_entry_index], use);
    if(joins_last_entry){
        RN_RenderGraphTimelineEntry *entry = &graph->entries[data->last_entry_index];
        entry->access.stages |= use->access.stages;
        entry->access.access |= use->access.access;
        entry->first_batch_index = DOT_MIN(entry->first_batch_index, batch);
        entry->last_batch_index  = DOT_MAX(entry->last_batch_index, batch);
        return;
    }
    RN_RenderGraphTimelineEntry *entry = &graph->entries[graph->entry_count];
    entry->previous_entry_index = data->last_entry_index;
    entry->access               = use->access;
    entry->order                = use->order;
    entry->first_batch_index    = batch;
    entry->last_batch_index     = batch;
    data->last_entry_index      = graph->entry_count;
    graph->entry_count         += 1;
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
    if(RB_HANDLE_VALID(cached->view)){
        rn_render_view_destroy(renderer, cached->view);
    }
    rn_texture_destroy(renderer, cached->texture);
    cached->view    = (RB_RenderView){0};
    cached->texture = (RN_Texture){0};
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
    graph->passes          = push_array(graph->arena, RN_RenderGraphPass, rn_g_render_graph_pass_max);
    graph->resources       = push_array(graph->arena, RN_RenderGraphResourceData, rn_g_render_graph_resource_max);
    graph->entries         = push_array(graph->arena, RN_RenderGraphTimelineEntry, entry_max);
    graph->batch_barriers  = push_array(graph->arena, RN_RenderGraphBarrier, rn_g_render_graph_pass_max);
    graph->cached_textures = push_array(graph->arena, RN_RenderGraphCachedTexture, rn_g_render_graph_cached_texture_max);
    graph->executing_pass_index = -1;
}

internal void
rn_render_graph_shutdown(RN_RenderCtx *renderer, RN_RenderGraph *graph)
{
    for(i64 i = 0; i < graph->cached_texture_count; ++i){
        rn_render_graph_cached_texture_destroy(renderer, &graph->cached_textures[i]);
    }
    arena_destroy(graph->arena);
    MemoryZeroStruct(graph);
}

internal void
rn_render_graph_begin(RN_RenderGraph *graph)
{
    graph->build_count      += 1;
    graph->pass_count        = 0;
    graph->resource_count    = 0;
    graph->entry_count       = 0;
    graph->batch_count       = 0;
    graph->build_last_access = (RN_RenderGraphAccess){0};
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
    b32 is_allowed_use = use_info.access.stages != RB_StageBit_None;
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
    use->access.stages |= use_info.access.stages;
    use->access.access |= use_info.access.access;
    use->texture_usage |= use_info.texture_usage;
}

// Batches in recording order: a pass starts a new batch when it depends on one in the current batch
internal void
rn_render_graph_compile(RN_RenderGraph *graph)
{
    for(i64 i = 0; i < graph->resource_count; ++i){
        graph->resources[i].last_entry_index = -1;
    }
    graph->entry_count = 0;
    graph->batch_count = 0;

    i64 current_batch = 0;
    for(i64 pass_index = 0; pass_index < graph->pass_count; ++pass_index){
        RN_RenderGraphPass *pass = &graph->passes[pass_index];

        i64 batch = current_batch;
        for(i64 i = 0; i < pass->use_count; ++i){
            RN_RenderGraphPassUse      *use  = &pass->uses[i];
            RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, use->resource);
            i64 dependency_batch = rn_render_graph_dependency_batch(graph, data, use);
            batch = DOT_MAX(batch, dependency_batch + 1);
        }
        pass->batch_index  = batch;
        current_batch      = batch;
        graph->batch_count = DOT_MAX(graph->batch_count, batch + 1);

        for(i64 i = 0; i < pass->use_count; ++i){
            RN_RenderGraphPassUse      *use  = &pass->uses[i];
            RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, use->resource);
            rn_render_graph_timeline_append(graph, data, use, batch);
            data->desc.texture_usage_flags |= use->texture_usage;
        }
    }

    for(i64 i = 0; i < graph->batch_count; ++i){
        graph->batch_barriers[i] = (RN_RenderGraphBarrier){0};
    }
    RN_RenderGraphAccess first_uses = {0};
    for(i64 i = 0; i < graph->entry_count; ++i){
        RN_RenderGraphTimelineEntry *entry = &graph->entries[i];
        b32 is_first_entry = entry->previous_entry_index < 0;
        if(is_first_entry){
            first_uses.stages |= entry->access.stages;
            first_uses.access |= entry->access.access;
            continue;
        }
        RN_RenderGraphTimelineEntry *previous = &graph->entries[entry->previous_entry_index];
        RN_RenderGraphBarrier       *barrier  = &graph->batch_barriers[entry->first_batch_index];
        barrier->before.stages |= previous->access.stages;
        barrier->before.access |= previous->access.access & RN_RenderGraph_WriteAccessMask;
        barrier->after.stages  |= entry->access.stages;
        barrier->after.access  |= entry->access.access;
    }

    b32 previous_execution_happened = graph->previous_execution_last_access.stages != 0;
    if(previous_execution_happened && graph->batch_count > 0){
        RN_RenderGraphBarrier *barrier = &graph->batch_barriers[0];
        barrier->before.stages |= graph->previous_execution_last_access.stages;
        barrier->before.access |= graph->previous_execution_last_access.access;
        barrier->after.stages  |= first_uses.stages;
        barrier->after.access  |= first_uses.access;
    }

    graph->build_last_access = (RN_RenderGraphAccess){0};
    for(i64 i = 0; i < graph->resource_count; ++i){
        RN_RenderGraphResourceData *data = &graph->resources[i];
        if(data->last_entry_index < 0){
            continue;
        }
        RN_RenderGraphTimelineEntry *entry = &graph->entries[data->last_entry_index];
        graph->build_last_access.stages |= entry->access.stages;
        graph->build_last_access.access |= entry->access.access & RN_RenderGraph_WriteAccessMask;
    }
}

// Transients reuse the cached texture of the same name while its description matches
internal void
rn_render_graph_realize(RN_RenderCtx *renderer, RN_RenderGraph *graph)
{
    for(i64 i = 0; i < graph->resource_count; ++i){
        RN_RenderGraphResourceData *data = &graph->resources[i];
        b32 is_transient = data->kind == RN_RenderGraphResourceKind_Transient;
        if(!is_transient){
            continue;
        }
        RB_TextureDesc desc = data->desc;
        desc.debug_name = str8();

        RN_RenderGraphCachedTexture *cached = rn_render_graph_cached_texture_find(graph, data->name);
        b32 is_cached           = cached != NULL;
        b32 cached_desc_matches = is_cached && rn_render_graph_texture_desc_equal(&cached->desc, &desc);
        if(is_cached && !cached_desc_matches){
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
        if(!cached_desc_matches){
            RB_TextureDesc create_desc = data->desc;
            cached->desc    = desc;
            cached->texture = rn_texture_create(renderer, &create_desc, NULL);
            b32 is_render_target = DOT_BITS_MATCH(desc.texture_usage_flags, RB_TextureUsageBit_RenderTarget);
            if(is_render_target){
                cached->view = rn_render_view_create(renderer, cached->texture.handle, (RB_RenderViewDesc){0});
            }
        }
        cached->last_used_build = graph->build_count;
        data->texture = (RN_RenderGraphTexture){
            .texture      = cached->texture.handle,
            .render_view  = cached->view,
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
    RB_CommandList cmd = record->cmd;
    for(i64 batch = 0; batch < graph->batch_count; ++batch){
        RN_RenderGraphBarrier *barrier = &graph->batch_barriers[batch];
        b32 needs_barrier = barrier->before.stages != 0;
        if(needs_barrier){
            rb_cmd_list_barrier(cmd, barrier->before.stages, barrier->before.access, barrier->after.stages, barrier->after.access);
        }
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
    graph->previous_execution_last_access = graph->build_last_access;
}

internal RB_RenderView
rn_render_graph_render_view(RN_RenderGraph *graph, RN_RenderGraphResource resource)
{
    rn_render_graph_use_declared_assert(graph, resource);
    RN_RenderGraphResourceData *data = rn_render_graph_resource_data(graph, resource);
    return(data->texture.render_view);
}

internal RN_TextureSlot
rn_render_graph_texture_slot(RN_RenderGraph *graph, RN_RenderGraphResource resource)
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
        DOT_TEST_CHECK(test, "First build has no barrier before batch 0", graph.batch_barriers[0].before.stages == 0);

        RN_RenderGraphBarrier *after_shadow = &graph.batch_barriers[1];
        DOT_TEST_CHECK(test, "Shadow write -> opaque read",
            after_shadow->before.stages == RB_StageBit_DepthStencilTests
            && after_shadow->before.access == RB_AccessBit_DepthStencilWrite
            && DOT_BITS_MATCH(after_shadow->after.stages, RB_StageBit_Fragment)
            && DOT_BITS_MATCH(after_shadow->after.access, RB_AccessBit_ShaderRead));

        RN_RenderGraphBarrier *after_opaque = &graph.batch_barriers[2];
        DOT_TEST_CHECK(test, "Opaque writes -> clouds color and depth read",
            after_opaque->before.stages == (RB_StageBit_ColorOutput | RB_StageBit_DepthStencilTests)
            && after_opaque->before.access == (RB_AccessBit_ColorWrite | RB_AccessBit_DepthStencilWrite)
            && DOT_BITS_MATCH(after_opaque->after.access, RB_AccessBit_ColorWrite | RB_AccessBit_ShaderRead));

        RN_RenderGraphResourceData *output_color_data = rn_render_graph_resource_data(&graph, output_color);
        RN_RenderGraphResourceData *shadow_map_data   = rn_render_graph_resource_data(&graph, shadow_map);
        DOT_TEST_CHECK(test, "Color target use makes a render target", output_color_data->desc.texture_usage_flags == RB_TextureUsageBit_RenderTarget);
        DOT_TEST_CHECK(test, "Depth target use makes a render target", shadow_map_data->desc.texture_usage_flags == RB_TextureUsageBit_RenderTarget);

        // Pretend it ran, the next build waits on its last uses first
        graph.previous_execution_last_access = graph.build_last_access;
        rn_render_graph_compile(&graph);
        RN_RenderGraphBarrier *frame_start = &graph.batch_barriers[0];
        DOT_TEST_CHECK(test, "Next build waits on the previous one's last uses",
            DOT_BITS_MATCH(frame_start->before.stages, RB_StageBit_ColorOutput | RB_StageBit_Fragment)
            && DOT_BITS_MATCH(frame_start->before.access, RB_AccessBit_ColorWrite)
            && DOT_BITS_MATCH(frame_start->after.stages, RB_StageBit_DepthStencilTests | RB_StageBit_ColorOutput));
        graph.previous_execution_last_access = (RN_RenderGraphAccess){0};
    }

    // Independent passes share a batch, but never move before a batch already started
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
        DOT_TEST_CHECK(test, "Recording order keeps later passes in later batches", write_c->batch_index == 1 && graph.batch_count == 2);

        RN_RenderGraphResourceData *a_data = rn_render_graph_resource_data(&graph, a);
        DOT_TEST_CHECK(test, "Compute write makes a storage texture", a_data->desc.texture_usage_flags == RB_TextureUsageBit_Compute);
        DOT_TEST_CHECK(test, "Write after write barrier",
            graph.batch_barriers[1].before.stages == RB_StageBit_Compute
            && graph.batch_barriers[1].before.access == RB_AccessBit_ShaderWrite
            && graph.batch_barriers[1].after.access == RB_AccessBit_ShaderWrite);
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
        DOT_TEST_CHECK(test, "Read group is one timeline entry", graph.entry_count == 3);
        DOT_TEST_CHECK(test, "Write after reads waits on every reader, no memory dependency",
            graph.batch_barriers[2].before.stages == (RB_StageBit_Compute | RB_StageBit_Transfer)
            && graph.batch_barriers[2].before.access == RB_AccessBit_None);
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

    rn_render_graph_shutdown(NULL, &graph);
    return(test);
}
