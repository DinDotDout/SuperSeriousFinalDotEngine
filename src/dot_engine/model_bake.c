////////////////////////////////////////////////////////////////
/// DOT_MODEL_BAKE_SETTINGS

DOT_SETTING(b32,"Bake", dot_g_bake_bc7_three_subsets, false);
DOT_SETTING(b32,"Bake", dot_g_bake_report_bc5_quality, false);
DOT_SETTING(u32,"Bake", dot_g_bake_shader_optimization_level, RN_ShaderOptimizationLevel_Maximal); // independent of the build, bakes run at full speed in debug too
DOT_BOOT_SETTING(u32,"Bake", dot_g_bake_staging_size_b, DOT_MB(64));   // per bake batch
DOT_BOOT_SETTING(u32,"Bake", dot_g_bake_scratch_size_b, DOT_MB(128));  // per bake batch
DOT_BOOT_SETTING(u32,"Bake", dot_g_bake_readback_size_b, DOT_MB(64));  // per bake batch
DOT_BOOT_SETTING(u32,"Bake", dot_g_bake_roots_size_b, DOT_MB(4));      // per bake batch

////////////////////////////////////////////////////////////////
/// DOT_MODEL_BAKE_CONSTANTS

enum
{
    DOT_BC_BLOCK_DIM                  = 4,
    DOT_BC_BLOCK_PIXELS               = DOT_BC_BLOCK_DIM * DOT_BC_BLOCK_DIM,
    DOT_BC_BLOCK_BYTES                = 16,
    DOT_BC4_BLOCK_BYTES               = 8,
    DOT_BC4_ENDPOINT_BYTES            = 2,
    DOT_BC4_INDEX_BYTES               = DOT_BC4_BLOCK_BYTES - DOT_BC4_ENDPOINT_BYTES,
    DOT_BC4_INDEX_BITS                = 3,
    DOT_BC4_INDEX_MASK                = (1 << DOT_BC4_INDEX_BITS) - 1,
    DOT_BC4_PALETTE_SIZE              = 8,
    DOT_BC5_CHANNELS                  = 2,
    DOT_RGBA8_CHANNELS                = 4,

    DOT_TEXTURE_ENCODE_BC7_GROUP_BLOCKS    = 4,
    DOT_TEXTURE_ENCODE_BC7_DISPATCH_BLOCKS = 65532,
    DOT_TEXTURE_ENCODE_BC5_GROUP_BLOCKS    = 64,
    DOT_TEXTURE_ENCODE_BC5_DISPATCH_BLOCKS = 65535 * DOT_TEXTURE_ENCODE_BC5_GROUP_BLOCKS,
};

////////////////////////////////////////////////////////////////
/// DOT_MODEL_BAKE_TYPES

typedef enum DOT_ModelFileDataKind
{
    DOT_ModelFileDataKind_None,
    DOT_ModelFileDataKind_Mesh,
    DOT_ModelFileDataKind_Texture,
    DOT_ModelFileDataKind_Count,
}DOT_ModelFileDataKind;

// Seeds the content hash of a mesh's or texture's data, so identical bytes with a different layout
// never share a file offset
typedef struct DOT_ModelFileMeshHashSeed
{
    u32 kind;
    u32 index_count;
    u32 vertex_count;
    u32 has_tangents;
}DOT_ModelFileMeshHashSeed;

typedef struct DOT_ModelFileTextureHashSeed
{
    u32 kind;
    u32 width;
    u32 height;
    u32 format_kind;
    u32 mip_count;
}DOT_ModelFileTextureHashSeed;

// How materials sample a texture: Color picks sRGB, Normal-only picks BC5, everything else BC7
typedef u32 DOT_ModelBakeTextureUseFlags;
enum
{
    DOT_ModelBakeTextureUseBit_Color  = 1 << 0,
    DOT_ModelBakeTextureUseBit_Normal = 1 << 1,
    DOT_ModelBakeTextureUseBit_Data   = 1 << 2,
};

// The mesh and texture data already written to the .dotm being baked: content hash -> file offset.
// Open addressing with a capacity fixed before baking, so it never allocates inside the bake's temp regions
typedef struct DOT_ModelFileWrittenDataEntry
{
    Hash128 data_hash;
    u64     data_offset;
    bool    occupied;
}DOT_ModelFileWrittenDataEntry;

typedef struct DOT_ModelFileWrittenData
{
    DOT_ModelFileWrittenDataEntry *entries;
    u64                            capacity;
    u64                            reused_bytes;
}DOT_ModelFileWrittenData;

// Compute PSOs for encoding textures: mip generation and the BC7/BC5 encoders. The memory
// they work in comes from the bake batch's staging, scratch, readback and roots arenas
typedef struct DOT_TextureEncodePSOs
{
    bool   compress;
    RN_PSO bc7_try_mode_456;
    RN_PSO bc7_try_mode_137;
    RN_PSO bc7_try_mode_02;
    RN_PSO bc7_encode_block;
    RN_PSO bc5_encode;
    RN_PSO mip_downsample;
}DOT_TextureEncodePSOs;

// One texture's mip chain as the encoders see it: per-mip sizes and BC block counts, where each
// mip's pixels live in GPU scratch, and the readback span the final mip data lands in
typedef struct DOT_TextureEncodeLayout
{
    u32             mip_width[DOT_MODEL_FILE_MAX_MIPS];
    u32             mip_height[DOT_MODEL_FILE_MAX_MIPS];
    u32             mip_blocks_x[DOT_MODEL_FILE_MAX_MIPS];
    u32             mip_blocks[DOT_MODEL_FILE_MAX_MIPS];
    u64             mip_first_block[DOT_MODEL_FILE_MAX_MIPS];
    RB_GpuAddress   mip_pixels[DOT_MODEL_FILE_MAX_MIPS];
    u64             total_blocks;
    i64             pixels_size;
    RB_CpuGpuRange  readback;
}DOT_TextureEncodeLayout;

// One pass of the BC7 encoder: which entry point, which mode it tries, and how many BC blocks one
// thread group covers
typedef struct DOT_TextureEncodeBC7Pass
{
    RN_PSO pso;
    u32    mode_id;
    u32    blocks_per_group;
}DOT_TextureEncodeBC7Pass;

// A texture recorded into a bake batch: its index in the bake's texture table, and the readback
// memory its final mip data lands in once the batch's GPU work is done
typedef struct DOT_BakeBatchTexture
{
    u32  texture_index;
    u8  *readback_data;
}DOT_BakeBatchTexture;

typedef struct DOT_BakeBatch
{
    RB_CommandAllocator   pool;
    RB_CommandList        cmd;
    RB_GpuArena          *staging;
    RB_GpuArena          *scratch;
    RB_GpuArena          *readback;
    RB_GpuArena          *roots;
    DOT_BakeBatchTexture *textures;
    u32                   texture_count;
    bool                  submitted;
    RB_TimelinePoint      completion;
}DOT_BakeBatch;

// Everything one model bake works with: the .dotm being written, where the next data goes, the
// data already in it, the texture table the batches fill in, the batches themselves, and the store
// that receives each GPU resource as it's baked
typedef struct DOT_ModelBakeCtx
{
    Arena                      *arena;
    RN_RenderCtx               *renderer;
    DOT_ModelStore             *store;
    DOT_ModelFileTexture       *textures;
    DOT_TextureEncodePSOs       texture_psos;
    DOT_BakeBatch               batches[DOT_BAKE_BATCH_COUNT];
    u32                         recording_batch;
    OS_File                     file;
    bool                        file_ok;
    u64                         file_cursor;
    DOT_ModelFileWrittenData    written_data;
}DOT_ModelBakeCtx;

////////////////////////////////////////////////////////////////
/// DOT_GLTF_FUNCTIONS

internal cgltf_data *
dot_gltf_load_from_path(Arena *arena, String8 path)
{
    String8 buff = os_read_entire_file(arena, path);

    cgltf_options options = {
        .memory = {
            .alloc_func = dot_cgltf_alloc,
            .free_func  = dot_cgltf_free,
            .user_data  = arena,
        }
    };

    cgltf_data *gltf_data = NULL;
    cgltf_result result = cgltf_result_success;
    DOT_PROFILE_BLOCK("glTF parse"){ 
        result = cgltf_parse(&options, buff.str, cast(u64)buff.size, &gltf_data); 
    }
    bool fail_parse = false;
    if(result != cgltf_result_success){
        fail_parse = true;
        log_warning("cgltf_parse failed: {}", fmt_int(result));
    }
    bool load_buffers_failed = false;
    if(!fail_parse){
        DOT_PROFILE_BLOCK("glTF load buffers"){ 
            result = cgltf_load_buffers(&options, gltf_data, path.cstr); 
        }
        load_buffers_failed = result != cgltf_result_success;
    }
    if(load_buffers_failed){
        log_warning("cgltf_load_buffers failed: {}", fmt_int(result));
        gltf_data = NULL;
    }
	return(gltf_data);
}

////////////////////////////////////////////////////////////////
/// DOT_MODEL_BAKE_FILE_FUNCTIONS

internal u64
dot_model_file_offset_push(u64 *cursor, u64 size, u64 align)
{
    u64 offset = ALIGN_POW2(*cursor, align);
    *cursor = offset + size;
    return(offset);
}

internal DOT_ModelFileWrittenData
dot_model_file_written_data_create(Arena *arena, u64 max_entries)
{
    DOT_ModelFileWrittenData written = {0};
    written.capacity = u64_next_pow2(2 * max_entries + 1);
    written.entries  = push_array(arena, DOT_ModelFileWrittenDataEntry, written.capacity);
    return(written);
}

internal u64
dot_model_file_write_or_reuse(DOT_ModelBakeCtx *ctx, Hash128 data_hash, const void *data, u64 size)
{
    DOT_ModelFileWrittenData *written = &ctx->written_data;
    u64 slot = data_hash.lo & (written->capacity - 1);
    while(written->entries[slot].occupied){
        DOT_ModelFileWrittenDataEntry *entry = &written->entries[slot];
        b32 same_data = entry->data_hash.lo == data_hash.lo && entry->data_hash.hi == data_hash.hi;
        if(same_data){
            written->reused_bytes += size;
            return(entry->data_offset);
        }
        slot = (slot + 1) & (written->capacity - 1);
    }
    u64 data_offset = dot_model_file_offset_push(&ctx->file_cursor, size, DOT_MODEL_FILE_ALIGN);
    ctx->file_ok = ctx->file_ok && os_file_write_at(ctx->file, data_offset, data, size) == cast(i64)size;
    written->entries[slot] = (DOT_ModelFileWrittenDataEntry){ .data_hash = data_hash, .data_offset = data_offset, .occupied = true };
    return(data_offset);
}

////////////////////////////////////////////////////////////////
/// DOT_MESH_BAKE_FUNCTIONS

internal DOT_ModelFileMesh
dot_mesh_bake(DOT_ModelBakeCtx *ctx, cgltf_primitive *primitive)
{
    DOT_ModelFileMesh mesh = {0};
    const cgltf_accessor *index_accessor    = primitive->indices;
    const cgltf_accessor *position_accessor = cgltf_find_accessor(primitive, cgltf_attribute_type_position, 0);
    const cgltf_accessor *normal_accessor   = cgltf_find_accessor(primitive, cgltf_attribute_type_normal, 0);
    const cgltf_accessor *texcoord_accessor = cgltf_find_accessor(primitive, cgltf_attribute_type_texcoord, 0);
    const cgltf_accessor *tangent_accessor  = cgltf_find_accessor(primitive, cgltf_attribute_type_tangent, 0);
    if(!index_accessor || !position_accessor || !normal_accessor || !texcoord_accessor){
        log_warning("Skipping primitive without indices, positions, normals or texcoords");
        return(mesh);
    }
    Assert(index_accessor->count <= U32_MAX && position_accessor->count <= U32_MAX);

    TempArena temp = temp_arena_start(ctx->arena);
    bool has_tangents = tangent_accessor != NULL;
    mesh.index_count  = cast(u32)index_accessor->count;
    mesh.vertex_count = cast(u32)position_accessor->count;

    u64 cursor = 0;
    mesh.index_offset    = dot_model_file_offset_push(&cursor, mesh.index_count  * sizeof(u32),   DOT_MODEL_FILE_ALIGN);
    mesh.position_offset = dot_model_file_offset_push(&cursor, mesh.vertex_count * sizeof(f32x3), DOT_MODEL_FILE_ALIGN);
    mesh.normal_offset   = dot_model_file_offset_push(&cursor, mesh.vertex_count * sizeof(f32x3), DOT_MODEL_FILE_ALIGN);
    mesh.texcoord_offset = dot_model_file_offset_push(&cursor, mesh.vertex_count * sizeof(f32x2), DOT_MODEL_FILE_ALIGN);
    if(has_tangents){
        mesh.tangent_offset = dot_model_file_offset_push(&cursor, mesh.vertex_count * sizeof(f32x4), DOT_MODEL_FILE_ALIGN);
    }
    mesh.data_size = cursor;

    u8 *data = push_array(temp.arena, u8, mesh.data_size);
    cgltf_accessor_unpack_indices(index_accessor, data + mesh.index_offset, sizeof(u32), mesh.index_count);
    cgltf_accessor_unpack_floats(position_accessor, cast(f32*)(data + mesh.position_offset), mesh.vertex_count * 3);
    cgltf_accessor_unpack_floats(normal_accessor,   cast(f32*)(data + mesh.normal_offset),   mesh.vertex_count * 3);
    cgltf_accessor_unpack_floats(texcoord_accessor, cast(f32*)(data + mesh.texcoord_offset), mesh.vertex_count * 2);
    if(has_tangents){
        cgltf_accessor_unpack_floats(tangent_accessor, cast(f32*)(data + mesh.tangent_offset), mesh.vertex_count * 4);
    }

    DOT_ModelFileMeshHashSeed seed = { .kind = DOT_ModelFileDataKind_Mesh, .index_count = mesh.index_count, .vertex_count = mesh.vertex_count, .has_tangents = has_tangents };
    u64 seed_hash    = hash_xxh3_u64(&seed, sizeof(seed));
    mesh.data_hash   = hash_xxh3_128(data, mesh.data_size, seed_hash);
    mesh.data_offset = dot_model_file_write_or_reuse(ctx, mesh.data_hash, data, mesh.data_size);
    if(!hm_get(&ctx->store->meshes, mesh.data_hash)){
        RB_GpuAddress address = dot_model_store_add_mesh(ctx->store, &mesh);
        rn_upload_memory(ctx->renderer, address, data, cast(i64)mesh.data_size);
    }
    temp_arena_restore(temp);
    return(mesh);
}

////////////////////////////////////////////////////////////////
/// DOT_TEXTURE_ENCODE_FUNCTIONS

internal RN_PSO
dot_bake_pso_compute_create(RN_RenderCtx *renderer, String8 cs_path, String8 entry)
{
    RN_PSOComputeDesc desc = {
        .cs_path      = cs_path,
        .entry        = entry,
        .optimization = cast(RN_ShaderOptimizationLevel)dot_g_bake_shader_optimization_level,
    };
    RN_PSO pso = rn_pso_compute_create(renderer, &desc);
    return(pso);
}

internal void
dot_texture_encode_psos_init(RN_RenderCtx *renderer, DOT_TextureEncodePSOs *psos, bool compress)
{
    String8 mip_downsample_path = ShaderPathEngine("mip_downsample.comp");
    psos->compress       = compress;
    psos->mip_downsample = dot_bake_pso_compute_create(renderer, mip_downsample_path, str8());
    Assert(RB_HANDLE_VALID(psos->mip_downsample), "Could not create the mip downsample PSO");
    if(!compress){
        return;
    }
    String8 bc7_path = ShaderPathEngine("bc7_encode.comp");
    String8 bc5_path = ShaderPathEngine("bc5_encode.comp");
    psos->bc7_try_mode_456 = dot_bake_pso_compute_create(renderer, bc7_path, str8("TryMode456CS"));
    psos->bc7_try_mode_137 = dot_bake_pso_compute_create(renderer, bc7_path, str8("TryMode137CS"));
    psos->bc7_try_mode_02  = dot_bake_pso_compute_create(renderer, bc7_path, str8("TryMode02CS"));
    psos->bc7_encode_block = dot_bake_pso_compute_create(renderer, bc7_path, str8("EncodeBlockCS"));
    psos->bc5_encode       = dot_bake_pso_compute_create(renderer, bc5_path, str8());
    Assert(RB_HANDLE_VALID(psos->bc7_try_mode_456) && RB_HANDLE_VALID(psos->bc7_try_mode_137)
            && RB_HANDLE_VALID(psos->bc7_try_mode_02)  && RB_HANDLE_VALID(psos->bc7_encode_block)
            && RB_HANDLE_VALID(psos->bc5_encode), "Could not create the BC encode PSOs");
}

internal void
dot_texture_encode_psos_end(RN_RenderCtx *renderer, DOT_TextureEncodePSOs *psos)
{
    RN_PSO handles[] = { psos->bc7_try_mode_456, psos->bc7_try_mode_137, psos->bc7_try_mode_02, psos->bc7_encode_block, psos->bc5_encode, psos->mip_downsample };
    for EACH_INDEX(i, ArrayCount(handles)){
        if(RB_HANDLE_VALID(handles[i])){
            rn_pso_destroy(renderer, handles[i]);
        }
    }
}

internal void
dot_texture_encode_layout_compute(DOT_TextureEncodeLayout *layout, int width, int height, u8 mip_count, bool compress, DOT_ModelFileTexture *out)
{
    out->width     = cast(u32)width;
    out->height    = cast(u32)height;
    out->mip_count = mip_count;
    u64 cursor = 0;
    for(u32 mip = 0; mip < mip_count; ++mip){
        layout->mip_width[mip]       = cast(u32)DOT_MAX(width  >> mip, 1);
        layout->mip_height[mip]      = cast(u32)DOT_MAX(height >> mip, 1);
        layout->mip_blocks_x[mip]    = (layout->mip_width[mip] + 3) / 4;
        layout->mip_blocks[mip]      = layout->mip_blocks_x[mip] * ((layout->mip_height[mip] + 3) / 4);
        layout->mip_first_block[mip] = layout->total_blocks;
        layout->total_blocks  += layout->mip_blocks[mip];
        u64 pixel_bytes = cast(u64)layout->mip_width[mip] * layout->mip_height[mip] * DOT_RGBA8_CHANNELS;
        layout->pixels_size   += ALIGN_POW2(cast(i64)pixel_bytes, cast(i64)RB_GPU_ARENA_ALIGN);
        out->mip_sizes[mip]   = compress ? cast(u64)layout->mip_blocks[mip] * DOT_BC_BLOCK_BYTES : pixel_bytes;
        out->mip_offsets[mip] = dot_model_file_offset_push(&cursor, out->mip_sizes[mip], DOT_MODEL_FILE_ALIGN);
    }
    out->data_size = cursor;
}

internal i64
dot_texture_encode_bc7_candidates_size(DOT_TextureEncodeLayout *layout)
{
    return(cast(i64)(layout->total_blocks + DOT_TEXTURE_ENCODE_BC7_GROUP_BLOCKS) * DOT_BC_BLOCK_BYTES);
}

internal RB_GpuAddress
dot_bake_batch_scratch_alloc(DOT_BakeBatch *batch, i64 size)
{
    RB_GpuRange range = rb_gpu_arena_push_atomic(batch->scratch, size).gpu;
    Assert(range.gpu, "Bake scratch arena exhausted ({} requested), raise dot_g_bake_scratch_size_b", fmt_mem_size(cast(u64)size));
    return(range.gpu);
}

internal RB_CpuGpuRange
dot_bake_batch_readback_reserve(DOT_BakeBatch *batch, i64 size)
{
    RB_CpuGpuRange span = rb_gpu_arena_push_atomic(batch->readback, size);
    Assert(span.cpu, "Bake readback arena exhausted ({} requested), raise dot_g_bake_readback_size_b", fmt_mem_size(cast(u64)size));
    return(span);
}

internal RB_GpuAddress
dot_bake_batch_root_push(DOT_BakeBatch *batch, void *root, i64 size)
{
    RB_GpuRange range = rb_gpu_arena_push_data_atomic(batch->roots, root, size);
    Assert(range.gpu, "Bake roots arena exhausted ({} requested), raise dot_g_bake_roots_size_b", fmt_mem_size(cast(u64)size));
    return(range.gpu);
}

internal void
dot_texture_encode_upload(DOT_BakeBatch *batch, DOT_TextureEncodeLayout *layout, u8 *rgba, u8 mip_count, u64 readback_size)
{
    for(u32 mip = 0; mip < mip_count; ++mip){
        i64 level_size = cast(i64)layout->mip_width[mip] * layout->mip_height[mip] * DOT_RGBA8_CHANNELS;
        layout->mip_pixels[mip] = dot_bake_batch_scratch_alloc(batch, level_size);
    }
    i64 mip0_size = cast(i64)layout->mip_width[0] * layout->mip_height[0] * DOT_RGBA8_CHANNELS;
    RB_CpuGpuRange staging = rb_gpu_arena_push_atomic(batch->staging, mip0_size);
    Assert(staging.cpu, "Bake staging arena exhausted ({} requested), raise dot_g_bake_staging_size_b", fmt_mem_size(cast(u64)mip0_size));
    MEMORY_COPY(staging.cpu, rgba, cast(u64)mip0_size);
    rb_cmd_list_copy_memory(batch->cmd, staging.gpu, (RB_GpuRange){ layout->mip_pixels[0], mip0_size });
    rb_cmd_list_barrier(batch->cmd, RB_StageBit_Transfer, RB_AccessBit_TransferWrite, RB_StageBit_Compute, RB_AccessBit_ShaderRead);

    layout->readback = dot_bake_batch_readback_reserve(batch, cast(i64)readback_size);
    MEMORY_ZERO(layout->readback.cpu, readback_size);
}

internal void
dot_texture_encode_downsample(DOT_BakeBatch *batch, DOT_TextureEncodePSOs *psos, DOT_TextureEncodeLayout *layout, RN_MipDownsampleKind kind, u8 mip_count)
{
    if(mip_count <= 1){
        return;
    }
    RB_CommandList cmd = batch->cmd;
    rn_bind_pso(cmd, psos->mip_downsample);
    for(u32 mip = 1; mip < mip_count; ++mip){
        RN_MipDownsampleRoot root = {0};
        root.src        = layout->mip_pixels[mip - 1];
        root.dst        = layout->mip_pixels[mip];
        root.src_width  = layout->mip_width[mip - 1];
        root.src_height = layout->mip_height[mip - 1];
        root.dst_width  = layout->mip_width[mip];
        root.dst_height = layout->mip_height[mip];
        root.kind       = kind;
        u32 groups_x = (root.dst_width  + RN_MIP_DOWNSAMPLE_GROUP_DIM - 1) / RN_MIP_DOWNSAMPLE_GROUP_DIM;
        u32 groups_y = (root.dst_height + RN_MIP_DOWNSAMPLE_GROUP_DIM - 1) / RN_MIP_DOWNSAMPLE_GROUP_DIM;
        RB_GpuAddress root_address = dot_bake_batch_root_push(batch, &root, sizeof(root));
        rb_cmd_list_dispatch(cmd, root_address, groups_x, groups_y, 1);
        rb_cmd_list_barrier(cmd, RB_StageBit_Compute, RB_AccessBit_ShaderWrite, RB_StageBit_Compute, RB_AccessBit_ShaderRead);
    }
}

internal u8 *
dot_texture_encode_bc7(DOT_BakeBatch *batch, DOT_TextureEncodePSOs *psos, DOT_TextureEncodeLayout *layout, u8 *rgba, RN_MipDownsampleKind kind, DOT_ModelFileTexture *out)
{
    u8 mip_count     = cast(u8)out->mip_count;
    out->format_kind = kind == RN_MipDownsampleKind_Srgb ? RB_FormatKind_Bc7_Srgb : RB_FormatKind_Bc7_Unorm;

    DOT_TextureEncodeBC7Pass passes[7];
    u32 pass_count = 0;
    passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ psos->bc7_try_mode_456, 0, DOT_TEXTURE_ENCODE_BC7_GROUP_BLOCKS };
    passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ psos->bc7_try_mode_137, 1, 1 };
    passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ psos->bc7_try_mode_137, 3, 1 };
    passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ psos->bc7_try_mode_137, 7, 1 };
    if(dot_g_bake_bc7_three_subsets){
        passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ psos->bc7_try_mode_02, 0, 1 };
        passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ psos->bc7_try_mode_02, 2, 1 };
    }
    passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ psos->bc7_encode_block, 0, DOT_TEXTURE_ENCODE_BC7_GROUP_BLOCKS };

    dot_texture_encode_upload(batch, layout, rgba, mip_count, out->data_size);
    i64 candidates_size = dot_texture_encode_bc7_candidates_size(layout);
    RB_GpuAddress candidates = dot_bake_batch_scratch_alloc(batch, candidates_size);

    dot_texture_encode_downsample(batch, psos, layout, kind, mip_count);
    RB_CommandList cmd = batch->cmd;
    for(u32 p = 0; p < pass_count; ++p){
        DOT_TextureEncodeBC7Pass pass = passes[p];
        bool last = p == pass_count - 1;
        rn_bind_pso(cmd, pass.pso);
        for(u32 mip = 0; mip < mip_count; ++mip){
            RB_GpuAddress mip_candidates = candidates + layout->mip_first_block[mip] * DOT_BC_BLOCK_BYTES;
            for(u32 start = 0; start < layout->mip_blocks[mip]; start += DOT_TEXTURE_ENCODE_BC7_DISPATCH_BLOCKS){
                u32 dispatch_blocks = DOT_MIN(layout->mip_blocks[mip] - start, DOT_TEXTURE_ENCODE_BC7_DISPATCH_BLOCKS);
                RN_BC7EncodeRoot root = {0};
                root.pixels           = layout->mip_pixels[mip];
                root.in_buffer        = mip_candidates;
                root.out_buffer       = last ? layout->readback.gpu.gpu + out->mip_offsets[mip] : mip_candidates;
                root.tex_width        = layout->mip_width[mip];
                root.tex_height       = layout->mip_height[mip];
                root.num_block_x      = layout->mip_blocks_x[mip];
                root.mode_id          = pass.mode_id;
                root.start_block_id   = start;
                root.num_total_blocks = layout->mip_blocks[mip];
                root.alpha_weight     = 1.0f;
                RB_GpuAddress root_address = dot_bake_batch_root_push(batch, &root, sizeof(root));
                rb_cmd_list_dispatch(cmd, root_address, (dispatch_blocks + pass.blocks_per_group - 1) / pass.blocks_per_group, 1, 1);
            }
        }
        if(last){
            rb_cmd_list_barrier(cmd, RB_StageBit_Compute, RB_AccessBit_ShaderWrite, RB_StageBit_Host, RB_AccessBit_HostRead);
        }else{
            rb_cmd_list_barrier(cmd, RB_StageBit_Compute, RB_AccessBit_ShaderWrite, RB_StageBit_Compute, RB_AccessBit_ShaderRead | RB_AccessBit_ShaderWrite);
        }
    }
    return(cast(u8*)layout->readback.cpu);
}

internal u8 *
dot_texture_encode_rgba8(DOT_BakeBatch *batch, DOT_TextureEncodePSOs *psos, DOT_TextureEncodeLayout *layout, u8 *rgba, RN_MipDownsampleKind kind, DOT_ModelFileTexture *out)
{
    u8 mip_count     = cast(u8)out->mip_count;
    out->format_kind = kind == RN_MipDownsampleKind_Srgb ? RB_FormatKind_Rgba8_Srgb : RB_FormatKind_Rgba8_Unorm;

    dot_texture_encode_upload(batch, layout, rgba, mip_count, out->data_size);
    dot_texture_encode_downsample(batch, psos, layout, kind, mip_count);
    RB_CommandList cmd = batch->cmd;
    rb_cmd_list_barrier(cmd, RB_StageBit_Compute, RB_AccessBit_ShaderWrite, RB_StageBit_Transfer, RB_AccessBit_TransferRead);
    for(u32 mip = 0; mip < mip_count; ++mip){
        RB_GpuRange src = { layout->mip_pixels[mip], cast(i64)out->mip_sizes[mip] };
        RB_GpuRange dst = { layout->readback.gpu.gpu + out->mip_offsets[mip], cast(i64)out->mip_sizes[mip] };
        rb_cmd_list_copy_memory(cmd, src, dst);
    }
    rb_cmd_list_barrier(cmd, RB_StageBit_Transfer, RB_AccessBit_TransferWrite, RB_StageBit_Host, RB_AccessBit_HostRead);
    return(cast(u8*)layout->readback.cpu);
}

internal u8 *
dot_texture_encode_bc5(DOT_BakeBatch *batch, DOT_TextureEncodePSOs *psos, DOT_TextureEncodeLayout *layout, u8 *rgba, DOT_ModelFileTexture *out)
{
    u8 mip_count     = cast(u8)out->mip_count;
    out->format_kind = RB_FormatKind_Bc5_Rg;

    dot_texture_encode_upload(batch, layout, rgba, mip_count, out->data_size);
    dot_texture_encode_downsample(batch, psos, layout, RN_MipDownsampleKind_Normal, mip_count);
    RB_CommandList cmd = batch->cmd;
    rn_bind_pso(cmd, psos->bc5_encode);
    for(u32 mip = 0; mip < mip_count; ++mip){
        for(u32 start = 0; start < layout->mip_blocks[mip]; start += DOT_TEXTURE_ENCODE_BC5_DISPATCH_BLOCKS){
            u32 dispatch_blocks = DOT_MIN(layout->mip_blocks[mip] - start, DOT_TEXTURE_ENCODE_BC5_DISPATCH_BLOCKS);
            RN_BC5EncodeRoot root = {0};
            root.pixels           = layout->mip_pixels[mip];
            root.out_buffer       = layout->readback.gpu.gpu + out->mip_offsets[mip];
            root.tex_width        = layout->mip_width[mip];
            root.tex_height       = layout->mip_height[mip];
            root.num_block_x      = layout->mip_blocks_x[mip];
            root.start_block_id   = start;
            root.num_total_blocks = layout->mip_blocks[mip];
            RB_GpuAddress root_address = dot_bake_batch_root_push(batch, &root, sizeof(root));
            rb_cmd_list_dispatch(cmd, root_address, (dispatch_blocks + DOT_TEXTURE_ENCODE_BC5_GROUP_BLOCKS - 1) / DOT_TEXTURE_ENCODE_BC5_GROUP_BLOCKS, 1, 1);
        }
    }
    rb_cmd_list_barrier(cmd, RB_StageBit_Compute, RB_AccessBit_ShaderWrite, RB_StageBit_Host, RB_AccessBit_HostRead);
    return(cast(u8*)layout->readback.cpu);
}

////////////////////////////////////////////////////////////////
/// DOT_BC_QUALITY_FUNCTIONS

internal void
dot_bc4_palette(const u8 *bc4_block, u32 palette[DOT_BC4_PALETTE_SIZE])
{
    u32 endpoint0 = bc4_block[0];
    u32 endpoint1 = bc4_block[1];
    palette[0] = endpoint0;
    palette[1] = endpoint1;
    if(endpoint0 > endpoint1){
        for(u32 i = 2; i < 8; ++i){
            palette[i] = ((8 - i) * endpoint0 + (i - 1) * endpoint1 + 3) / 7;
        }
    }else{
        for(u32 i = 2; i < 6; ++i){
            palette[i] = ((6 - i) * endpoint0 + (i - 1) * endpoint1 + 2) / 5;
        }
        palette[6] = 0;
        palette[7] = 255;
    }
}

internal void
dot_bc4_decode_block(const u8 *bc4_block, u8 pixels[DOT_BC_BLOCK_PIXELS])
{
    u32 palette[DOT_BC4_PALETTE_SIZE];
    dot_bc4_palette(bc4_block, palette);
    u64 indices = 0;
    for(u32 i = 0; i < DOT_BC4_INDEX_BYTES; ++i){
        indices |= cast(u64)bc4_block[DOT_BC4_ENDPOINT_BYTES + i] << (8 * i);
    }
    for(u32 pixel = 0; pixel < DOT_BC_BLOCK_PIXELS; ++pixel){
        u32 index = cast(u32)(indices >> (DOT_BC4_INDEX_BITS * pixel)) & DOT_BC4_INDEX_MASK;
        pixels[pixel] = cast(u8)palette[index];
    }
}

internal f64
dot_bc5_psnr(const u8 *bc5_blocks, const u8 *rgba, u32 width, u32 height)
{
    u32 blocks_x = (width  + DOT_BC_BLOCK_DIM - 1) / DOT_BC_BLOCK_DIM;
    u32 blocks_y = (height + DOT_BC_BLOCK_DIM - 1) / DOT_BC_BLOCK_DIM;
    f64 squared_error_sum = 0.0;
    u64 sample_count      = 0;
    for(u32 block_y = 0; block_y < blocks_y; ++block_y){
        for(u32 block_x = 0; block_x < blocks_x; ++block_x){
            const u8 *bc5_block = bc5_blocks + (cast(u64)block_y * blocks_x + block_x) * DOT_BC_BLOCK_BYTES;
            for(u32 channel = 0; channel < DOT_BC5_CHANNELS; ++channel){
                u8 decoded[DOT_BC_BLOCK_PIXELS];
                dot_bc4_decode_block(bc5_block + channel * DOT_BC4_BLOCK_BYTES, decoded);
                for(u32 pixel = 0; pixel < DOT_BC_BLOCK_PIXELS; ++pixel){
                    u32 x = DOT_MIN(block_x * DOT_BC_BLOCK_DIM + pixel % DOT_BC_BLOCK_DIM, width  - 1);
                    u32 y = DOT_MIN(block_y * DOT_BC_BLOCK_DIM + pixel / DOT_BC_BLOCK_DIM, height - 1);
                    i32 source = rgba[(cast(u64)y * width + x) * DOT_RGBA8_CHANNELS + channel];
                    i32 diff   = cast(i32)decoded[pixel] - source;
                    squared_error_sum += cast(f64)(diff * diff);
                    sample_count      += 1;
                }
            }
        }
    }
    f64 mean_squared_error = squared_error_sum / cast(f64)sample_count;
    return(mean_squared_error > 0.0 ? 10.0 * log10(255.0 * 255.0 / mean_squared_error) : INFINITY);
}

////////////////////////////////////////////////////////////////
/// DOT_BAKE_BATCH_FUNCTIONS

internal void
dot_bake_batch_begin(DOT_BakeBatch *batch)
{
    rb_cmd_allocator_reset(batch->pool);
    batch->cmd = rb_cmd_list_begin(batch->pool);
}

internal void
dot_bake_batch_submit(DOT_ModelBakeCtx *ctx, DOT_BakeBatch *batch)
{
    if(!batch->texture_count){
        return;
    }
    rb_cmd_list_end(batch->cmd);
    batch->completion = rn_standalone_submit(ctx->renderer, batch->cmd);
    batch->cmd        = (RB_CommandList){0};
    batch->submitted  = true;
}

internal void
dot_bake_batch_flush_wait(DOT_ModelBakeCtx *ctx, DOT_BakeBatch *batch)
{
    rb_cmd_list_end(batch->cmd);
    RB_TimelinePoint completion = rn_standalone_submit(ctx->renderer, batch->cmd);
    DOT_PROFILE_BLOCK("Bake batch flush wait"){
        rb_timeline_wait(completion);
    }
    batch->cmd = rb_cmd_list_begin(batch->pool);
}

internal void
dot_bake_batch_wait(DOT_BakeBatch *batch)
{
    if(!batch->submitted){
        return;
    }
    DOT_PROFILE_BLOCK("Bake batch wait"){
        rb_timeline_wait(batch->completion);
    }
}

internal void
dot_bake_batch_readback_to_file_and_store(DOT_ModelBakeCtx *ctx, DOT_BakeBatch *batch)
{
    Assert(batch->submitted || !batch->texture_count, "Bake batch read back before its GPU work was submitted");
    for(u32 i = 0; i < batch->texture_count; ++i){
        DOT_BakeBatchTexture *recorded = &batch->textures[i];
        DOT_ModelFileTexture *texture  = &ctx->textures[recorded->texture_index];
        DOT_ModelFileTextureHashSeed seed = { .kind = DOT_ModelFileDataKind_Texture, .width = texture->width, .height = texture->height, .format_kind = texture->format_kind, .mip_count = texture->mip_count };
        u64 seed_hash        = hash_xxh3_u64(&seed, sizeof(seed));
        texture->data_hash   = hash_xxh3_128(recorded->readback_data, texture->data_size, seed_hash);
        texture->data_offset = dot_model_file_write_or_reuse(ctx, texture->data_hash, recorded->readback_data, texture->data_size);
        if(!hm_get(&ctx->store->textures, texture->data_hash)){
            RN_RenderCtx *renderer = ctx->renderer;
            RB_Texture handle = dot_model_store_add_texture(ctx->store, texture);
            RN_UploadTextureRegion regions[DOT_MODEL_FILE_MAX_MIPS] = {0};
            for(u32 mip = 0; mip < texture->mip_count; ++mip){
                regions[mip].copy = (RB_TextureCopyDesc){ .mip_level = mip };
                regions[mip].size = cast(i64)texture->mip_sizes[mip];
            }
            rn_upload_texture_reserve(renderer, handle, regions, texture->mip_count);
            for(u32 mip = 0; mip < texture->mip_count; ++mip){
                MEMORY_COPY(regions[mip].staging, recorded->readback_data + texture->mip_offsets[mip], cast(u64)regions[mip].size);
            }
            rn_upload_commit(renderer);
        }
    }
    batch->texture_count = 0;
    batch->submitted     = false;
    rb_gpu_arena_reset(batch->staging);
    rb_gpu_arena_reset(batch->scratch);
    rb_gpu_arena_reset(batch->readback);
    rb_gpu_arena_reset(batch->roots);
}

internal void
dot_bake_batch_swap_wait(DOT_ModelBakeCtx *ctx)
{
    dot_bake_batch_submit(ctx, &ctx->batches[ctx->recording_batch]);
    ctx->recording_batch = (ctx->recording_batch + 1) % DOT_BAKE_BATCH_COUNT;
    DOT_BakeBatch *next = &ctx->batches[ctx->recording_batch];
    dot_bake_batch_wait(next);
    dot_bake_batch_readback_to_file_and_store(ctx, next);
    dot_bake_batch_begin(next);
}

internal void
dot_bake_batch_wait_all(DOT_ModelBakeCtx *ctx)
{
    for EACH_INDEX(i, DOT_BAKE_BATCH_COUNT){
        dot_bake_batch_swap_wait(ctx);
    }
}

////////////////////////////////////////////////////////////////
/// DOT_TEXTURE_ENCODE_RECORD_FUNCTIONS

internal void
dot_texture_encode_record(DOT_ModelBakeCtx *ctx, u32 texture_index, String8 path, DOT_ModelBakeTextureUseFlags use)
{
    DOT_TextureEncodePSOs *psos = &ctx->texture_psos;
    DOT_ModelFileTexture  *texture   = &ctx->textures[texture_index];
    if(DOT_BITS_MULTIPLE(use)){
        log_warning("Texture {} is used as more than one kind (use flags 0x{x}), baking it as the first of Color, Normal, Data", fmt_str8(path), fmt_uint(use));
    }
    RN_MipDownsampleKind mip_kind = RN_MipDownsampleKind_Unorm;
    if(DOT_BITS_ANY(use, DOT_ModelBakeTextureUseBit_Color)){
        mip_kind = RN_MipDownsampleKind_Srgb;
    }else if(DOT_BITS_ANY(use, DOT_ModelBakeTextureUseBit_Normal)){
        mip_kind = RN_MipDownsampleKind_Normal;
    }
    TempArena temp = temp_arena_start(ctx->arena);
    String8 file_data = os_read_entire_file(temp.arena, path);
    if(!file_data.size){
        temp_arena_restore(temp);
        return;
    }

    bool is_hdr    = stbi_is_hdr_from_memory(file_data.str, cast(int)file_data.size);
    bool is_16_bit = is_hdr || stbi_is_16_bit_from_memory(file_data.str, cast(int)file_data.size);
    Assert(!is_16_bit, "TODO: 16-bit and HDR textures are not supported yet ({})", fmt_str8(path));

    stbi_allocator alloc = {.alloc = dot_stbi_alloc, .realloc = dot_stbi_realloc, .user = temp.arena};
    stbi_allocator_set(&alloc);
    int width  = 0;
    int height = 0;
    u8 *data   = NULL;

    DOT_PROFILE_BLOCK("Bake texture decode")
    {
        if(is_hdr){
            data = cast(u8*)stbi_loadf_from_memory(file_data.str, cast(int)file_data.size, &width, &height, NULL, STBI_rgb_alpha);
        }else if(is_16_bit){
            data = cast(u8*)stbi_load_16_from_memory(file_data.str, cast(int)file_data.size, &width, &height, NULL, STBI_rgb_alpha);
        }else{
            data = stbi_load_from_memory(file_data.str, cast(int)file_data.size, &width, &height, NULL, STBI_rgb_alpha);
        }
    }

    stbi_allocator_unset();
    if(!data){
        log_warning("Could not decode texture {}", fmt_str8(path));
        temp_arena_restore(temp);
        return;
    }

    u8 mip_count = 1;
    for(int w = width, h = height; w > 1 || h > 1; w = DOT_MAX(w / 2, 1), h = DOT_MAX(h / 2, 1)){
        mip_count++;
    }
    Assert(mip_count <= DOT_MODEL_FILE_MAX_MIPS, "Texture {} has too many mips ({})", fmt_str8(path), fmt_uint(mip_count));
    bool compress = psos->compress;
    bool bc5      = compress && use == DOT_ModelBakeTextureUseBit_Normal;
    bool bc7      = compress && !bc5;
    DOT_TextureEncodeLayout layout = {0};
    dot_texture_encode_layout_compute(&layout, width, height, mip_count, compress, texture);
    i64 scratch_size  = layout.pixels_size + (bc7 ? dot_texture_encode_bc7_candidates_size(&layout) : 0);
    i64 readback_size = cast(i64)texture->data_size;
    i64 staging_size  = cast(i64)width * height * DOT_RGBA8_CHANNELS;
    DOT_BakeBatch *batch = &ctx->batches[ctx->recording_batch];
    b32 scratch_fits  = rb_gpu_arena_fits(batch->scratch, scratch_size);
    b32 readback_fits = rb_gpu_arena_fits(batch->readback, readback_size);
    b32 staging_fits  = rb_gpu_arena_fits(batch->staging, staging_size);
    b32 batch_full    = !scratch_fits || !readback_fits || !staging_fits;
    if(batch_full){
        dot_bake_batch_swap_wait(ctx);
        batch = &ctx->batches[ctx->recording_batch];
    }

    u8 *readback_data = NULL;
    if(bc5){
        DOT_PROFILE_BLOCK("Bake BC5 record"){
            readback_data = dot_texture_encode_bc5(batch, psos, &layout, data, texture);
        }
        if(dot_g_bake_report_bc5_quality){
            dot_bake_batch_flush_wait(ctx, batch);
            f64 psnr = dot_bc5_psnr(readback_data, data, cast(u32)width, cast(u32)height);
            log_info("BC5 {}: {.2} dB PSNR on mip 0", fmt_str8(path), fmt_float(psnr));
        }
    }else if(bc7){
        DOT_PROFILE_BLOCK("Bake BC7 record"){
            readback_data = dot_texture_encode_bc7(batch, psos, &layout, data, mip_kind, texture);
        }
    }else{
        DOT_PROFILE_BLOCK("Bake RGBA8 record"){
            readback_data = dot_texture_encode_rgba8(batch, psos, &layout, data, mip_kind, texture);
        }
    }
    batch->textures[batch->texture_count++] = (DOT_BakeBatchTexture){ .texture_index = texture_index, .readback_data = readback_data };
    temp_arena_restore(temp);
}

////////////////////////////////////////////////////////////////
/// DOT_MODEL_BAKE_MATERIAL_FUNCTIONS

internal DOT_ModelFileSampler
dot_model_file_sampler_from_cgltf_sampler(cgltf_sampler *sampler)
{
    DOT_ModelFileSampler result = {0};
    result.mag_filter = sampler->mag_filter == cgltf_filter_type_linear ? RB_SamplerFilterKind_Linear : RB_SamplerFilterKind_Nearest;
    switch(sampler->min_filter){
    case cgltf_filter_type_undefined:
    case cgltf_filter_type_nearest:
        result.min_filter = RB_SamplerFilterKind_Nearest;
    break;
    case cgltf_filter_type_linear:
        result.min_filter = RB_SamplerFilterKind_Linear;
    break;
    case cgltf_filter_type_linear_mipmap_nearest:
        result.min_filter    = RB_SamplerFilterKind_Linear;
        result.mipmap_filter = RB_SamplerMipmapFilterKind_Nearest;
    break;
    case cgltf_filter_type_linear_mipmap_linear:
        result.min_filter    = RB_SamplerFilterKind_Linear;
        result.mipmap_filter = RB_SamplerMipmapFilterKind_Linear;
    break;
    case cgltf_filter_type_nearest_mipmap_nearest:
        result.min_filter    = RB_SamplerFilterKind_Nearest;
        result.mipmap_filter = RB_SamplerMipmapFilterKind_Nearest;
    break;
    case cgltf_filter_type_nearest_mipmap_linear:
        result.min_filter    = RB_SamplerFilterKind_Nearest;
        result.mipmap_filter = RB_SamplerMipmapFilterKind_Linear;
    break;
    }

    switch(sampler->wrap_s){
    case cgltf_wrap_mode_clamp_to_edge  : result.address_mode_u = RB_SamplerAddressModeKind_ClampToEdge; break;
    case cgltf_wrap_mode_mirrored_repeat: result.address_mode_u = RB_SamplerAddressModeKind_MirroredRepeat; break;
    case cgltf_wrap_mode_repeat         : result.address_mode_u = RB_SamplerAddressModeKind_Repeat; break;
    }
    switch(sampler->wrap_t){
    case cgltf_wrap_mode_clamp_to_edge  : result.address_mode_v = RB_SamplerAddressModeKind_ClampToEdge; break;
    case cgltf_wrap_mode_mirrored_repeat: result.address_mode_v = RB_SamplerAddressModeKind_MirroredRepeat; break;
    case cgltf_wrap_mode_repeat         : result.address_mode_v = RB_SamplerAddressModeKind_Repeat; break;
    }
    return(result);
}

internal void
dot_model_file_material_texture_set(
    const cgltf_data *gltf_data,
    const DOT_ModelFileTexture *textures,
    cgltf_texture_view *view,
    RN_MaterialData *material,
    RN_PBRTextureKind kind)
{
    StaticAssert(RN_MaterialFeatureBit_ColorTexture     == 1 << RN_PBRTextureKind_Diffuse,   "Texture feature bits must be 1 << RN_PBRTextureKind");
    StaticAssert(RN_MaterialFeatureBit_NormalTexture    == 1 << RN_PBRTextureKind_Normal,    "Texture feature bits must be 1 << RN_PBRTextureKind");
    StaticAssert(RN_MaterialFeatureBit_RoughnessTexture == 1 << RN_PBRTextureKind_Roughness, "Texture feature bits must be 1 << RN_PBRTextureKind");
    StaticAssert(RN_MaterialFeatureBit_OcclusionTexture == 1 << RN_PBRTextureKind_Occlusion, "Texture feature bits must be 1 << RN_PBRTextureKind");
    StaticAssert(RN_MaterialFeatureBit_EmissiveTexture  == 1 << RN_PBRTextureKind_Emissive,  "Texture feature bits must be 1 << RN_PBRTextureKind");
    if(!view->texture || !view->texture->image){
        return;
    }
    u32 texture_index = cast(u32)cgltf_image_index(gltf_data, view->texture->image);
    if(!textures[texture_index].mip_count){
        return;
    }
    material->texture_slots[kind] = texture_index + 1;
    if(view->texture->sampler){
        u32 sampler_index = cast(u32)cgltf_sampler_index(gltf_data, view->texture->sampler);
        material->sampler_slots[kind] = sampler_index + 1;
    }
    material->feature_flags |= 1u << kind;
}

internal DOT_ModelFileMaterial
dot_model_file_material_from_cgltf_material(const cgltf_data *gltf_data, const DOT_ModelFileTexture *textures, cgltf_material *gltf_material)
{
    DOT_ModelFileMaterial file_material = {0};
    RN_MaterialData *material = &file_material.material;
    material->base_color_factor = v4(1,1,1,1);
    material->metallic_factor   = 1.0f;
    material->roughness_factor  = 1.0f;
    material->occlusion_factor  = 1.0f;
    if(!gltf_material){
        return(file_material);
    }

    if(gltf_material->has_pbr_metallic_roughness){
        cgltf_pbr_metallic_roughness *pbr = &gltf_material->pbr_metallic_roughness;
        material->base_color_factor = v4(pbr->base_color_factor[0], pbr->base_color_factor[1], pbr->base_color_factor[2], pbr->base_color_factor[3]);
        material->metallic_factor   = pbr->metallic_factor;
        material->roughness_factor  = pbr->roughness_factor;
        dot_model_file_material_texture_set(gltf_data, textures, &pbr->base_color_texture, material, RN_PBRTextureKind_Diffuse);
    }
    material->emissive_factor = v3(gltf_material->emissive_factor[0], gltf_material->emissive_factor[1], gltf_material->emissive_factor[2]);
    dot_model_file_material_texture_set(gltf_data, textures, &gltf_material->emissive_texture,  material, RN_PBRTextureKind_Emissive);
    dot_model_file_material_texture_set(gltf_data, textures, &gltf_material->occlusion_texture, material, RN_PBRTextureKind_Occlusion);
    dot_model_file_material_texture_set(gltf_data, textures, &gltf_material->normal_texture,    material, RN_PBRTextureKind_Normal);
    if(material->feature_flags & RN_MaterialFeatureBit_OcclusionTexture){
        material->occlusion_factor = gltf_material->occlusion_texture.scale;
    }
    return(file_material);
}

////////////////////////////////////////////////////////////////
/// DOT_MODEL_IMPORTER_FUNCTIONS

internal void
dot_model_importer_init(DOT_ModelImporter *importer, RN_RenderCtx *renderer)
{
    RB_Device device = renderer->device;
    importer->renderer = renderer;
    for EACH_INDEX(i, DOT_BAKE_BATCH_COUNT){
        importer->batch_command_allocator[i] = rb_cmd_allocator_create(device, RB_QueueKind_General);
        importer->batch_staging[i]  = rb_gpu_arena_create(device, RB_MemoryKind_Staging,  dot_g_bake_staging_size_b);
        importer->batch_scratch[i]  = rb_gpu_arena_create(device, RB_MemoryKind_GpuOnly,  dot_g_bake_scratch_size_b);
        importer->batch_readback[i] = rb_gpu_arena_create(device, RB_MemoryKind_Readback, dot_g_bake_readback_size_b);
        importer->batch_roots[i]    = rb_gpu_arena_create(device, RB_MemoryKind_CpuToGpu, dot_g_bake_roots_size_b);
    }
    os_directory_create_if_not_exists(str8("build"));
    os_directory_create_if_not_exists(dot_model_cache_path);
}

internal void
dot_model_importer_end(DOT_ModelImporter *importer)
{
    for EACH_INDEX(i, DOT_BAKE_BATCH_COUNT){
        rb_cmd_allocator_destroy(importer->batch_command_allocator[i]);
        rb_gpu_arena_destroy(&importer->batch_staging[i]);
        rb_gpu_arena_destroy(&importer->batch_scratch[i]);
        rb_gpu_arena_destroy(&importer->batch_readback[i]);
        rb_gpu_arena_destroy(&importer->batch_roots[i]);
    }
    MEMORY_ZERO_STRUCT(importer);
}

////////////////////////////////////////////////////////////////
/// DOT_MODEL_IMPORT_FUNCTIONS

internal DOT_Model
dot_model_import(DOT_ModelImporter *importer, DOT_ModelStore *store, String8 gltf_path, String8 baked_path, bool compress)
{
    RN_RenderCtx *renderer = importer->renderer;
    DOT_Model model = {0};
    Scratch s = scratch_begin(0,0);
    cgltf_data *gltf_data = NULL;
    DOT_PROFILE_BLOCK("Bake glTF load"){
        gltf_data = dot_gltf_load_from_path(s.arena, gltf_path);
    }
    if(!gltf_data || !gltf_data->scene){
        log_warning("Could not bake {}, failed to load the glTF or it has no default scene", fmt_str8(gltf_path));
        scratch_end(s);
        return(model);
    }

    DOT_ModelFileHeader header = {0};
    header.magic   = DOT_MODEL_FILE_MAGIC;
    header.version = DOT_MODEL_FILE_VERSION;

    u32 *mesh_first = push_array(s.arena, u32, gltf_data->meshes_count);
    for(cgltf_size m = 0; m < gltf_data->meshes_count; ++m){
        mesh_first[m] = header.mesh_count;
        header.mesh_count += cast(u32)gltf_data->meshes[m].primitives_count;
    }
    cgltf_scene *scene = gltf_data->scene;
    for(cgltf_size n = 0; n < scene->nodes_count; ++n){
        cgltf_mesh *mesh = scene->nodes[n]->mesh;
        header.submesh_count += mesh ? cast(u32)mesh->primitives_count : 0;
    }
    header.material_count = cast(u32)gltf_data->materials_count + 1;
    header.texture_count  = cast(u32)gltf_data->images_count;
    header.sampler_count  = cast(u32)gltf_data->samplers_count;

    u64 cursor = sizeof(DOT_ModelFileHeader);
    header.meshes_offset    = dot_model_file_offset_push(&cursor, header.mesh_count     * sizeof(DOT_ModelFileMesh),     DOT_MODEL_FILE_TABLE_ALIGN);
    header.submeshes_offset = dot_model_file_offset_push(&cursor, header.submesh_count  * sizeof(DOT_ModelFileSubmesh),  DOT_MODEL_FILE_TABLE_ALIGN);
    header.materials_offset = dot_model_file_offset_push(&cursor, header.material_count * sizeof(DOT_ModelFileMaterial), DOT_MODEL_FILE_TABLE_ALIGN);
    header.textures_offset  = dot_model_file_offset_push(&cursor, header.texture_count  * sizeof(DOT_ModelFileTexture),  DOT_MODEL_FILE_TABLE_ALIGN);
    header.samplers_offset  = dot_model_file_offset_push(&cursor, header.sampler_count  * sizeof(DOT_ModelFileSampler),  DOT_MODEL_FILE_TABLE_ALIGN);

    DOT_ModelFileMesh     *meshes    = push_array(s.arena, DOT_ModelFileMesh,     header.mesh_count);
    DOT_ModelFileSubmesh  *submeshes = push_array(s.arena, DOT_ModelFileSubmesh,  header.submesh_count);
    DOT_ModelFileMaterial *materials = push_array(s.arena, DOT_ModelFileMaterial, header.material_count);
    DOT_ModelFileTexture  *textures  = push_array(s.arena, DOT_ModelFileTexture,  header.texture_count);
    DOT_ModelFileSampler  *samplers  = push_array(s.arena, DOT_ModelFileSampler,  header.sampler_count);

    String8 tmp_path = str8_fmt(s.arena, "{}.tmp", fmt_str8(baked_path));
    DOT_ModelBakeCtx ctx = {0};
    ctx.arena        = s.arena;
    ctx.renderer     = renderer;
    ctx.store        = store;
    ctx.textures     = textures;
    ctx.file         = os_file_open(tmp_path, OS_FileAccessFlag_Write | OS_FileAccessFlag_Create | OS_FileAccessFlag_Truncate);
    ctx.file_ok      = os_file_is_open(ctx.file);
    ctx.file_cursor  = cursor;
    ctx.written_data = dot_model_file_written_data_create(s.arena, cast(u64)header.texture_count + header.mesh_count);
    for EACH_INDEX(i, DOT_BAKE_BATCH_COUNT){
        ctx.batches[i].pool     = importer->batch_command_allocator[i];
        ctx.batches[i].staging  = &importer->batch_staging[i];
        ctx.batches[i].scratch  = &importer->batch_scratch[i];
        ctx.batches[i].readback = &importer->batch_readback[i];
        ctx.batches[i].roots    = &importer->batch_roots[i];
        ctx.batches[i].textures = push_array(s.arena, DOT_BakeBatchTexture, header.texture_count);
    }
    dot_bake_batch_begin(&ctx.batches[ctx.recording_batch]);

    DOT_ModelBakeTextureUseFlags *texture_use = push_array(s.arena, DOT_ModelBakeTextureUseFlags, header.texture_count);
    for(cgltf_size i = 0; i < gltf_data->materials_count; ++i){
        cgltf_material *material = &gltf_data->materials[i];
        struct { cgltf_texture_view *view; DOT_ModelBakeTextureUseFlags use; } views[] = {
            { &material->pbr_metallic_roughness.base_color_texture,         DOT_ModelBakeTextureUseBit_Color  },
            { &material->emissive_texture,                                  DOT_ModelBakeTextureUseBit_Color  },
            { &material->normal_texture,                                    DOT_ModelBakeTextureUseBit_Normal },
            { &material->pbr_metallic_roughness.metallic_roughness_texture, DOT_ModelBakeTextureUseBit_Data   },
            { &material->occlusion_texture,                                 DOT_ModelBakeTextureUseBit_Data   },
        };
        for EACH_INDEX(v, ArrayCount(views)){
            if(views[v].view->texture && views[v].view->texture->image){
                texture_use[cgltf_image_index(gltf_data, views[v].view->texture->image)] |= views[v].use;
            }
        }
    }

    if(header.texture_count){
        dot_texture_encode_psos_init(renderer, &ctx.texture_psos, compress);
    }
    String8 folder = str8_chop_last_slash(gltf_path);
    DOT_PROFILE_BLOCK("Bake textures"){
        for(u32 i = 0; i < header.texture_count; ++i){
            String8 image_path = str8_fmt(s.arena, "{}/{}", fmt_str8(folder), fmt_cstr(gltf_data->images[i].uri));
            dot_texture_encode_record(&ctx, i, image_path, texture_use[i]);
        }
        dot_bake_batch_wait_all(&ctx);
    }
    if(header.texture_count){
        dot_texture_encode_psos_end(renderer, &ctx.texture_psos);
    }
    DOT_PROFILE_BLOCK("Bake meshes"){
        for(cgltf_size m = 0; m < gltf_data->meshes_count; ++m){
            cgltf_mesh *mesh = &gltf_data->meshes[m];
            for(cgltf_size p = 0; p < mesh->primitives_count; ++p){
                u32 mesh_index = mesh_first[m] + cast(u32)p;
                meshes[mesh_index] = dot_mesh_bake(&ctx, &mesh->primitives[p]);
            }
        }
    }

    for(u32 i = 0; i < header.sampler_count; ++i){
        samplers[i] = dot_model_file_sampler_from_cgltf_sampler(&gltf_data->samplers[i]);
    }
    for(cgltf_size i = 0; i < gltf_data->materials_count; ++i){
        materials[i] = dot_model_file_material_from_cgltf_material(gltf_data, textures, &gltf_data->materials[i]);
    }
    u32 default_material = header.material_count - 1;
    materials[default_material] = dot_model_file_material_from_cgltf_material(gltf_data, textures, NULL);

    u32 submesh_count = 0;
    for(cgltf_size n = 0; n < scene->nodes_count; ++n){
        cgltf_node *node = scene->nodes[n];
        if(!node->mesh){
            continue;
        }
        f32x4x4 transform;
        cgltf_node_transform_world(node, cast(cgltf_float*)&transform);
        u32 first = mesh_first[cgltf_mesh_index(gltf_data, node->mesh)];
        for(cgltf_size p = 0; p < node->mesh->primitives_count; ++p){
            if(!meshes[first + p].data_size){
                continue;
            }
            cgltf_material *material = node->mesh->primitives[p].material;
            DOT_ModelFileSubmesh *submesh = &submeshes[submesh_count++];
            submesh->transform      = transform;
            submesh->mesh_index     = first + cast(u32)p;
            submesh->material_index = material ? cast(u32)cgltf_material_index(gltf_data, material) : default_material;
        }
    }
    header.submesh_count = submesh_count;
    header.file_size     = ctx.file_cursor;

    DOT_ModelFileTables tables = {
        .header    = header,
        .meshes    = meshes,
        .submeshes = submeshes,
        .materials = materials,
        .textures  = textures,
        .samplers  = samplers,
    };
    model = dot_model_from_tables(store, &tables);
    DOT_PROFILE_BLOCK("Bake upload flush"){
        rn_upload_flush(renderer);
    }

    if(ctx.file_ok){
        i64 meshes_size    = cast(i64)(header.mesh_count     * sizeof(DOT_ModelFileMesh));
        i64 submeshes_size = cast(i64)(header.submesh_count  * sizeof(DOT_ModelFileSubmesh));
        i64 materials_size = cast(i64)(header.material_count * sizeof(DOT_ModelFileMaterial));
        i64 textures_size  = cast(i64)(header.texture_count  * sizeof(DOT_ModelFileTexture));
        i64 samplers_size  = cast(i64)(header.sampler_count  * sizeof(DOT_ModelFileSampler));
        i64 header_size    = cast(i64)sizeof(header);
        ctx.file_ok = os_file_write_at(ctx.file, header.meshes_offset,    meshes,    cast(u64)meshes_size)    == meshes_size
            && os_file_write_at(ctx.file, header.submeshes_offset, submeshes, cast(u64)submeshes_size) == submeshes_size
            && os_file_write_at(ctx.file, header.materials_offset, materials, cast(u64)materials_size) == materials_size
            && os_file_write_at(ctx.file, header.textures_offset,  textures,  cast(u64)textures_size)  == textures_size
            && os_file_write_at(ctx.file, header.samplers_offset,  samplers,  cast(u64)samplers_size)  == samplers_size
            && os_file_write_at(ctx.file, 0,                       &header,   cast(u64)header_size)    == header_size;
    }
    os_file_close(ctx.file);

    if(ctx.file_ok){
        ctx.file_ok = os_file_move(tmp_path, baked_path);
    }
    if(!ctx.file_ok){
        log_warning("Could not write baked model {}, the model is loaded but will be baked again next run", fmt_str8(baked_path));
        os_file_delete(tmp_path);
    }else{
        log_info("Baked {}: {}, {} of duplicate mesh/texture data reused instead of written", fmt_str8(baked_path), fmt_mem_size(header.file_size), fmt_mem_size(ctx.written_data.reused_bytes));
    }
    scratch_end(s);
    return(model);
}
