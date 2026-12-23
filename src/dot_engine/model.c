////////////////////////////////////////////////////////////////
/// DOT_MODEL_CONSTANTS

global read_only String8 dot_model_cache_path = str8_lit(DOT_ENGINE_CACHE_PATH"models/");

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
/// DOT_MODEL_STORE_FUNCTIONS

internal void
dot_model_store_init(Arena *arena, RN_RenderCtx *renderer, DOT_ModelStore *store)
{
  Assert(!store->initialized, "Model store initialized twice");
  store->arena    = arena;
  store->renderer = renderer;
  hm_init(arena, &store->textures, 256, hm_hasheq_bytes(Hash128));
  hm_init(arena, &store->meshes,   256, hm_hasheq_bytes(Hash128));
  store->initialized = true;
}

internal void
dot_model_store_end(DOT_ModelStore *store)
{
  if(!store->initialized){
    return;
  }
  HashMapIter it = {0};
  for(DOT_StoredTexture *stored = hm_iter_next(&store->textures, &it); stored; stored = hm_iter_next(&store->textures, &it)){
    rn_texture_destroy(store->renderer, stored->texture);
  }
  MemoryZeroStruct(store);
}

internal RB_Texture
dot_model_store_add_texture(DOT_ModelStore *store, DOT_ModelFileTexture *entry)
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
  RN_Texture texture = rn_texture_create(store->renderer, &desc, NULL);
  DOT_StoredTexture *stored = hm_get_or_create(store->arena, &store->textures, entry->data_hash);
  stored->texture   = texture;
  stored->ref_count = 0;
  scratch_end(s);
  return(texture.handle);
}

// Returns 0 and stores nothing when the data heap is full
internal RB_GpuAddress
dot_model_store_add_mesh(DOT_ModelStore *store, DOT_ModelFileMesh *entry)
{
  RB_GpuTlsfAllocation data = rn_data_heap_alloc(store->renderer, cast(i64)entry->data_size);
  b32 has_data_memory = data.address != 0;
  if(has_data_memory){
    DOT_StoredMesh *stored = hm_get_or_create(store->arena, &store->meshes, entry->data_hash);
    stored->data      = data;
    stored->ref_count = 0;
  }
  return(data.address);
}

// Frees what a failed load added: entries of these tables no model holds a reference on
internal void
dot_model_store_release_unreferenced(DOT_ModelStore *store, DOT_ModelFileTables *tables)
{
  RN_RenderCtx        *renderer = store->renderer;
  DOT_ModelFileHeader *header   = &tables->header;
  rn_upload_flush_wait(renderer);
  for(u32 i = 0; i < header->texture_count; ++i){
    Hash128 hash = tables->textures[i].data_hash;
    DOT_StoredTexture *stored = hm_get(&store->textures, hash);
    b32 is_unreferenced = stored && stored->ref_count == 0;
    if(is_unreferenced){
      rn_texture_destroy(renderer, stored->texture);
      hm_remove(&store->textures, hash);
    }
  }
  for(u32 i = 0; i < header->mesh_count; ++i){
    Hash128 hash = tables->meshes[i].data_hash;
    DOT_StoredMesh *stored = hm_get(&store->meshes, hash);
    b32 is_unreferenced = stored && stored->ref_count == 0;
    if(is_unreferenced){
      rn_data_heap_free(renderer, stored->data);
      hm_remove(&store->meshes, hash);
    }
  }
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
dot_model_store_load_dotm(DOT_ModelStore *store, String8 baked_path)
{
  DOT_Model model = {0};
  Assert(store->initialized, "dot_model_store_init must run before loading models");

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
  RN_RenderCtx *renderer = store->renderer;

  DOT_PROFILE_BLOCK("Baked textures"){
    for(u32 i = 0; i < header->texture_count; ++i){
      DOT_ModelFileTexture *entry = &tables.textures[i];
      b32 has_data       = entry->mip_count != 0;
      b32 already_stored = hm_get(&store->textures, entry->data_hash) != NULL;
      if(!has_data || already_stored){
        continue;
      }
      RB_Texture handle = dot_model_store_add_texture(store, entry);
      b32 is_null_texture = RB_HANDLE_EQUALS(handle, renderer->null_texture.handle);
      if(is_null_texture){
        continue;
      }
      for(u32 mip = 0; mip < entry->mip_count; ++mip){
        RN_UploadTextureRegion region = {
          .copy = { .mip_level = mip },
          .size = cast(i64)entry->mip_sizes[mip],
        };
        rn_upload_texture_reserve(renderer, handle, &region, 1);
        String8 mip_read = os_file_read_at(file, entry->data_offset + entry->mip_offsets[mip], region.staging, entry->mip_sizes[mip]);
        if(mip_read.size != cast(i64)entry->mip_sizes[mip]){
          log_warning("Could not read mip {} of texture {} of {}", fmt_uint(mip), fmt_uint(i), fmt_str8(baked_path));
        }
        rn_upload_commit(renderer);
      }
      textures_uploaded += 1;
    }
  }

  DOT_PROFILE_BLOCK("Baked meshes"){
    for(u32 i = 0; i < header->mesh_count; ++i){
      DOT_ModelFileMesh *entry = &tables.meshes[i];
      b32 has_data       = entry->data_size != 0;
      b32 already_stored = hm_get(&store->meshes, entry->data_hash) != NULL;
      if(!has_data || already_stored){
        continue;
      }
      RB_GpuAddress address = dot_model_store_add_mesh(store, entry);
      b32 has_mesh_memory = address != 0;
      if(!has_mesh_memory){
        break;
      }
      void *staging = rn_upload_memory_reserve(renderer, address, cast(i64)entry->data_size);
      String8 mesh_read = os_file_read_at(file, entry->data_offset, staging, entry->data_size);
      if(mesh_read.size != cast(i64)entry->data_size){
        log_warning("Could not read mesh {} of {}", fmt_uint(i), fmt_str8(baked_path));
      }
      rn_upload_commit(renderer);
      meshes_uploaded += 1;
    }
  }

  model = dot_model_from_tables(store, &tables);
  DOT_PROFILE_BLOCK("Baked upload flush"){
    rn_upload_flush(renderer);
  }

  b32 is_model_built = model.submesh_count == header->submesh_count;
  if(is_model_built){
    log_info("Loaded {}: {}/{} textures and {}/{} meshes uploaded, the rest reused from the store",
      fmt_str8(baked_path), fmt_uint(textures_uploaded), fmt_uint(header->texture_count), fmt_uint(meshes_uploaded), fmt_uint(header->mesh_count));
  }

cleanup: 
  os_file_close(file);
  scratch_end(s);

  return(model);
}

internal DOT_Model
dot_model_from_tables(DOT_ModelStore *store, DOT_ModelFileTables *tables)
{
  RN_RenderCtx        *renderer = store->renderer;
  DOT_ModelFileHeader *header   = &tables->header;
  DOT_Model model = {0};

  b32 has_all_meshes = true;
  for(u32 i = 0; i < header->mesh_count; ++i){
    DOT_ModelFileMesh *entry = &tables->meshes[i];
    b32 is_mesh_missing = entry->data_size && !hm_get(&store->meshes, entry->data_hash);
    if(is_mesh_missing){
      has_all_meshes = false;
    }
  }
  i64 materials_size = cast(i64)(header->material_count * sizeof(RN_MaterialData));
  RB_GpuTlsfAllocation materials_allocation = {0};
  if(has_all_meshes){
    materials_allocation = rn_data_heap_alloc(renderer, materials_size);
  }
  b32 fits_in_data_heap = has_all_meshes && materials_allocation.address != 0;

  Scratch s = scratch_begin(0,0);
  if(!fits_in_data_heap){
    log_warning("Model doesn't fit in the data heap, nothing of it is loaded");
    dot_model_store_release_unreferenced(store, tables);
  }else{
    RN_TextureSlot *texture_slots  = push_array(s.arena, RN_TextureSlot, header->texture_count);
    RN_SamplerSlot *sampler_slots  = push_array(s.arena, RN_SamplerSlot, header->sampler_count);
    RB_GpuAddress  *mesh_addresses = push_array(s.arena, RB_GpuAddress, header->mesh_count);
    model.texture_hashes = push_array(store->arena, Hash128, header->texture_count);
    model.mesh_hashes    = push_array(store->arena, Hash128, header->mesh_count);

    for(u32 i = 0; i < header->texture_count; ++i){
      DOT_ModelFileTexture *entry = &tables->textures[i];
      if(!entry->mip_count){
        continue;
      }
      DOT_StoredTexture *stored = hm_get(&store->textures, entry->data_hash);
      Assert(stored, "Texture {} must be in the model store before building the model", fmt_uint(i));
      stored->ref_count += 1;
      model.texture_hashes[model.texture_count++] = entry->data_hash;
      texture_slots[i] = stored->texture.slot;
    }
    for(u32 i = 0; i < header->mesh_count; ++i){
      DOT_ModelFileMesh *entry = &tables->meshes[i];
      if(!entry->data_size){
        continue;
      }
      DOT_StoredMesh *stored = hm_get(&store->meshes, entry->data_hash);
      stored->ref_count += 1;
      model.mesh_hashes[model.mesh_count++] = entry->data_hash;
      mesh_addresses[i] = stored->data.address;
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
      for EachIndex(k, RN_PBRTextureKind_Count){
        u32 file_texture_slot = material->texture_slots[k];
        u32 file_sampler_slot = material->sampler_slots[k];
        material->texture_slots[k] = file_texture_slot != DOT_MODEL_FILE_NONE ? texture_slots[file_texture_slot - 1] : RN_NULL_TEXTURE_SLOT;
        material->sampler_slots[k] = file_sampler_slot != DOT_MODEL_FILE_NONE ? sampler_slots[file_sampler_slot - 1] : 0;
      }
    }
    model.materials = materials_allocation;
    RB_GpuAddress materials_address = model.materials.address;
    rn_upload_memory(renderer, materials_address, materials, materials_size);

    model.submesh_count = header->submesh_count;
    model.submeshes     = push_array(store->arena, DOT_Submesh, header->submesh_count);
    for(u32 i = 0; i < header->submesh_count; ++i){
      DOT_ModelFileSubmesh *entry = &tables->submeshes[i];
      DOT_ModelFileMesh *mesh = &tables->meshes[entry->mesh_index];
      RB_GpuAddress base = mesh_addresses[entry->mesh_index];
      DOT_Submesh *sub_mesh = &model.submeshes[i];
      sub_mesh->transform   = entry->transform;
      sub_mesh->index_kind  = cast(RB_IndexKind)mesh->index_kind;
      sub_mesh->index_count = mesh->index_count;
      sub_mesh->indices     = base + mesh->index_offset;
      sub_mesh->positions   = base + mesh->position_offset;
      sub_mesh->normals     = base + mesh->normal_offset;
      sub_mesh->texcoords   = base + mesh->texcoord_offset;
      sub_mesh->tangents    = mesh->tangent_offset ? base + mesh->tangent_offset : 0;
      sub_mesh->material    = materials_address + entry->material_index * sizeof(RN_MaterialData);
    }
  }
  scratch_end(s);
  return(model);
}

internal void
dot_model_store_release(DOT_ModelStore *store, DOT_Model *model)
{
  for EachIndex(i, model->texture_count){
    Hash128 hash = model->texture_hashes[i];
    DOT_StoredTexture *stored = hm_get(&store->textures, hash);
    Assert(stored && stored->ref_count > 0, "Model releases texture {} it doesn't hold", fmt_uint(i));
    stored->ref_count -= 1;
    if(stored->ref_count == 0){
      rn_texture_destroy(store->renderer, stored->texture);
      hm_remove(&store->textures, hash);
    }
  }
  for EachIndex(i, model->mesh_count){
    Hash128 hash = model->mesh_hashes[i];
    DOT_StoredMesh *stored = hm_get(&store->meshes, hash);
    Assert(stored && stored->ref_count > 0, "Model releases mesh {} it doesn't hold", fmt_uint(i));
    stored->ref_count -= 1;
    if(stored->ref_count == 0){
      rn_data_heap_free(store->renderer, stored->data);
      hm_remove(&store->meshes, hash);
    }
  }
  if(model->materials.address){
    rn_data_heap_free(store->renderer, model->materials);
  }
  MemoryZeroStruct(model);
}
