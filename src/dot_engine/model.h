#ifndef DOT_MODEL_H
#define DOT_MODEL_H

////////////////////////////////////////////////////////////////
/// DOT_MODEL_FILE_CONSTANTS

#define DOT_MODEL_FILE_MAGIC        0xD07D07D07ull

enum
{
  DOT_MODEL_FILE_VERSION     = 6,
  DOT_MODEL_FILE_NONE        = 0,

  DOT_MODEL_FILE_ALIGN       = 256,
  DOT_MODEL_FILE_TABLE_ALIGN = 16,
  DOT_MODEL_FILE_MAX_MIPS    = 16,
};

////////////////////////////////////////////////////////////////
/// DOT_MODEL

typedef struct DOT_Submesh
{
  f32x4x4 transform;

  RB_GpuAddress              indices;
  RB_GpuPtr(f32x3)           positions;
  RB_GpuPtr(f32x3)           normals;
  RB_GpuPtr(f32x4)           tangents;    // 0 if the source mesh had no tangents
  RB_GpuPtr(f32x2)           texcoords;
  RB_GpuPtr(RN_MaterialData) material;

  RB_IndexKind index_kind;
  u32          index_count;
}DOT_Submesh;

typedef struct DOT_Model
{
  u32 submesh_count;
  DOT_Submesh *submeshes;

  // Model store entries this model holds a reference on, released by dot_model_store_release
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

  u32 index_kind; // RB_IndexKind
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
  // In a .dotm texture and sampler slots hold index + 1 into the file's texture and sampler tables (DOT_MODEL_FILE_NONE
  // when unused, so a zeroed material has none), the loader replaces them with proper slots on upload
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
/// DOT_MODEL_STORE
// GPU resources shared by every loaded model, keyed by the content hash of their mesh or texture data.

// ref_count is the number of loaded models using the entry, the entry is freed when it drops to 0
typedef struct DOT_StoredTexture
{
  RN_Texture texture;
  i64        ref_count;
}DOT_StoredTexture;

typedef struct DOT_StoredMesh
{
  RB_GpuTlsfAllocation data;
  i64                  ref_count;
}DOT_StoredMesh;

typedef struct DOT_ModelStore
{
  bool          initialized;
  Arena        *arena;
  RN_RenderCtx *renderer;
  HashMap(Hash128, DOT_StoredTexture) textures;
  HashMap(Hash128, DOT_StoredMesh)    meshes;
}DOT_ModelStore;

////////////////////////////////////////////////////////////////
/// DOT_MODEL_FUNCTIONS

internal String8   dot_model_baked_path(Arena *arena, String8 source_path);
internal DOT_Model dot_model_from_tables(DOT_ModelStore *store, DOT_ModelFileTables *tables);

////////////////////////////////////////////////////////////////
/// DOT_MODEL_STORE_FUNCTIONS

internal void          dot_model_store_init(Arena *arena, RN_RenderCtx *renderer, DOT_ModelStore *store);
internal void          dot_model_store_end(DOT_ModelStore *store);
internal RB_Texture    dot_model_store_add_texture(DOT_ModelStore *store, DOT_ModelFileTexture *entry);
internal RB_GpuAddress dot_model_store_add_mesh(DOT_ModelStore *store, DOT_ModelFileMesh *entry);
internal void          dot_model_store_release_unreferenced(DOT_ModelStore *store, DOT_ModelFileTables *tables);
internal DOT_Model     dot_model_store_load_dotm(DOT_ModelStore *store, String8 baked_path);
internal void          dot_model_store_release(DOT_ModelStore *store, DOT_Model *model);

#endif // DOT_MODEL_H!
