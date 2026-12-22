#ifndef RB_BACKEND_UTILITY_H
#define RB_BACKEND_UTILITY_H

enum { RB_GPU_ARENA_ALIGN = RB_GPU_HEAP_ALIGN };

///////////////////////////////////////////////////////////
///
/// Gpu arena

// cpu_base is NULL for GpuOnly memory
typedef struct RB_GpuArena
{
  RB_GpuHeap    heap;
  RB_MemoryKind kind;
  RB_GpuAddress gpu_base;
  u8           *cpu_base;
  i64           used;
  i64           size;
}RB_GpuArena;

typedef struct RB_CpuGpuRange
{
  void       *cpu;
  RB_GpuRange gpu;
}RB_CpuGpuRange;

internal RB_GpuArena   rb_gpu_arena_create(RB_Device device, RB_MemoryKind kind, i64 size);
internal void          rb_gpu_arena_destroy(RB_GpuArena *arena);
internal RB_CpuGpuRange rb_gpu_arena_push_atomic(RB_GpuArena *arena, i64 size);
internal RB_GpuRange   rb_gpu_arena_push_data_atomic(RB_GpuArena *arena, void *data, i64 size);
internal bool          rb_gpu_arena_fits(RB_GpuArena *arena, i64 size);
internal void          rb_gpu_arena_reset(RB_GpuArena *arena);

#define rb_gpu_arena_push_copy_atomic(arena, value) rb_gpu_arena_push_data_atomic((arena), &(value), sizeof(value))

///////////////////////////////////////////////////////////
///
/// TLSF

enum
{
  RB_TLSF_SECOND_LEVEL_LOG2  = 4,
  RB_TLSF_SECOND_LEVEL_COUNT = 1 << RB_TLSF_SECOND_LEVEL_LOG2,
  RB_TLSF_MIN_BLOCK_LOG2     = 4,
  RB_TLSF_MIN_BLOCK_SIZE     = 1 << RB_TLSF_MIN_BLOCK_LOG2,
};

// One range of the heap, free or used. Links are block indices, 0 is none
typedef struct RB_TlsfBlock
{
  i64 offset;
  i64 size;

  i64 prev_physical;
  i64 next_physical;

  i64 prev_free;
  i64 next_free;

  b8 is_allocated;
}RB_TlsfBlock;

typedef struct RB_TlsfAllocation
{
  i64 offset;
  i64 size;
  i64 block; // 0 when the allocation failed
}RB_TlsfAllocation;

typedef struct RB_TlsfLevels
{
  i64 first;
  i64 second;
}RB_TlsfLevels;

// Offset allocator, the memory it hands out offsets into lives elsewhere (GPU heaps)
typedef struct RB_Tlsf
{
  i64 size;

  RB_TlsfBlock *blocks;
  i64           block_capacity; // fixed for now, could be sized dynamically: never more than size / RB_TLSF_MIN_BLOCK_SIZE blocks
  i64           block_count;
  i64           unused_block_head;
  i64           unused_block_count;

  i64  first_level_count;
  u64  first_level_bitmap;
  u64 *second_level_bitmaps; // [first_level_count]
  i64 *free_heads;           // [first_level_count * RB_TLSF_SECOND_LEVEL_COUNT]
}RB_Tlsf;

internal RB_Tlsf           rb_tlsf_create(Arena *arena, i64 size, i64 block_capacity);
internal RB_TlsfAllocation rb_tlsf_alloc(RB_Tlsf *tlsf, SizeAlign size_align);
internal void              rb_tlsf_free(RB_Tlsf *tlsf, RB_TlsfAllocation allocation);

///////////////////////////////////////////////////////////
///
/// Gpu TLSF heap

// GpuOnly heap whose ranges can be freed in any order
typedef struct RB_GpuTlsfHeap
{
  RB_GpuHeap    heap;
  RB_GpuAddress gpu_base;
  RB_Tlsf       tlsf;
}RB_GpuTlsfHeap;

// address is 0 when the heap is full, tlsf_allocation is what freeing needs
typedef struct RB_GpuTlsfAllocation
{
  RB_GpuAddress     address;
  RB_TlsfAllocation tlsf_allocation;
}RB_GpuTlsfAllocation;

internal RB_GpuTlsfHeap       rb_gpu_tlsf_heap_create(RB_Device device, Arena *arena, i64 size, i64 block_capacity);
internal RB_GpuTlsfAllocation rb_gpu_tlsf_heap_alloc(RB_GpuTlsfHeap *tlsf_heap, i64 size);
internal void                 rb_gpu_tlsf_heap_destroy(RB_GpuTlsfHeap *tlsf_heap);

///////////////////////////////////////////////////////////
///
/// Texture heap

typedef struct RB_TextureHeapArena
{
  RB_TextureHeap heap;
  RB_Tlsf        tlsf;
}RB_TextureHeapArena;

internal RB_TextureHeapArena rb_texture_heap_arena_create(RB_Device device, Arena *arena, i64 size, i64 block_capacity);
internal RB_TlsfAllocation   rb_texture_heap_arena_place(RB_TextureHeapArena *heap_arena, SizeAlign size_align);
internal void                rb_texture_heap_arena_free(RB_TextureHeapArena *heap_arena, RB_TlsfAllocation allocation);
internal void                rb_texture_heap_arena_destroy(RB_TextureHeapArena *heap_arena);

///////////////////////////////////////////////////////////
///
/// Deletion Queue

typedef enum RB_DeleteQueueEntryKind
{
  RB_DeleteQueueEntryKind_Texture,
  RB_DeleteQueueEntryKind_PSO,
  RB_DeleteQueueEntryKind_GpuHeap,
  RB_DeleteQueueEntryKind_TextureHeap,
  RB_DeleteQueueEntryKind_RenderView,
  RB_DeleteQueueEntryKind_TlsfAllocation,
}RB_DeleteQueueEntryKind;

typedef struct RB_DeferredTlsfFree
{
  RB_Tlsf          *tlsf;
  RB_TlsfAllocation allocation;
}RB_DeferredTlsfFree;

typedef struct RB_DeleteQueueEntry
{
  u64 retire_value;
  RB_DeleteQueueEntryKind kind;
  union{
    RB_Texture               texture;
    RB_PSO                   pso;
    RB_GpuHeap               gpu_heap;
    RB_TextureHeap           texture_heap;
    RB_RenderView            render_view;
    RB_DeferredTlsfFree      tlsf_free;
  };
}RB_DeleteQueueEntry;

// Entries are pushed in retire order onto the queue's own arena, so the retired ones are always a prefix
typedef struct RB_DeleteQueue
{
  RB_TimelineSemaphore  timeline;
  u64                   recording_frame_value;

  Arena                *arena;
  u64                   entries_arena_pos;
  RB_DeleteQueueEntry  *entries;
  i64                   count;
}RB_DeleteQueue;

internal RB_DeleteQueue rb_delete_queue_create(RB_TimelineSemaphore timeline, u64 reserve_size);
internal void           rb_delete_queue_destroy(RB_DeleteQueue *q);

internal void rb_delete_queue_defer_texture(RB_DeleteQueue *q, RB_Texture handle);
internal void rb_delete_queue_defer_pso(RB_DeleteQueue *q, RB_PSO handle);
internal void rb_delete_queue_defer_gpu_heap(RB_DeleteQueue *q, RB_GpuHeap heap);
internal void rb_delete_queue_defer_texture_heap(RB_DeleteQueue *q, RB_TextureHeap heap);
internal void rb_delete_queue_defer_render_view(RB_DeleteQueue *q, RB_RenderView view);
internal void rb_delete_queue_defer_tlsf_free(RB_DeleteQueue *q, RB_Tlsf *tlsf, RB_TlsfAllocation allocation);

internal void rb_delete_queue_tick(RB_DeleteQueue *q, u64 recording_frame_value);
internal void rb_delete_queue_drain(RB_DeleteQueue *q);

///////////////////////////////////////////////////////////
///
/// Descs

internal bool rb_sampler_desc_match(const RB_SamplerDesc *a, const RB_SamplerDesc *b);

#endif // !RB_BACKEND_UTILITY_H
