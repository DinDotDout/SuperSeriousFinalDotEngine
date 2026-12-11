#ifndef DOT_MODEL_BAKE_H
#define DOT_MODEL_BAKE_H

////////////////////////////////////////////////////////////////
/// DOT_MODEL_BAKE_CONSTANTS

enum
{
    DOT_BAKE_BATCH_COUNT = 2, // Double buffered bake batches. One on cpu on on gpu
};

////////////////////////////////////////////////////////////////
/// DOT_MODEL_IMPORTER

// Turns glTF files into .dotm files, filling a model store as it goes. The batch resources are reused by every import
typedef struct DOT_ModelImporter
{
    RN_RenderCtx *renderer;

    RB_CommandAllocator batch_command_allocator[DOT_BAKE_BATCH_COUNT];
    RB_GpuArena    batch_staging[DOT_BAKE_BATCH_COUNT];
    RB_GpuArena    batch_scratch[DOT_BAKE_BATCH_COUNT];
    RB_GpuArena    batch_readback[DOT_BAKE_BATCH_COUNT];
    RB_GpuArena    batch_roots[DOT_BAKE_BATCH_COUNT];
}DOT_ModelImporter;

////////////////////////////////////////////////////////////////
/// DOT_GLTF_FUNCTIONS

internal inline void*
dot_cgltf_alloc(void *user, cgltf_size size)
{
    Arena *arena = cast(Arena*)user;
    void *result = push_array(arena, u8, size);
    log_info("allocating {} onto {}", fmt_mem_size(size), fmt_ptr(result));
    return result;
}

internal inline void
dot_cgltf_free(void *user, void* ptr)
{
    log_info("freeing memory {}", fmt_ptr(ptr));
    DOT_UNUSED(user, ptr);
}

internal inline void *
dot_stbi_alloc(void *user, size_t size)
{
    Arena *arena = cast(Arena*)user;
    return(push_array(arena, u8, size));
}

internal inline void *
dot_stbi_realloc(void *user, void *ptr, size_t old_size, size_t new_size)
{
    Arena *arena = cast(Arena*)user;
    return(arena_realloc(arena, ptr, old_size, new_size));
}

internal cgltf_data *dot_gltf_load_from_path(Arena *arena, String8 path);

////////////////////////////////////////////////////////////////
/// DOT_MODEL_IMPORTER_FUNCTIONS

internal void      dot_model_importer_init(DOT_ModelImporter *importer, RN_RenderCtx *renderer);
internal void      dot_model_importer_end(DOT_ModelImporter *importer);
internal DOT_Model dot_model_import(DOT_ModelImporter *importer, DOT_ModelStore *store, String8 gltf_path, String8 baked_path, bool compress);

#endif // !DOT_MODEL_BAKE_H
