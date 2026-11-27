////////////////////////////////////////////////////////////////
/// DOT_MODEL_BAKE_SETTINGS

DOT_SETTING(b32,"Bake", dot_g_bake_bc7_three_subsets, false);
DOT_SETTING(b32,"Bake", dot_g_bake_report_bc5_quality, false);
DOT_BOOT_SETTING(u32,"Bake", dot_g_bake_scratch_size_b, DOT_MB(128));  // per bake batch
DOT_BOOT_SETTING(u32,"Bake", dot_g_bake_readback_size_b, DOT_MB(64));  // per bake batch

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

global read_only String8 dot_model_cache_path = str8_lit("build/cache/");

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

// The header and tables of one .dotm, either read from the file or filled in by a bake
typedef struct DOT_ModelFileTables
{
    DOT_ModelFileHeader    header;
    DOT_ModelFileMesh     *meshes;
    DOT_ModelFileSubmesh  *submeshes;
    DOT_ModelFileMaterial *materials;
    DOT_ModelFileTexture  *textures;
    DOT_ModelFileSampler  *samplers;
}DOT_ModelFileTables;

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

// Compute pipelines for encoding textures: mip generation and the BC7/BC5 encoders. The memory
// they work in comes from the renderer's upload and frame heaps and the bake batch's scratch and readback arenas
typedef struct DOT_TextureEncodePipelines
{
    bool        compress;
    RN_Pipeline bc7_try_mode_456;
    RN_Pipeline bc7_try_mode_137;
    RN_Pipeline bc7_try_mode_02;
    RN_Pipeline bc7_encode_block;
    RN_Pipeline bc5_encode;
    RN_Pipeline mip_downsample;
}DOT_TextureEncodePipelines;

// One texture's mip chain as the encoders see it: per-mip sizes and BC block counts, where each
// mip's pixels live in GPU scratch, and the readback span the final mip data lands in
typedef struct DOT_TextureEncodeLayout
{
    u32           mip_width[DOT_MODEL_FILE_MAX_MIPS];
    u32           mip_height[DOT_MODEL_FILE_MAX_MIPS];
    u32           mip_blocks_x[DOT_MODEL_FILE_MAX_MIPS];
    u32           mip_blocks[DOT_MODEL_FILE_MAX_MIPS];
    u64           mip_first_block[DOT_MODEL_FILE_MAX_MIPS];
    RB_GpuAddress mip_pixels[DOT_MODEL_FILE_MAX_MIPS];
    u64           total_blocks;
    i64           pixels_size;
    RB_CpuGpuSpan readback;
}DOT_TextureEncodeLayout;

// One pass of the BC7 encoder: which entry point, which mode it tries, and how many BC blocks one
// thread group covers
typedef struct DOT_TextureEncodeBC7Pass
{
    RN_Pipeline pipeline;
    u32         mode_id;
    u32         blocks_per_group;
}DOT_TextureEncodeBC7Pass;

// A texture recorded into a bake batch: its index in the bake's texture table, and the readback
// memory its final mip data lands in once the batch's GPU work is done
typedef struct DOT_BakeBatchTexture
{
    u32  texture_index;
    u8  *readback_data;
}DOT_BakeBatchTexture;

// GPU work recorded into one upload submit, the asset cache's scratch and readback arenas it works
// in, and the timeline point that submit signals. A bake uses DOT_BAKE_BATCH_COUNT of them in turn,
// so one is recorded while the other runs on the GPU
typedef struct DOT_BakeBatch
{
    RB_GpuArena          *scratch;
    RB_GpuArena          *readback;
    DOT_BakeBatchTexture *textures;
    u32                   texture_count;
    bool                  submitted;
    RB_TimelinePoint      completion;
}DOT_BakeBatch;

// Everything one model bake works with: the .dotm being written, where the next data goes, the
// data already in it, the texture table the batches fill in, the batches themselves, and the cache
// that receives each GPU resource as it's baked
typedef struct DOT_ModelBakeCtx
{
    Arena                      *arena;
    DOT_AssetCache             *cache;
    DOT_ModelFileTexture       *textures;
    DOT_TextureEncodePipelines  texture_pipelines;
    DOT_BakeBatch               batches[DOT_BAKE_BATCH_COUNT];
    u32                         recording_batch;
    OS_File                     file;
    bool                        file_ok;
    u64                         file_cursor;
    DOT_ModelFileWrittenData    written_data;
}DOT_ModelBakeCtx;

////////////////////////////////////////////////////////////////
/// DOT_MODEL_PRIVATE_DECLARATIONS

internal DOT_Model dot_model_from_tables(DOT_AssetCache *cache, DOT_ModelFileTables *tables);

////////////////////////////////////////////////////////////////
/// DOT_GLTF_FUNCTIONS

internal f32
dot_model_sampler_anisotropy(RB_SamplerDesc *desc)
{
    bool trilinear = desc->min_filter == RB_SamplerFilterKind_Linear && desc->mipmap_filter == RB_SamplerMipmapFilterKind_Linear;
    return(trilinear ? rn_g_max_anisotropy : 1.0f);
}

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
        DOT_WARNING("cgltf_parse failed: %d", result);
    }
    bool load_buffers_failed = false;
    if(!fail_parse){
        DOT_PROFILE_BLOCK("glTF load buffers"){ 
            result = cgltf_load_buffers(&options, gltf_data, path.cstr); 
        }
        load_buffers_failed = result != cgltf_result_success;
    }
    if(load_buffers_failed){
        DOT_WARNING("cgltf_load_buffers failed: %d", result);
        gltf_data = NULL;
    }
	return(gltf_data);
}

////////////////////////////////////////////////////////////////
/// DOT_MODEL_BAKE_FILE_FUNCTIONS

internal String8
dot_model_baked_path(Arena *arena, String8 source_path)
{
    u64 path_hash = hash_fnv1a_u64(source_path.str, cast(u64)source_path.size);
    String8 file_name = string8_file_stem(source_path);
    String8 baked_path = string8_format(arena, "%S%S-%016" PRIx64 ".dotm", dot_model_cache_path, file_name, path_hash);
    return(baked_path);
}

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
    written.entries  = PUSH_ARRAY(arena, DOT_ModelFileWrittenDataEntry, written.capacity);
    return(written);
}

internal u64
dot_model_file_write_or_reuse(DOT_ModelBakeCtx *ctx, Hash128 data_hash, void const *data, u64 size)
{
    DOT_ModelFileWrittenData *written = &ctx->written_data;
    u64 slot = data_hash.lo & (written->capacity - 1);
    while(written->entries[slot].occupied){
        DOT_ModelFileWrittenDataEntry *entry = &written->entries[slot];
        if(entry->data_hash.lo == data_hash.lo && entry->data_hash.hi == data_hash.hi){
            written->reused_bytes += size;
            return(entry->data_offset);
        }
        slot = (slot + 1) & (written->capacity - 1);
    }
    u64 data_offset = dot_model_file_offset_push(&ctx->file_cursor, size, DOT_MODEL_FILE_ALIGN);
    ctx->file_ok = ctx->file_ok && os_file_write_at(&ctx->file, data_offset, data, size);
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
        DOT_WARNING("Skipping primitive without indices, positions, normals or texcoords");
        return(mesh);
    }
    DOT_ASSERT(index_accessor->count <= U32_MAX && position_accessor->count <= U32_MAX);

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

    u8 *data = PUSH_ARRAY(temp.arena, u8, mesh.data_size);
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
    if(!hm_get(&ctx->cache->meshes, mesh.data_hash)){
        RB_CpuGpuSpan staging = rn_upload_reserve(ctx->cache->renderer, cast(i64)mesh.data_size);
        MEMORY_COPY(staging.cpu, data, mesh.data_size);
        dot_asset_cache_add_mesh(ctx->cache, &mesh, staging);
    }
    temp_arena_restore(temp);
    return(mesh);
}

////////////////////////////////////////////////////////////////
/// DOT_TEXTURE_ENCODE_FUNCTIONS

internal void
dot_texture_encode_pipelines_init(RN_RenderCtx *renderer, DOT_TextureEncodePipelines *pipelines, bool compress)
{
    pipelines->compress       = compress;
    pipelines->mip_downsample = rn_engine_compute_pipeline_create(renderer, str8("mip_downsample.comp"), (String8){0});
    DOT_ASSERT(RB_HANDLE_VALID(pipelines->mip_downsample), "Could not create the mip downsample pipeline");
    if(!compress){
        return;
    }
    String8 bc7_path = str8("bc7_encode.comp");
    pipelines->bc7_try_mode_456 = rn_engine_compute_pipeline_create(renderer, bc7_path, str8("TryMode456CS"));
    pipelines->bc7_try_mode_137 = rn_engine_compute_pipeline_create(renderer, bc7_path, str8("TryMode137CS"));
    pipelines->bc7_try_mode_02  = rn_engine_compute_pipeline_create(renderer, bc7_path, str8("TryMode02CS"));
    pipelines->bc7_encode_block = rn_engine_compute_pipeline_create(renderer, bc7_path, str8("EncodeBlockCS"));
    pipelines->bc5_encode       = rn_engine_compute_pipeline_create(renderer, str8("bc5_encode.comp"), (String8){0});
    DOT_ASSERT(RB_HANDLE_VALID(pipelines->bc7_try_mode_456) && RB_HANDLE_VALID(pipelines->bc7_try_mode_137)
            && RB_HANDLE_VALID(pipelines->bc7_try_mode_02)  && RB_HANDLE_VALID(pipelines->bc7_encode_block)
            && RB_HANDLE_VALID(pipelines->bc5_encode), "Could not create the BC encode pipelines");
}

internal void
dot_texture_encode_pipelines_end(RN_RenderCtx *renderer, DOT_TextureEncodePipelines *pipelines)
{
    RN_Pipeline handles[] = { pipelines->bc7_try_mode_456, pipelines->bc7_try_mode_137, pipelines->bc7_try_mode_02, pipelines->bc7_encode_block, pipelines->bc5_encode, pipelines->mip_downsample };
    for EACH_INDEX(i, DOT_ARRAY_COUNT(handles)){
        if(RB_HANDLE_VALID(handles[i])){
            rn_pipeline_destroy(renderer, handles[i]);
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
    RB_GpuRange range = rb_gpu_arena_reserve_atomic(batch->scratch, size).gpu;
    DOT_ASSERT(range.gpu, "Bake scratch arena exhausted (%M bytes requested), raise dot_g_bake_scratch_size_b", size);
    return(range.gpu);
}

internal RB_CpuGpuSpan
dot_bake_batch_readback_reserve(DOT_BakeBatch *batch, i64 size)
{
    RB_CpuGpuSpan span = rb_gpu_arena_reserve_atomic(batch->readback, size);
    DOT_ASSERT(span.cpu, "Bake readback arena exhausted (%M bytes requested), raise dot_g_bake_readback_size_b", size);
    return(span);
}

internal void
dot_texture_encode_upload(RN_RenderCtx *renderer, DOT_BakeBatch *batch, DOT_TextureEncodeLayout *layout, u8 *rgba, u8 mip_count, u64 readback_size)
{
    for(u32 mip = 0; mip < mip_count; ++mip){
        i64 level_size = cast(i64)layout->mip_width[mip] * layout->mip_height[mip] * DOT_RGBA8_CHANNELS;
        layout->mip_pixels[mip] = dot_bake_batch_scratch_alloc(batch, level_size);
    }
    i64 mip0_size = cast(i64)layout->mip_width[0] * layout->mip_height[0] * DOT_RGBA8_CHANNELS;
    rn_upload_memory(renderer, layout->mip_pixels[0], rgba, mip0_size);
    rb_barrier(renderer->upload_cmd, RB_StageBit_Transfer, RB_AccessBit_TransferWrite, RB_StageBit_Compute, RB_AccessBit_ShaderRead);

    layout->readback = dot_bake_batch_readback_reserve(batch, cast(i64)readback_size);
    MEMORY_ZERO(layout->readback.cpu, readback_size);
}

internal void
dot_texture_encode_downsample(RN_RenderCtx *renderer, DOT_TextureEncodePipelines *pipelines, DOT_TextureEncodeLayout *layout, RN_MipDownsampleKind kind, u8 mip_count)
{
    if(mip_count <= 1){
        return;
    }
    RB_CommandBuffer cmd = renderer->upload_cmd;
    RB_Pipeline mip_downsample = rn_pipeline_resolve(renderer, pipelines->mip_downsample);
    rb_bind_pso(cmd, mip_downsample);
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
        rb_dispatch(cmd, rn_frame_push(renderer, root).gpu, groups_x, groups_y, 1);
        rb_barrier(cmd, RB_StageBit_Compute, RB_AccessBit_ShaderWrite, RB_StageBit_Compute, RB_AccessBit_ShaderRead);
    }
}

internal u8 *
dot_texture_encode_bc7(RN_RenderCtx *renderer, DOT_BakeBatch *batch, DOT_TextureEncodePipelines *pipelines, DOT_TextureEncodeLayout *layout, u8 *rgba, RN_MipDownsampleKind kind, DOT_ModelFileTexture *out)
{
    u8 mip_count     = cast(u8)out->mip_count;
    out->format_kind = kind == RN_MipDownsampleKind_Srgb ? RB_FormatKind_Bc7_Srgb : RB_FormatKind_Bc7_Unorm;

    DOT_TextureEncodeBC7Pass passes[7];
    u32 pass_count = 0;
    passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ pipelines->bc7_try_mode_456, 0, DOT_TEXTURE_ENCODE_BC7_GROUP_BLOCKS };
    passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ pipelines->bc7_try_mode_137, 1, 1 };
    passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ pipelines->bc7_try_mode_137, 3, 1 };
    passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ pipelines->bc7_try_mode_137, 7, 1 };
    if(dot_g_bake_bc7_three_subsets){
        passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ pipelines->bc7_try_mode_02, 0, 1 };
        passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ pipelines->bc7_try_mode_02, 2, 1 };
    }
    passes[pass_count++] = (DOT_TextureEncodeBC7Pass){ pipelines->bc7_encode_block, 0, DOT_TEXTURE_ENCODE_BC7_GROUP_BLOCKS };

    dot_texture_encode_upload(renderer, batch, layout, rgba, mip_count, out->data_size);
    i64 candidates_size = dot_texture_encode_bc7_candidates_size(layout);
    RB_GpuAddress candidates = dot_bake_batch_scratch_alloc(batch, candidates_size);

    dot_texture_encode_downsample(renderer, pipelines, layout, kind, mip_count);
    RB_CommandBuffer cmd = renderer->upload_cmd;
    for(u32 p = 0; p < pass_count; ++p){
        DOT_TextureEncodeBC7Pass pass = passes[p];
        bool last = p == pass_count - 1;
        RB_Pipeline pass_pipeline = rn_pipeline_resolve(renderer, pass.pipeline);
        rb_bind_pso(cmd, pass_pipeline);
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
                rb_dispatch(cmd, rn_frame_push(renderer, root).gpu, (dispatch_blocks + pass.blocks_per_group - 1) / pass.blocks_per_group, 1, 1);
            }
        }
        if(last){
            rb_barrier(cmd, RB_StageBit_Compute, RB_AccessBit_ShaderWrite, RB_StageBit_Host, RB_AccessBit_HostRead);
        }else{
            rb_barrier(cmd, RB_StageBit_Compute, RB_AccessBit_ShaderWrite, RB_StageBit_Compute, RB_AccessBit_ShaderRead | RB_AccessBit_ShaderWrite);
        }
    }
    return(cast(u8*)layout->readback.cpu);
}

internal u8 *
dot_texture_encode_rgba8(RN_RenderCtx *renderer, DOT_BakeBatch *batch, DOT_TextureEncodePipelines *pipelines, DOT_TextureEncodeLayout *layout, u8 *rgba, RN_MipDownsampleKind kind, DOT_ModelFileTexture *out)
{
    u8 mip_count     = cast(u8)out->mip_count;
    out->format_kind = kind == RN_MipDownsampleKind_Srgb ? RB_FormatKind_Rgba8_Srgb : RB_FormatKind_Rgba8_Unorm;

    dot_texture_encode_upload(renderer, batch, layout, rgba, mip_count, out->data_size);
    dot_texture_encode_downsample(renderer, pipelines, layout, kind, mip_count);
    RB_CommandBuffer cmd = renderer->upload_cmd;
    rb_barrier(cmd, RB_StageBit_Compute, RB_AccessBit_ShaderWrite, RB_StageBit_Transfer, RB_AccessBit_TransferRead);
    for(u32 mip = 0; mip < mip_count; ++mip){
        RB_GpuRange src = { layout->mip_pixels[mip], cast(i64)out->mip_sizes[mip] };
        RB_GpuRange dst = { layout->readback.gpu.gpu + out->mip_offsets[mip], cast(i64)out->mip_sizes[mip] };
        rb_copy_memory(cmd, src, dst);
    }
    rb_barrier(cmd, RB_StageBit_Transfer, RB_AccessBit_TransferWrite, RB_StageBit_Host, RB_AccessBit_HostRead);
    return(cast(u8*)layout->readback.cpu);
}

internal u8 *
dot_texture_encode_bc5(RN_RenderCtx *renderer, DOT_BakeBatch *batch, DOT_TextureEncodePipelines *pipelines, DOT_TextureEncodeLayout *layout, u8 *rgba, DOT_ModelFileTexture *out)
{
    u8 mip_count     = cast(u8)out->mip_count;
    out->format_kind = RB_FormatKind_Bc5_Rg;

    dot_texture_encode_upload(renderer, batch, layout, rgba, mip_count, out->data_size);
    dot_texture_encode_downsample(renderer, pipelines, layout, RN_MipDownsampleKind_Normal, mip_count);
    RB_CommandBuffer cmd = renderer->upload_cmd;
    RB_Pipeline bc5_encode = rn_pipeline_resolve(renderer, pipelines->bc5_encode);
    rb_bind_pso(cmd, bc5_encode);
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
            rb_dispatch(cmd, rn_frame_push(renderer, root).gpu, (dispatch_blocks + DOT_TEXTURE_ENCODE_BC5_GROUP_BLOCKS - 1) / DOT_TEXTURE_ENCODE_BC5_GROUP_BLOCKS, 1, 1);
        }
    }
    rb_barrier(cmd, RB_StageBit_Compute, RB_AccessBit_ShaderWrite, RB_StageBit_Host, RB_AccessBit_HostRead);
    return(cast(u8*)layout->readback.cpu);
}

////////////////////////////////////////////////////////////////
/// DOT_BC_QUALITY_FUNCTIONS

internal void
dot_bc4_palette(u8 const *bc4_block, u32 palette[DOT_BC4_PALETTE_SIZE])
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
dot_bc4_decode_block(u8 const *bc4_block, u8 pixels[DOT_BC_BLOCK_PIXELS])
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
dot_bc5_psnr(u8 const *bc5_blocks, u8 const *rgba, u32 width, u32 height)
{
    u32 blocks_x = (width  + DOT_BC_BLOCK_DIM - 1) / DOT_BC_BLOCK_DIM;
    u32 blocks_y = (height + DOT_BC_BLOCK_DIM - 1) / DOT_BC_BLOCK_DIM;
    f64 squared_error_sum = 0.0;
    u64 sample_count      = 0;
    for(u32 block_y = 0; block_y < blocks_y; ++block_y){
        for(u32 block_x = 0; block_x < blocks_x; ++block_x){
            u8 const *bc5_block = bc5_blocks + (cast(u64)block_y * blocks_x + block_x) * DOT_BC_BLOCK_BYTES;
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
dot_bake_batch_submit(DOT_ModelBakeCtx *ctx, DOT_BakeBatch *batch)
{
    if(!batch->texture_count){
        return;
    }
    batch->completion = rn_upload_submit(ctx->cache->renderer);
    batch->submitted  = true;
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
dot_bake_batch_readback_to_file_and_cache(DOT_ModelBakeCtx *ctx, DOT_BakeBatch *batch)
{
    DOT_ASSERT(batch->submitted || !batch->texture_count, "Bake batch read back before its GPU work was submitted");
    for(u32 i = 0; i < batch->texture_count; ++i){
        DOT_BakeBatchTexture *recorded = &batch->textures[i];
        DOT_ModelFileTexture *texture  = &ctx->textures[recorded->texture_index];
        DOT_ModelFileTextureHashSeed seed = { .kind = DOT_ModelFileDataKind_Texture, .width = texture->width, .height = texture->height, .format_kind = texture->format_kind, .mip_count = texture->mip_count };
        u64 seed_hash        = hash_xxh3_u64(&seed, sizeof(seed));
        texture->data_hash   = hash_xxh3_128(recorded->readback_data, texture->data_size, seed_hash);
        texture->data_offset = dot_model_file_write_or_reuse(ctx, texture->data_hash, recorded->readback_data, texture->data_size);
        if(!hm_get(&ctx->cache->textures, texture->data_hash)){
            RB_CpuGpuSpan staging = rn_upload_reserve(ctx->cache->renderer, cast(i64)texture->data_size);
            MEMORY_COPY(staging.cpu, recorded->readback_data, texture->data_size);
            dot_asset_cache_add_texture(ctx->cache, texture, staging);
        }
    }
    batch->texture_count = 0;
    batch->submitted     = false;
    rb_gpu_arena_reset(batch->scratch);
    rb_gpu_arena_reset(batch->readback);
}

internal void
dot_bake_batch_swap_wait(DOT_ModelBakeCtx *ctx)
{
    dot_bake_batch_submit(ctx, &ctx->batches[ctx->recording_batch]);
    ctx->recording_batch = (ctx->recording_batch + 1) % DOT_BAKE_BATCH_COUNT;
    DOT_BakeBatch *next = &ctx->batches[ctx->recording_batch];
    dot_bake_batch_wait(next);
    dot_bake_batch_readback_to_file_and_cache(ctx, next);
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
    RN_RenderCtx               *renderer  = ctx->cache->renderer;
    DOT_TextureEncodePipelines *pipelines = &ctx->texture_pipelines;
    DOT_ModelFileTexture       *texture   = &ctx->textures[texture_index];
    if(DOT_BITS_MULTIPLE(use)){
        DOT_WARNING("Texture %S is used as more than one kind (use flags 0x%x), baking it as the first of Color, Normal, Data", path, use);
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
    DOT_ASSERT(!is_16_bit, "TODO: 16-bit and HDR textures are not supported yet (%S)", path);

    stbi_allocator alloc = {.alloc = rn_stbi_alloc, .realloc = rn_stbi_realloc, .user = temp.arena};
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
        DOT_WARNING("Could not decode texture %S", path);
        temp_arena_restore(temp);
        return;
    }

    u8 mip_count = 1;
    for(int w = width, h = height; w > 1 || h > 1; w = DOT_MAX(w / 2, 1), h = DOT_MAX(h / 2, 1)){
        mip_count++;
    }
    DOT_ASSERT(mip_count <= DOT_MODEL_FILE_MAX_MIPS, "Texture %S has too many mips (%u)", path, mip_count);
    bool compress = pipelines->compress;
    bool bc5      = compress && use == DOT_ModelBakeTextureUseBit_Normal;
    bool bc7      = compress && !bc5;
    DOT_TextureEncodeLayout layout = {0};
    dot_texture_encode_layout_compute(&layout, width, height, mip_count, compress, texture);
    i64 scratch_size  = layout.pixels_size + (bc7 ? dot_texture_encode_bc7_candidates_size(&layout) : 0);
    i64 readback_size = cast(i64)texture->data_size;
    DOT_BakeBatch *batch = &ctx->batches[ctx->recording_batch];
    if(!rb_gpu_arena_fits(batch->scratch, scratch_size) || !rb_gpu_arena_fits(batch->readback, readback_size)){
        dot_bake_batch_swap_wait(ctx);
        batch = &ctx->batches[ctx->recording_batch];
    }

    u8 *readback_data = NULL;
    if(bc5){
        DOT_PROFILE_BLOCK("Bake BC5 record"){
            readback_data = dot_texture_encode_bc5(renderer, batch, pipelines, &layout, data, texture);
        }
        if(dot_g_bake_report_bc5_quality){
            rn_upload_flush(renderer);
            f64 psnr = dot_bc5_psnr(readback_data, data, cast(u32)width, cast(u32)height);
            DOT_LOG("BC5 %S: %.2f dB PSNR on mip 0", path, psnr);
        }
    }else if(bc7){
        DOT_PROFILE_BLOCK("Bake BC7 record"){
            readback_data = dot_texture_encode_bc7(renderer, batch, pipelines, &layout, data, mip_kind, texture);
        }
    }else{
        DOT_PROFILE_BLOCK("Bake RGBA8 record"){
            readback_data = dot_texture_encode_rgba8(renderer, batch, pipelines, &layout, data, mip_kind, texture);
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
dot_model_file_material_texture_set(const cgltf_data *gltf_data, DOT_ModelFileTexture const *textures, cgltf_texture_view *view,
    DOT_ModelFileMaterial *material, DOT_PBRTextureKind kind, u32 feature_bit)
{
    if(!view->texture || !view->texture->image){
        return;
    }
    u32 texture_index = cast(u32)cgltf_image_index(gltf_data, view->texture->image);
    if(!textures[texture_index].mip_count){
        return;
    }
    material->texture_indices[kind] = texture_index;
    if(view->texture->sampler){
        material->sampler_indices[kind] = cast(u32)cgltf_sampler_index(gltf_data, view->texture->sampler);
    }
    material->gpu.flags |= feature_bit;
}

internal DOT_ModelFileMaterial
dot_model_file_material_from_cgltf_material(const cgltf_data *gltf_data, DOT_ModelFileTexture const *textures, cgltf_material *gltf_material)
{
    DOT_ModelFileMaterial material = {0};
    for EACH_INDEX(i, DOT_PBRTextureKind_Count){
        material.texture_indices[i] = DOT_MODEL_FILE_NONE;
        material.sampler_indices[i] = DOT_MODEL_FILE_NONE;
    }
    material.gpu.base_color_factor = v4(1,1,1,1);
    material.gpu.metallic_factor   = 1.0f;
    material.gpu.roughness_factor  = 1.0f;
    material.gpu.occlusion_factor  = 1.0f;
    if(!gltf_material){
        return(material);
    }

    if(gltf_material->has_pbr_metallic_roughness){
        cgltf_pbr_metallic_roughness *pbr = &gltf_material->pbr_metallic_roughness;
        material.gpu.base_color_factor = v4(pbr->base_color_factor[0], pbr->base_color_factor[1], pbr->base_color_factor[2], pbr->base_color_factor[3]);
        material.gpu.metallic_factor   = pbr->metallic_factor;
        material.gpu.roughness_factor  = pbr->roughness_factor;
        dot_model_file_material_texture_set(gltf_data, textures,&pbr->base_color_texture, &material, DOT_PBRTextureKind_Diffuse, DOT_MaterialFeatureBit_ColorTexture);
    }
    material.gpu.emissive_factor = v3(gltf_material->emissive_factor[0], gltf_material->emissive_factor[1], gltf_material->emissive_factor[2]);
    dot_model_file_material_texture_set(gltf_data, textures,&gltf_material->emissive_texture,  &material, DOT_PBRTextureKind_Emissive,  DOT_MaterialFeatureBit_EmissiveTexture);
    dot_model_file_material_texture_set(gltf_data, textures,&gltf_material->occlusion_texture, &material, DOT_PBRTextureKind_Occlusion, DOT_MaterialFeatureBit_OcclusionTexture);
    dot_model_file_material_texture_set(gltf_data, textures,&gltf_material->normal_texture,    &material, DOT_PBRTextureKind_Normal,    DOT_MaterialFeatureBit_NormalTexture);
    if(material.gpu.flags & DOT_MaterialFeatureBit_OcclusionTexture){
        material.gpu.occlusion_factor = gltf_material->occlusion_texture.scale;
    }
    return(material);
}

////////////////////////////////////////////////////////////////
/// DOT_MODEL_BAKE_FUNCTIONS

internal DOT_Model
dot_model_bake(DOT_AssetCache *cache, String8 gltf_path, String8 baked_path, bool compress)
{
    DOT_Model model = {0};
    Scratch s = scratch_begin(0,0);
    cgltf_data *gltf_data = NULL;
    DOT_PROFILE_BLOCK("Bake glTF load"){
        gltf_data = dot_gltf_load_from_path(s.arena, gltf_path);
    }
    if(!gltf_data || !gltf_data->scene){
        DOT_WARNING("Could not bake %S, failed to load the glTF or it has no default scene", gltf_path);
        scratch_end(s);
        return(model);
    }

    DOT_ModelFileHeader header = {0};
    header.magic   = DOT_MODEL_FILE_MAGIC;
    header.version = DOT_MODEL_FILE_VERSION;

    u32 *mesh_first = PUSH_ARRAY(s.arena, u32, gltf_data->meshes_count);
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

    DOT_ModelFileMesh     *meshes    = PUSH_ARRAY(s.arena, DOT_ModelFileMesh,     header.mesh_count);
    DOT_ModelFileSubmesh  *submeshes = PUSH_ARRAY(s.arena, DOT_ModelFileSubmesh,  header.submesh_count);
    DOT_ModelFileMaterial *materials = PUSH_ARRAY(s.arena, DOT_ModelFileMaterial, header.material_count);
    DOT_ModelFileTexture  *textures  = PUSH_ARRAY(s.arena, DOT_ModelFileTexture,  header.texture_count);
    DOT_ModelFileSampler  *samplers  = PUSH_ARRAY(s.arena, DOT_ModelFileSampler,  header.sampler_count);

    String8 tmp_path = string8_format(s.arena, "%S.tmp", baked_path);
    DOT_ModelBakeCtx ctx = {0};
    ctx.arena        = s.arena;
    ctx.cache        = cache;
    ctx.textures     = textures;
    ctx.file         = os_file_open(tmp_path, OS_FileAccessFlag_Write | OS_FileAccessFlag_Create | OS_FileAccessFlag_Truncate);
    ctx.file_ok      = os_file_is_open(&ctx.file);
    ctx.file_cursor  = cursor;
    ctx.written_data = dot_model_file_written_data_create(s.arena, cast(u64)header.texture_count + header.mesh_count);
    for EACH_INDEX(i, DOT_BAKE_BATCH_COUNT){
        ctx.batches[i].scratch  = &cache->bake_scratch[i];
        ctx.batches[i].readback = &cache->bake_readback[i];
        ctx.batches[i].textures = PUSH_ARRAY(s.arena, DOT_BakeBatchTexture, header.texture_count);
    }

    DOT_ModelBakeTextureUseFlags *texture_use = PUSH_ARRAY(s.arena, DOT_ModelBakeTextureUseFlags, header.texture_count);
    for(cgltf_size i = 0; i < gltf_data->materials_count; ++i){
        cgltf_material *material = &gltf_data->materials[i];
        struct { cgltf_texture_view *view; DOT_ModelBakeTextureUseFlags use; } views[] = {
            { &material->pbr_metallic_roughness.base_color_texture,         DOT_ModelBakeTextureUseBit_Color  },
            { &material->emissive_texture,                                  DOT_ModelBakeTextureUseBit_Color  },
            { &material->normal_texture,                                    DOT_ModelBakeTextureUseBit_Normal },
            { &material->pbr_metallic_roughness.metallic_roughness_texture, DOT_ModelBakeTextureUseBit_Data   },
            { &material->occlusion_texture,                                 DOT_ModelBakeTextureUseBit_Data   },
        };
        for EACH_INDEX(v, DOT_ARRAY_COUNT(views)){
            if(views[v].view->texture && views[v].view->texture->image){
                texture_use[cgltf_image_index(gltf_data, views[v].view->texture->image)] |= views[v].use;
            }
        }
    }

    if(header.texture_count){
        dot_texture_encode_pipelines_init(cache->renderer, &ctx.texture_pipelines, compress);
    }
    rn_upload_begin(cache->renderer);
    String8 folder = string8_chop_last_slash(gltf_path);
    DOT_PROFILE_BLOCK("Bake textures"){
        for(u32 i = 0; i < header.texture_count; ++i){
            String8 image_path = string8_format(s.arena, "%S/%s", folder, gltf_data->images[i].uri);
            dot_texture_encode_record(&ctx, i, image_path, texture_use[i]);
        }
        dot_bake_batch_wait_all(&ctx);
    }
    if(header.texture_count){
        dot_texture_encode_pipelines_end(cache->renderer, &ctx.texture_pipelines);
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
    model = dot_model_from_tables(cache, &tables);
    DOT_PROFILE_BLOCK("Bake upload submit"){
        rn_upload_end(cache->renderer);
    }

    if(ctx.file_ok){
        ctx.file_ok = os_file_write_at(&ctx.file, header.meshes_offset,    meshes,    header.mesh_count     * sizeof(DOT_ModelFileMesh))
                   && os_file_write_at(&ctx.file, header.submeshes_offset, submeshes, header.submesh_count  * sizeof(DOT_ModelFileSubmesh))
                   && os_file_write_at(&ctx.file, header.materials_offset, materials, header.material_count * sizeof(DOT_ModelFileMaterial))
                   && os_file_write_at(&ctx.file, header.textures_offset,  textures,  header.texture_count  * sizeof(DOT_ModelFileTexture))
                   && os_file_write_at(&ctx.file, header.samplers_offset,  samplers,  header.sampler_count  * sizeof(DOT_ModelFileSampler))
                   && os_file_write_at(&ctx.file, 0, &header, sizeof(header));
    }
    os_file_close(&ctx.file);

    if(ctx.file_ok){
        ctx.file_ok = os_file_move(tmp_path, baked_path);
    }
    if(!ctx.file_ok){
        DOT_WARNING("Could not write baked model %S, the model is loaded but will be baked again next run", baked_path);
        os_file_delete(tmp_path);
    }else{
        DOT_LOG("Baked %S: %M, %M of duplicate mesh/texture data reused instead of written", baked_path, cast(i64)header.file_size, cast(i64)ctx.written_data.reused_bytes);
    }
    scratch_end(s);
    return(model);
}

////////////////////////////////////////////////////////////////
/// DOT_ASSET_CACHE_FUNCTIONS

internal void
dot_asset_cache_init(Arena *arena, RN_RenderCtx *renderer, DOT_AssetCache *cache)
{
    DOT_ASSERT(!cache->initialized, "Asset cache initialized twice");
    cache->arena    = arena;
    cache->renderer = renderer;
    hm_init(arena, &cache->textures, 256, hm_hasheq_bytes(Hash128));
    hm_init(arena, &cache->meshes,   256, hm_hasheq_bytes(Hash128));
    for EACH_INDEX(i, DOT_BAKE_BATCH_COUNT){
        cache->bake_scratch[i]  = rb_gpu_arena_create(RB_MemoryKind_GpuOnly,  dot_g_bake_scratch_size_b);
        cache->bake_readback[i] = rb_gpu_arena_create(RB_MemoryKind_Readback, dot_g_bake_readback_size_b);
    }
    os_directory_create_if_not_exists(str8("build"));
    os_directory_create_if_not_exists(dot_model_cache_path);
    cache->initialized = true;
}

internal void
dot_asset_cache_end(DOT_AssetCache *cache)
{
    if(!cache->initialized){
        return;
    }
    HashMapIter it = {0};
    for(RN_BindlessTexture *texture = hm_iter_next(&cache->textures, &it); texture; texture = hm_iter_next(&cache->textures, &it)){
        rn_texture_destroy(cache->renderer, texture->handle);
    }
    for EACH_INDEX(i, DOT_BAKE_BATCH_COUNT){
        rb_gpu_arena_destroy(&cache->bake_scratch[i]);
        rb_gpu_arena_destroy(&cache->bake_readback[i]);
    }
    MEMORY_ZERO_STRUCT(cache);
}

internal void
dot_asset_cache_add_texture(DOT_AssetCache *cache, DOT_ModelFileTexture const *entry, RB_CpuGpuSpan staging)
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
    desc.debug_name     = string8_format(s.arena, "tex %08" PRIx64, entry->data_hash.lo & 0xffffffffull);
    RN_BindlessTexture texture = rn_texture_create_bindless_in_upload(cache->renderer, &desc);
    for(u32 mip = 0; mip < entry->mip_count; ++mip){
        RB_GpuRange mip_range = { staging.gpu.gpu + entry->mip_offsets[mip], cast(i64)entry->mip_sizes[mip] };
        rn_upload_copy_texture(cache->renderer, mip_range, texture.handle, (RB_TextureCopyDesc){ .mip_level = mip });
    }
    RN_BindlessTexture *slot = hm_get_or_create(cache->arena, &cache->textures, entry->data_hash);
    *slot = texture;
    scratch_end(s);
}

internal void
dot_asset_cache_add_mesh(DOT_AssetCache *cache, DOT_ModelFileMesh const *entry, RB_CpuGpuSpan staging)
{
    RB_GpuAddress address = rn_data_alloc(cache->renderer, cast(i64)entry->data_size);
    rn_upload_copy_memory(cache->renderer, staging.gpu, address);
    RB_GpuAddress *slot = hm_get_or_create(cache->arena, &cache->meshes, entry->data_hash);
    *slot = address;
}

////////////////////////////////////////////////////////////////
/// DOT_MODEL_LOAD_FUNCTIONS

internal bool
dot_model_file_read_table(OS_File *file, Arena *arena, u64 offset, u64 size, void **out)
{
    *out = PUSH_SIZE(arena, size ? size : 1);
    return(size == 0 || os_file_read_at(file, offset, *out, size));
}

internal DOT_Model
dot_model_load_baked(DOT_AssetCache *cache, String8 baked_path)
{
    DOT_Model model = {0};
    DOT_ASSERT(cache->initialized, "dot_asset_cache_init must run before loading models");

    OS_File file = os_file_open(baked_path, OS_FileAccessFlag_Read);
    if(!os_file_is_open(&file)){
        return(model);
    }
    DOT_ModelFileTables tables = {0};
    DOT_ModelFileHeader *header = &tables.header;
    if(!os_file_read_at(&file, 0, header, sizeof(*header)) || header->magic != DOT_MODEL_FILE_MAGIC ||
       header->version != DOT_MODEL_FILE_VERSION || header->file_size != os_file_size(&file)){
        DOT_WARNING("Baked model %S is invalid or out of date", baked_path);
        os_file_close(&file);
        return(model);
    }

    Scratch s = scratch_begin(0,0);
    bool tables_ok = dot_model_file_read_table(&file, s.arena, header->meshes_offset,    header->mesh_count     * sizeof(DOT_ModelFileMesh),     cast(void**)&tables.meshes)
                  && dot_model_file_read_table(&file, s.arena, header->submeshes_offset, header->submesh_count  * sizeof(DOT_ModelFileSubmesh),  cast(void**)&tables.submeshes)
                  && dot_model_file_read_table(&file, s.arena, header->materials_offset, header->material_count * sizeof(DOT_ModelFileMaterial), cast(void**)&tables.materials)
                  && dot_model_file_read_table(&file, s.arena, header->textures_offset,  header->texture_count  * sizeof(DOT_ModelFileTexture),  cast(void**)&tables.textures)
                  && dot_model_file_read_table(&file, s.arena, header->samplers_offset,  header->sampler_count  * sizeof(DOT_ModelFileSampler),  cast(void**)&tables.samplers);
    if(!tables_ok){
        DOT_WARNING("Could not read the tables of %S", baked_path);
        os_file_close(&file);
        scratch_end(s);
        return(model);
    }

    u32 textures_uploaded = 0;
    u32 meshes_uploaded   = 0;
    rn_upload_begin(cache->renderer);

    DOT_PROFILE_BLOCK("Baked textures"){
        for(u32 i = 0; i < header->texture_count; ++i){
            DOT_ModelFileTexture *entry = &tables.textures[i];
            if(!entry->mip_count || hm_get(&cache->textures, entry->data_hash)){
                continue;
            }
            RB_CpuGpuSpan staging = rn_upload_reserve(cache->renderer, cast(i64)entry->data_size);
            if(!os_file_read_at(&file, entry->data_offset, staging.cpu, entry->data_size)){
                DOT_WARNING("Could not read texture %u of %S", i, baked_path);
            }
            dot_asset_cache_add_texture(cache, entry, staging);
            textures_uploaded += 1;
        }
    }

    DOT_PROFILE_BLOCK("Baked meshes"){
        for(u32 i = 0; i < header->mesh_count; ++i){
            DOT_ModelFileMesh *entry = &tables.meshes[i];
            if(!entry->data_size || hm_get(&cache->meshes, entry->data_hash)){
                continue;
            }
            RB_CpuGpuSpan staging = rn_upload_reserve(cache->renderer, cast(i64)entry->data_size);
            if(!os_file_read_at(&file, entry->data_offset, staging.cpu, entry->data_size)){
                DOT_WARNING("Could not read mesh %u of %S", i, baked_path);
            }
            dot_asset_cache_add_mesh(cache, entry, staging);
            meshes_uploaded += 1;
        }
    }

    model = dot_model_from_tables(cache, &tables);
    DOT_PROFILE_BLOCK("Baked upload submit"){
        rn_upload_end(cache->renderer);
    }

    DOT_LOG("Loaded %S: %u/%u textures and %u/%u meshes uploaded, the rest reused from the cache",
        baked_path, textures_uploaded, header->texture_count, meshes_uploaded, header->mesh_count);
    os_file_close(&file);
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
    u32           *texture_slots  = PUSH_ARRAY(s.arena, u32, header->texture_count);
    u32           *sampler_slots  = PUSH_ARRAY(s.arena, u32, header->sampler_count);
    RB_GpuAddress *mesh_addresses = PUSH_ARRAY(s.arena, RB_GpuAddress, header->mesh_count);

    for(u32 i = 0; i < header->texture_count; ++i){
        DOT_ModelFileTexture *entry = &tables->textures[i];
        if(!entry->mip_count){
            continue;
        }
        RN_BindlessTexture *cached = hm_get(&cache->textures, entry->data_hash);
        DOT_ASSERT(cached, "Texture %u must be in the asset cache before building the model", i);
        texture_slots[i] = cached->bindless_slot;
    }
    for(u32 i = 0; i < header->mesh_count; ++i){
        DOT_ModelFileMesh *entry = &tables->meshes[i];
        if(!entry->data_size){
            continue;
        }
        RB_GpuAddress *cached = hm_get(&cache->meshes, entry->data_hash);
        DOT_ASSERT(cached, "Mesh %u must be in the asset cache before building the model", i);
        mesh_addresses[i] = *cached;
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
        sampler_slots[i] = rn_sampler_bindless_slot_create(renderer, &desc);
    }

    DOT_MaterialGpu *material_gpus = PUSH_ARRAY(s.arena, DOT_MaterialGpu, header->material_count);
    for(u32 i = 0; i < header->material_count; ++i){
        DOT_ModelFileMaterial *entry = &tables->materials[i];
        material_gpus[i] = entry->gpu;
        for EACH_INDEX(k, DOT_PBRTextureKind_Count){
            u32 texture_index = entry->texture_indices[k];
            u32 sampler_index = entry->sampler_indices[k];
            material_gpus[i].tex_slots[k]     = texture_index != DOT_MODEL_FILE_NONE ? texture_slots[texture_index] : 0;
            material_gpus[i].sampler_slots[k] = sampler_index != DOT_MODEL_FILE_NONE ? sampler_slots[sampler_index] : 0;
        }
    }
    i64 materials_size = cast(i64)(header->material_count * sizeof(DOT_MaterialGpu));
    RB_GpuAddress materials_address = rn_data_alloc(renderer, materials_size);
    rn_upload_memory(renderer, materials_address, material_gpus, materials_size);

    model.submesh_count = header->submesh_count;
    model.submeshes     = PUSH_ARRAY(cache->arena, DOT_Submesh, header->submesh_count);
    for(u32 i = 0; i < header->submesh_count; ++i){
        DOT_ModelFileSubmesh *entry = &tables->submeshes[i];
        DOT_ModelFileMesh *mesh = &tables->meshes[entry->mesh_index];
        RB_GpuAddress base = mesh_addresses[entry->mesh_index];
        DOT_Submesh *sub_mesh = &model.submeshes[i];
        sub_mesh->transform     = entry->transform;
        sub_mesh->index_count   = mesh->index_count;
        sub_mesh->index_addr    = base + mesh->index_offset;
        sub_mesh->position_addr = base + mesh->position_offset;
        sub_mesh->normal_addr   = base + mesh->normal_offset;
        sub_mesh->texcoord_addr = base + mesh->texcoord_offset;
        sub_mesh->tangent_addr  = mesh->tangent_offset ? base + mesh->tangent_offset : 0;
        sub_mesh->material_addr = materials_address + entry->material_index * sizeof(DOT_MaterialGpu);
    }
    scratch_end(s);
    return(model);
}

DOT_Model
dot_model_load(DOT_AssetCache *cache, String8 gltf_path)
{
    Scratch s = scratch_begin(0,0);
    DOT_ASSERT(cache->initialized, "dot_asset_cache_init must run before loading models");
    String8 baked_path = dot_model_baked_path(s.arena, gltf_path);

    bool baked = !os_file_is_newer(gltf_path, baked_path);
    if(baked){
        OS_File file = os_file_open(baked_path, OS_FileAccessFlag_Read);
        DOT_ModelFileHeader header = {0};
        baked = os_file_is_open(&file) && os_file_read_at(&file, 0, &header, sizeof(header)) &&
                header.magic == DOT_MODEL_FILE_MAGIC && header.version == DOT_MODEL_FILE_VERSION;
        os_file_close(&file);
    }
    DOT_Model model = {0};
    if(baked){
        DOT_PROFILE_BLOCK("Baked model load"){
            model = dot_model_load_baked(cache, baked_path);
        }
    }else{
        DOT_LOG("Baking %S into %S", gltf_path, baked_path);
        DOT_PROFILE_BLOCK("Model bake"){
            model = dot_model_bake(cache, gltf_path, baked_path, rb_device_info().texture_compression_bc);
        }
    }
    scratch_end(s);
    return(model);
}

void
dot_model_destroy(DOT_AssetCache *cache, DOT_Model *model)
{
    for EACH_INDEX(i, model->texture_count){
        rn_texture_destroy(cache->renderer, model->textures[i]);
    }
}
