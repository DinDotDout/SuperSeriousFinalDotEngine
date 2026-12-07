#ifndef DOT_MODEL_H
#define DOT_MODEL_H

////////////////////////////////////////////////////////////////
/// DOT_MODEL_FILE_CONSTANTS

#define DOT_MODEL_FILE_MAGIC        0xD07D07D07ull
#define DOT_MODEL_FILE_NONE         U32_MAX

enum
{
    DOT_MODEL_FILE_VERSION     = 4,

    DOT_MODEL_FILE_ALIGN       = 256,
    DOT_MODEL_FILE_TABLE_ALIGN = 16,
    DOT_MODEL_FILE_MAX_MIPS    = 16,
};

////////////////////////////////////////////////////////////////
/// DOT_MODEL

typedef struct DOT_Submesh
{
    f32x4x4 transform;

    RB_GpuPtr(u32)             indices;
    RB_GpuPtr(f32x3)           positions;
    RB_GpuPtr(f32x3)           normals;
    RB_GpuPtr(f32x4)           tangents;    // 0 if the source mesh had no tangents
    RB_GpuPtr(f32x2)           texcoords;
    RB_GpuPtr(RN_MaterialData) material;

    u32 index_count;
}DOT_Submesh;

typedef struct DOT_Model
{
    u32 submesh_count;
    DOT_Submesh *submeshes;

    // Asset cache entries this model holds a reference on, released by dot_model_destroy
    u32      mesh_count;
    Hash128 *mesh_hashes;
    u32      texture_count;
    Hash128 *texture_hashes;

    RB_GpuTlsfAllocation materials;
}DOT_Model;

////////////////////////////////////////////////////////////////
/// DOT_MODEL_FILE_FORMAT
// .dotm layout: header, then one table per kind (each DOT_MODEL_FILE_TABLE_ALIGN aligned), then
// the deduplicated mesh and texture data (each DOT_MODEL_FILE_ALIGN aligned) the tables point into

typedef struct DOT_ModelFileHeader
{
    u64 magic;
    u32 version;

    u32 mesh_count;
    u32 submesh_count;
    u32 material_count;
    u32 texture_count;
    u32 sampler_count;

    u64 meshes_offset;
    u64 submeshes_offset;
    u64 materials_offset;
    u64 textures_offset;
    u64 samplers_offset;

    u64 file_size;
}DOT_ModelFileHeader;

// The mesh's index and vertex data sit at data_offset in the file and the other *_offset fields are
// relative to it. Indices come first, so tangent_offset is 0 when the mesh has no tangents.
// data_size is 0 when the primitive could not be baked
typedef struct DOT_ModelFileMesh
{
    Hash128 data_hash;
    u64 data_offset;
    u64 data_size;
    u64 index_offset;
    u64 position_offset;
    u64 normal_offset;
    u64 texcoord_offset;
    u64 tangent_offset;

    u32 index_count;
    u32 vertex_count;
}DOT_ModelFileMesh;

typedef struct DOT_ModelFileSubmesh
{
    f32x4x4 transform;
    u32 mesh_index;
    u32 material_index;
}DOT_ModelFileSubmesh;

typedef struct DOT_ModelFileMaterial
{
    // In a .dotm texture and sampler slots hold indices into the file's texture and sampler tables (DOT_MODEL_FILE_NONE
    // when unused), the loader replaces them with proper slots on upload
    RN_MaterialData material;
}DOT_ModelFileMaterial;

// Every mip of the texture sits at data_offset in the file and mip_offsets are relative to it.
// mip_count is 0 when the image could not be baked
typedef struct DOT_ModelFileTexture
{
    Hash128 data_hash;
    u64 data_offset;
    u64 data_size;
    u32 width;
    u32 height;
    u32 format_kind;
    u32 mip_count;
    u64 mip_offsets[DOT_MODEL_FILE_MAX_MIPS];
    u64 mip_sizes[DOT_MODEL_FILE_MAX_MIPS];
}DOT_ModelFileTexture;

typedef struct DOT_ModelFileSampler
{
    u32 min_filter;
    u32 mag_filter;
    u32 mipmap_filter;
    u32 address_mode_u;
    u32 address_mode_v;
}DOT_ModelFileSampler;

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

////////////////////////////////////////////////////////////////
/// DOT_ASSET_CACHE
// GPU resources shared by every loaded model, keyed by the content hash of their mesh or texture data.

typedef struct DOT_ModelBaker DOT_ModelBaker;

// ref_count is the number of loaded models using the entry, the entry is freed when it drops to 0
typedef struct DOT_CachedTexture
{
    RN_Texture texture;
    i64        ref_count;
}DOT_CachedTexture;

typedef struct DOT_CachedMesh
{
    RB_GpuTlsfAllocation data;
    i64                  ref_count;
}DOT_CachedMesh;

typedef struct DOT_AssetCache
{
    bool            initialized;
    Arena          *arena;
    RN_RenderCtx   *renderer;
    DOT_ModelBaker *baker;
    HashMap(Hash128, DOT_CachedTexture) textures;
    HashMap(Hash128, DOT_CachedMesh)    meshes;
}DOT_AssetCache;

////////////////////////////////////////////////////////////////
/// DOT_MODEL_FUNCTIONS

DOT_ENGINE_API DOT_Model    dot_model_load(DOT_AssetCache *cache, String8 gltf_path);
DOT_ENGINE_API void         dot_model_destroy(DOT_AssetCache *cache, DOT_Model *model);
internal String8            dot_model_baked_path(Arena *arena, String8 source_path);
internal DOT_Model          dot_model_load_baked(DOT_AssetCache *cache, String8 baked_path);
internal DOT_Model          dot_model_from_tables(DOT_AssetCache *cache, DOT_ModelFileTables *tables);

////////////////////////////////////////////////////////////////
/// DOT_ASSET_CACHE_FUNCTIONS

internal void dot_asset_cache_init(Arena *arena, RN_RenderCtx *renderer, DOT_ModelBaker *baker, DOT_AssetCache *cache);
internal void dot_asset_cache_end(DOT_AssetCache *cache);
internal RB_Texture    dot_asset_cache_add_texture(DOT_AssetCache *cache, DOT_ModelFileTexture *entry);
internal RB_GpuAddress dot_asset_cache_add_mesh(DOT_AssetCache *cache, DOT_ModelFileMesh *entry);

#endif // DOT_MODEL_H!
