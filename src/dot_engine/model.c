////////////////////////////////////////////////////////////////
/// DOT_MODEL_CONSTANTS

global read_only String8 dot_model_cache_path = str8_lit("build/cache/");

////////////////////////////////////////////////////////////////
/// DOT_MODEL_HELPER_FUNCTIONS

internal f32
dot_model_sampler_anisotropy(RB_SamplerDesc *desc)
{
    bool trilinear = desc->min_filter == RB_SamplerFilterKind_Linear && desc->mipmap_filter == RB_SamplerMipmapFilterKind_Linear;
    return(trilinear ? rn_g_max_anisotropy : 1.0f);
}

internal String8
dot_model_baked_path(Arena *arena, String8 source_path)
{
    u64 path_hash = hash_fnv1a_u64(source_path.str, cast(u64)source_path.size);
    String8 file_name = str8_file_stem(source_path);
    String8 baked_path = str8_fmt(arena, "{}{}-{0>16x}.dotm", fmt_str8(dot_model_cache_path), fmt_str8(file_name), fmt_uint(path_hash));
    return(baked_path);
}

////////////////////////////////////////////////////////////////
/// DOT_ASSET_CACHE_FUNCTIONS

internal void
dot_asset_cache_init(Arena *arena, RN_RenderCtx *renderer, DOT_ModelBaker *baker, DOT_AssetCache *cache)
{
    Assert(!cache->initialized, "Asset cache initialized twice");
    cache->arena    = arena;
    cache->renderer = renderer;
    cache->baker    = baker;
    hm_init(arena, &cache->textures, 256, hm_hasheq_bytes(Hash128));
    hm_init(arena, &cache->meshes,   256, hm_hasheq_bytes(Hash128));
    cache->initialized = true;
}

internal void
dot_asset_cache_end(DOT_AssetCache *cache)
{
    if(!cache->initialized){
        return;
    }
    HashMapIter it = {0};
    for(DOT_CachedTexture *cached = hm_iter_next(&cache->textures, &it); cached; cached = hm_iter_next(&cache->textures, &it)){
        rn_texture_destroy(cache->renderer, cached->texture);
    }
    MEMORY_ZERO_STRUCT(cache);
}

internal RB_Texture
dot_asset_cache_add_texture(DOT_AssetCache *cache, DOT_ModelFileTexture *entry)
{
    Scratch s = scratch_begin(0,0);
    RB_TextureDesc desc = {0};
    desc.dimension_kind = RB_TextureDimensionKind_2D;
    desc.format_kind    = cast(RB_FormatKind)entry->format_kind;
    desc.mip_levels     = cast(u8)entry->mip_count;
    desc.width          = cast(u16)entry->width;
    desc.height         = cast(u16)entry->height;
    desc.depth          = 1;
    desc.array_layers   = 1;
    desc.debug_name     = str8_fmt(s.arena, "tex {0>8x}", fmt_uint(entry->data_hash.lo & 0xffffffffull));
    RN_Texture texture = rn_texture_create(cache->renderer, &desc, NULL);
    DOT_CachedTexture *cached = hm_get_or_create(cache->arena, &cache->textures, entry->data_hash);
    cached->texture   = texture;
    cached->ref_count = 0;
    scratch_end(s);
    return(texture.handle);
}

internal RB_GpuAddress
dot_asset_cache_add_mesh(DOT_AssetCache *cache, DOT_ModelFileMesh *entry)
{
    RB_GpuTlsfAllocation data = rn_data_heap_alloc(cache->renderer, cast(i64)entry->data_size);
    DOT_CachedMesh *cached = hm_get_or_create(cache->arena, &cache->meshes, entry->data_hash);
    cached->data      = data;
    cached->ref_count = 0;
    return(data.address);
}

////////////////////////////////////////////////////////////////
/// DOT_MODEL_LOAD_FUNCTIONS

internal String8
dot_model_file_read_table(OS_File file, Arena *arena, u64 offset, u64 size)
{
    u8 *data = push_array(arena, u8, size ? size : 1);
    String8 result = os_file_read_at(file, offset, data, size);
    return(result);
}

internal DOT_Model
dot_model_load_baked(DOT_AssetCache *cache, String8 baked_path)
{
    DOT_Model model = {0};
    Assert(cache->initialized, "dot_asset_cache_init must run before loading models");

    OS_File file = os_file_open(baked_path, OS_FileAccessFlag_Read);
    if(!os_file_is_open(file)){
        return(model);
    }
    DOT_ModelFileTables tables = {0};
    DOT_ModelFileHeader *header = &tables.header;
    String8 header_read = os_file_read_at(file, 0, header, sizeof(*header));
    u64 file_size         = os_file_size(file);
    b32 header_up_to_date = header_read.size == cast(i64)sizeof(*header) && header->magic == DOT_MODEL_FILE_MAGIC &&
                            header->version == DOT_MODEL_FILE_VERSION && header->file_size == file_size;
    if(!header_up_to_date){
        log_warning("Baked model {} is invalid or out of date", fmt_str8(baked_path));
        os_file_close(file);
        return(model);
    }

    Scratch s = scratch_begin(0,0);
    i64 meshes_size    = cast(i64)(header->mesh_count     * sizeof(DOT_ModelFileMesh));
    i64 submeshes_size = cast(i64)(header->submesh_count  * sizeof(DOT_ModelFileSubmesh));
    i64 materials_size = cast(i64)(header->material_count * sizeof(DOT_ModelFileMaterial));
    i64 textures_size  = cast(i64)(header->texture_count  * sizeof(DOT_ModelFileTexture));
    i64 samplers_size  = cast(i64)(header->sampler_count  * sizeof(DOT_ModelFileSampler));

    String8 meshes    = dot_model_file_read_table(file, s.arena, header->meshes_offset,    cast(u64)meshes_size);
    String8 submeshes = dot_model_file_read_table(file, s.arena, header->submeshes_offset, cast(u64)submeshes_size);
    String8 materials = dot_model_file_read_table(file, s.arena, header->materials_offset, cast(u64)materials_size);
    String8 textures  = dot_model_file_read_table(file, s.arena, header->textures_offset,  cast(u64)textures_size);
    String8 samplers  = dot_model_file_read_table(file, s.arena, header->samplers_offset,  cast(u64)samplers_size);

    tables.meshes    = cast(DOT_ModelFileMesh*)meshes.str;
    tables.submeshes = cast(DOT_ModelFileSubmesh*)submeshes.str;
    tables.materials = cast(DOT_ModelFileMaterial*)materials.str;
    tables.textures  = cast(DOT_ModelFileTexture*)textures.str;
    tables.samplers  = cast(DOT_ModelFileSampler*)samplers.str;

    bool tables_ok = meshes.size == meshes_size
        && submeshes.size == submeshes_size
        && materials.size == materials_size
        && textures.size  == textures_size
        && samplers.size  == samplers_size;

    if(!tables_ok){
        log_warning("Could not read the tables of {}", fmt_str8(baked_path));
        goto cleanup;
    }

    u32 textures_uploaded = 0;
    u32 meshes_uploaded   = 0;
    RN_RenderCtx *renderer = cache->renderer;

    DOT_PROFILE_BLOCK("Baked textures"){
        for(u32 i = 0; i < header->texture_count; ++i){
            DOT_ModelFileTexture *entry = &tables.textures[i];
            b32 has_data       = entry->mip_count != 0;
            b32 already_cached = hm_get(&cache->textures, entry->data_hash) != NULL;
            if(!has_data || already_cached){
                continue;
            }
            RB_Texture handle = dot_asset_cache_add_texture(cache, entry);
            RN_UploadTextureRegion regions[DOT_MODEL_FILE_MAX_MIPS] = {0};
            for(u32 mip = 0; mip < entry->mip_count; ++mip){
                regions[mip].copy = (RB_TextureCopyDesc){ .mip_level = mip };
                regions[mip].size = cast(i64)entry->mip_sizes[mip];
            }
            rn_upload_texture_reserve(renderer, handle, regions, entry->mip_count);
            for(u32 mip = 0; mip < entry->mip_count; ++mip){
                String8 mip_read = os_file_read_at(file, entry->data_offset + entry->mip_offsets[mip], regions[mip].staging, entry->mip_sizes[mip]);
                if(mip_read.size != cast(i64)entry->mip_sizes[mip]){
                    log_warning("Could not read mip {} of texture {} of {}", fmt_uint(mip), fmt_uint(i), fmt_str8(baked_path));
                }
            }
            rn_upload_commit(renderer);
            textures_uploaded += 1;
        }
    }

    DOT_PROFILE_BLOCK("Baked meshes"){
        for(u32 i = 0; i < header->mesh_count; ++i){
            DOT_ModelFileMesh *entry = &tables.meshes[i];
            b32 has_data       = entry->data_size != 0;
            b32 already_cached = hm_get(&cache->meshes, entry->data_hash) != NULL;
            if(!has_data || already_cached){
                continue;
            }
            RB_GpuAddress address = dot_asset_cache_add_mesh(cache, entry);
            void *staging = rn_upload_memory_reserve(renderer, address, cast(i64)entry->data_size);
            String8 mesh_read = os_file_read_at(file, entry->data_offset, staging, entry->data_size);
            if(mesh_read.size != cast(i64)entry->data_size){
                log_warning("Could not read mesh {} of {}", fmt_uint(i), fmt_str8(baked_path));
            }
            rn_upload_commit(renderer);
            meshes_uploaded += 1;
        }
    }

    model = dot_model_from_tables(cache, &tables);
    DOT_PROFILE_BLOCK("Baked upload flush"){
        rn_upload_flush(renderer);
    }

    log_info("Loaded {}: {}/{} textures and {}/{} meshes uploaded, the rest reused from the cache",
        fmt_str8(baked_path), fmt_uint(textures_uploaded), fmt_uint(header->texture_count), fmt_uint(meshes_uploaded), fmt_uint(header->mesh_count));

cleanup: 
    os_file_close(file);
    scratch_end(s);

    return(model);
}

internal DOT_Model
dot_model_from_tables(DOT_AssetCache *cache, DOT_ModelFileTables *tables)
{
    RN_RenderCtx        *renderer = cache->renderer;
    DOT_ModelFileHeader *header   = &tables->header;
    DOT_Model model = {0};
    Scratch s = scratch_begin(0,0);
    RN_TextureSlot *texture_slots  = push_array(s.arena, RN_TextureSlot, header->texture_count);
    RN_SamplerSlot *sampler_slots  = push_array(s.arena, RN_SamplerSlot, header->sampler_count);
    RB_GpuAddress  *mesh_addresses = push_array(s.arena, RB_GpuAddress, header->mesh_count);
    model.texture_hashes = push_array(cache->arena, Hash128, header->texture_count);
    model.mesh_hashes    = push_array(cache->arena, Hash128, header->mesh_count);

    for(u32 i = 0; i < header->texture_count; ++i){
        DOT_ModelFileTexture *entry = &tables->textures[i];
        if(!entry->mip_count){
            continue;
        }
        DOT_CachedTexture *cached = hm_get(&cache->textures, entry->data_hash);
        Assert(cached, "Texture {} must be in the asset cache before building the model", fmt_uint(i));
        cached->ref_count += 1;
        model.texture_hashes[model.texture_count++] = entry->data_hash;
        texture_slots[i] = cached->texture.slot;
    }
    for(u32 i = 0; i < header->mesh_count; ++i){
        DOT_ModelFileMesh *entry = &tables->meshes[i];
        if(!entry->data_size){
            continue;
        }
        DOT_CachedMesh *cached = hm_get(&cache->meshes, entry->data_hash);
        Assert(cached, "Mesh {} must be in the asset cache before building the model", fmt_uint(i));
        cached->ref_count += 1;
        model.mesh_hashes[model.mesh_count++] = entry->data_hash;
        mesh_addresses[i] = cached->data.address;
    }

    for(u32 i = 0; i < header->sampler_count; ++i){
        DOT_ModelFileSampler *entry = &tables->samplers[i];
        RB_SamplerDesc desc = {
            .debug_name     = str8("Baked"),
            .min_filter     = cast(RB_SamplerFilterKind)entry->min_filter,
            .mag_filter     = cast(RB_SamplerFilterKind)entry->mag_filter,
            .mipmap_filter  = cast(RB_SamplerMipmapFilterKind)entry->mipmap_filter,
            .address_mode_u = cast(RB_SamplerAddressModeKind)entry->address_mode_u,
            .address_mode_v = cast(RB_SamplerAddressModeKind)entry->address_mode_v,
        };
        desc.max_anisotropy = dot_model_sampler_anisotropy(&desc);
        sampler_slots[i] = rn_sampler_slot_get_or_create(renderer, &desc);
    }

    RN_MaterialData *materials = push_array(s.arena, RN_MaterialData, header->material_count);
    for(u32 i = 0; i < header->material_count; ++i){
        RN_MaterialData *material = &materials[i];
        *material = tables->materials[i].material;
        for EACH_INDEX(k, RN_PBRTextureKind_Count){
            u32 texture_index = material->texture_slots[k];
            u32 sampler_index = material->sampler_slots[k];
            material->texture_slots[k] = texture_index != DOT_MODEL_FILE_NONE ? texture_slots[texture_index] : RN_NULL_TEXTURE_SLOT;
            material->sampler_slots[k] = sampler_index != DOT_MODEL_FILE_NONE ? sampler_slots[sampler_index] : 0;
        }
    }
    i64 materials_size = cast(i64)(header->material_count * sizeof(RN_MaterialData));
    model.materials = rn_data_heap_alloc(renderer, materials_size);
    RB_GpuAddress materials_address = model.materials.address;
    rn_upload_memory(renderer, materials_address, materials, materials_size);

    model.submesh_count = header->submesh_count;
    model.submeshes     = push_array(cache->arena, DOT_Submesh, header->submesh_count);
    for(u32 i = 0; i < header->submesh_count; ++i){
        DOT_ModelFileSubmesh *entry = &tables->submeshes[i];
        DOT_ModelFileMesh *mesh = &tables->meshes[entry->mesh_index];
        RB_GpuAddress base = mesh_addresses[entry->mesh_index];
        DOT_Submesh *sub_mesh = &model.submeshes[i];
        sub_mesh->transform   = entry->transform;
        sub_mesh->index_count = mesh->index_count;
        sub_mesh->indices     = base + mesh->index_offset;
        sub_mesh->positions   = base + mesh->position_offset;
        sub_mesh->normals     = base + mesh->normal_offset;
        sub_mesh->texcoords   = base + mesh->texcoord_offset;
        sub_mesh->tangents    = mesh->tangent_offset ? base + mesh->tangent_offset : 0;
        sub_mesh->material    = materials_address + entry->material_index * sizeof(RN_MaterialData);
    }
    scratch_end(s);
    return(model);
}

DOT_Model
dot_model_load(DOT_AssetCache *cache, String8 gltf_path)
{
    Scratch s = scratch_begin(0,0);
    Assert(cache->initialized, "dot_asset_cache_init must run before loading models");
    String8 baked_path = dot_model_baked_path(s.arena, gltf_path);

    bool baked = !os_file_is_newer(gltf_path, baked_path);
    if(baked){
        OS_File file = os_file_open(baked_path, OS_FileAccessFlag_Read);
        DOT_ModelFileHeader header = {0};
        baked = os_file_is_open(file) && os_file_read_at(file, 0, &header, sizeof(header)).size == cast(i64)sizeof(header) &&
                header.magic == DOT_MODEL_FILE_MAGIC && header.version == DOT_MODEL_FILE_VERSION;
        os_file_close(file);
    }
    DOT_Model model = {0};
    if(baked){
        DOT_PROFILE_BLOCK("Baked model load"){
            model = dot_model_load_baked(cache, baked_path);
        }
    }else{
        log_info("Baking {} into {}", fmt_str8(gltf_path), fmt_str8(baked_path));
        DOT_PROFILE_BLOCK("Model bake"){
            RB_DeviceInfo device_info = rb_device_info(cache->renderer->device);
            model = dot_model_bake(cache, gltf_path, baked_path, device_info.has_texture_compression_bc);
        }
    }
    scratch_end(s);
    return(model);
}

void
dot_model_destroy(DOT_AssetCache *cache, DOT_Model *model)
{
    for EACH_INDEX(i, model->texture_count){
        Hash128 hash = model->texture_hashes[i];
        DOT_CachedTexture *cached = hm_get(&cache->textures, hash);
        Assert(cached && cached->ref_count > 0, "Model releases texture {} it doesn't hold", fmt_uint(i));
        cached->ref_count -= 1;
        if(cached->ref_count == 0){
            rn_texture_destroy(cache->renderer, cached->texture);
            hm_remove(&cache->textures, hash);
        }
    }
    for EACH_INDEX(i, model->mesh_count){
        Hash128 hash = model->mesh_hashes[i];
        DOT_CachedMesh *cached = hm_get(&cache->meshes, hash);
        Assert(cached && cached->ref_count > 0, "Model releases mesh {} it doesn't hold", fmt_uint(i));
        cached->ref_count -= 1;
        if(cached->ref_count == 0){
            rn_data_heap_free(cache->renderer, cached->data);
            hm_remove(&cache->meshes, hash);
        }
    }
    if(model->materials.address){
        rn_data_heap_free(cache->renderer, model->materials);
    }
    MEMORY_ZERO_STRUCT(model);
}
