// Atomic 16-byte bump, returns the offset or -1 when exhausted
internal i64
rb_gpu_bump_atomic(i64 *used, i64 capacity, i64 size)
{
  i64 reserved = AlignPow2(size, cast(i64)RB_GPU_ARENA_ALIGN);
  i64 end = ins_atomic_i64_add_eval(used, reserved);
  return(end <= capacity ? end - reserved : -1);
}

internal RB_GpuArena
rb_gpu_arena_create(RB_Device device, RB_MemoryKind kind, i64 size)
{
  Assert(size > 0, "Size must be bigger than 0");
  Assert(kind == RB_MemoryKind_GpuOnly || kind == RB_MemoryKind_CpuToGpu || kind == RB_MemoryKind_Staging || kind == RB_MemoryKind_Readback,
    "Gpu arena needs a buffer memory kind ({})", fmt_int(kind));
  RB_GpuArena arena = {0};
  arena.kind     = kind;
  arena.size     = size;
  arena.heap     = rb_gpu_heap_create(device, kind, size);
  arena.gpu_base = rb_gpu_heap_address(arena.heap);
  if(kind != RB_MemoryKind_GpuOnly){
    arena.cpu_base = cast(u8*)rb_gpu_heap_cpu_address(arena.heap);
  }
  return(arena);
}

internal RB_CpuGpuRange
rb_gpu_arena_push_atomic(RB_GpuArena *arena, i64 size)
{
  Assert(size > 0);
  RB_CpuGpuRange span = {0};
  i64 offset = rb_gpu_bump_atomic(&arena->used, arena->size, size);
  b32 fits   = offset >= 0;
  if(fits){
    span.cpu      = arena->cpu_base ? arena->cpu_base + offset : NULL;
    span.gpu.gpu  = arena->gpu_base + cast(u64)offset;
    span.gpu.size = size;
  }
  return(span);
}

internal RB_GpuRange
rb_gpu_arena_push_data_atomic(RB_GpuArena *arena, void *data, i64 size)
{
  Assert(data);
  Assert(arena->cpu_base, "Copy push into a GpuOnly arena");
  RB_CpuGpuRange span = rb_gpu_arena_push_atomic(arena, size);
  if(span.gpu.gpu){
    MemoryCopy(span.cpu, data, cast(u64)size);
  }
  return(span.gpu);
}

internal bool
rb_gpu_arena_fits(RB_GpuArena *arena, i64 size)
{
  return(arena->used + AlignPow2(size, cast(i64)RB_GPU_ARENA_ALIGN) <= arena->size);
}

internal void
rb_gpu_arena_reset(RB_GpuArena *arena)
{
  arena->used = 0;
}

internal void
rb_gpu_arena_destroy(RB_GpuArena *arena)
{
  rb_gpu_heap_destroy(arena->heap);
  MemoryZeroStruct(arena);
}

////////////////////////////////////////////////////////////////
/// TLSF

// Classes count RB_TLSF_MIN_BLOCK_SIZE units, sizes are always multiples of it
internal RB_TlsfLevels
rb_tlsf_levels_from_size(i64 size)
{
  RB_TlsfLevels levels = {0};
  i64 unit_count  = size >> RB_TLSF_MIN_BLOCK_LOG2;
  i64 highest_bit = u64_highest_set_bit(cast(u64)unit_count);
  if(highest_bit < RB_TLSF_SECOND_LEVEL_LOG2){
    levels.second = unit_count;
  }else{
    levels.first  = highest_bit - RB_TLSF_SECOND_LEVEL_LOG2 + 1;
    levels.second = (unit_count >> (highest_bit - RB_TLSF_SECOND_LEVEL_LOG2)) - RB_TLSF_SECOND_LEVEL_COUNT;
  }
  return(levels);
}

// Rounds up to the next size class, so every block in the returned list is big enough
internal RB_TlsfLevels
rb_tlsf_search_levels_from_size(i64 size)
{
  i64 unit_count  = size >> RB_TLSF_MIN_BLOCK_LOG2;
  i64 highest_bit = u64_highest_set_bit(cast(u64)unit_count);
  if(highest_bit >= RB_TLSF_SECOND_LEVEL_LOG2){
    size += ((1ll << (highest_bit - RB_TLSF_SECOND_LEVEL_LOG2)) - 1) << RB_TLSF_MIN_BLOCK_LOG2;
  }
  RB_TlsfLevels levels = rb_tlsf_levels_from_size(size);
  return(levels);
}

internal i64
rb_tlsf_free_head_index(RB_TlsfLevels levels)
{
  i64 index = levels.first * RB_TLSF_SECOND_LEVEL_COUNT + levels.second;
  return(index);
}

internal i64
rb_tlsf_spare_block_count(RB_Tlsf *tlsf)
{
  i64 spare_block_count = tlsf->block_capacity - tlsf->block_count + tlsf->unused_block_count;
  return(spare_block_count);
}

// Returns 0 when every block is in use
internal i64
rb_tlsf_block_get(RB_Tlsf *tlsf)
{
  i64 index = 0;
  b32 has_unused_block = tlsf->unused_block_head != 0;
  b32 has_new_block    = tlsf->block_count < tlsf->block_capacity;
  if(has_unused_block){
    index = tlsf->unused_block_head;
    tlsf->unused_block_head   = tlsf->blocks[index].next_free;
    tlsf->unused_block_count -= 1;
  }else if(has_new_block){
    index = tlsf->block_count;
    tlsf->block_count += 1;
  }
  Assert(index, "TLSF out of blocks ({})", fmt_int(tlsf->block_capacity));
  if(index){
    MemoryZeroStruct(&tlsf->blocks[index]);
  }
  return(index);
}

internal void
rb_tlsf_block_release(RB_Tlsf *tlsf, i64 index)
{
  MemoryZeroStruct(&tlsf->blocks[index]);
  tlsf->blocks[index].next_free = tlsf->unused_block_head;
  tlsf->unused_block_head   = index;
  tlsf->unused_block_count += 1;
}

internal void
rb_tlsf_free_list_insert(RB_Tlsf *tlsf, i64 index)
{
  RB_TlsfBlock *block  = &tlsf->blocks[index];
  RB_TlsfLevels levels = rb_tlsf_levels_from_size(block->size);
  i64 head_index = rb_tlsf_free_head_index(levels);
  i64 head = tlsf->free_heads[head_index];

  block->prev_free = 0;
  block->next_free = head;
  if(head){
    tlsf->blocks[head].prev_free = index;
  }
  tlsf->free_heads[head_index] = index;

  tlsf->first_level_bitmap                 |= 1ull << levels.first;
  tlsf->second_level_bitmaps[levels.first] |= 1ull << levels.second;
}

internal void
rb_tlsf_free_list_remove(RB_Tlsf *tlsf, i64 index)
{
  RB_TlsfBlock *block  = &tlsf->blocks[index];
  RB_TlsfLevels levels = rb_tlsf_levels_from_size(block->size);
  i64 head_index = rb_tlsf_free_head_index(levels);

  if(block->prev_free){
    tlsf->blocks[block->prev_free].next_free = block->next_free;
  }else{
    tlsf->free_heads[head_index] = block->next_free;
  }
  if(block->next_free){
    tlsf->blocks[block->next_free].prev_free = block->prev_free;
  }
  block->prev_free = 0;
  block->next_free = 0;

  if(!tlsf->free_heads[head_index]){
    tlsf->second_level_bitmaps[levels.first] &= ~(1ull << levels.second);
    if(!tlsf->second_level_bitmaps[levels.first]){
      tlsf->first_level_bitmap &= ~(1ull << levels.first);
    }
  }
}

// Returns a free block of at least size bytes, or 0
internal i64
rb_tlsf_free_block_find(RB_Tlsf *tlsf, i64 size)
{
  RB_TlsfLevels levels = rb_tlsf_search_levels_from_size(size);
  if(levels.first >= tlsf->first_level_count){
    return(0);
  }

  u64 second_level_map = tlsf->second_level_bitmaps[levels.first] & (~0ull << levels.second);
  if(!second_level_map){
    if(levels.first + 1 >= tlsf->first_level_count){
      return(0);
    }
    u64 first_level_map = tlsf->first_level_bitmap & (~0ull << (levels.first + 1));
    if(!first_level_map){
      return(0);
    }
    levels.first     = u64_lowest_set_bit(first_level_map);
    second_level_map = tlsf->second_level_bitmaps[levels.first];
  }
  levels.second = u64_lowest_set_bit(second_level_map);
  i64 head_index = rb_tlsf_free_head_index(levels);
  return(tlsf->free_heads[head_index]);
}

// Cuts the first size bytes off a block, the rest becomes a new free block after it
internal void
rb_tlsf_block_split(RB_Tlsf *tlsf, i64 index, i64 size)
{
  i64 rest_index = rb_tlsf_block_get(tlsf);
  RB_TlsfBlock *block = &tlsf->blocks[index];
  RB_TlsfBlock *rest  = &tlsf->blocks[rest_index];

  rest->offset        = block->offset + size;
  rest->size          = block->size - size;
  rest->prev_physical = index;
  rest->next_physical = block->next_physical;
  if(block->next_physical){
    tlsf->blocks[block->next_physical].prev_physical = rest_index;
  }
  block->size          = size;
  block->next_physical = rest_index;

  rb_tlsf_free_list_insert(tlsf, rest_index);
}

internal RB_Tlsf
rb_tlsf_create(Arena *arena, i64 size, i64 block_capacity)
{
  i64 usable_size = AlignDownPow2(size, cast(i64)RB_TLSF_MIN_BLOCK_SIZE);
  Assert(usable_size > 0 && block_capacity > 1);
  RB_TlsfLevels top_levels = rb_tlsf_levels_from_size(usable_size);

  RB_Tlsf tlsf = {0};
  tlsf.size                 = usable_size;
  tlsf.blocks               = push_array(arena, RB_TlsfBlock, cast(u64)block_capacity);
  tlsf.block_capacity       = block_capacity;
  tlsf.block_count          = 1; // block 0 is none
  tlsf.first_level_count    = top_levels.first + 1;
  tlsf.second_level_bitmaps = push_array(arena, u64, cast(u64)tlsf.first_level_count);
  tlsf.free_heads           = push_array(arena, i64, cast(u64)(tlsf.first_level_count*RB_TLSF_SECOND_LEVEL_COUNT));

  i64 first_block = rb_tlsf_block_get(&tlsf);
  if(first_block){
    tlsf.blocks[first_block].size = usable_size;
    rb_tlsf_free_list_insert(&tlsf, first_block);
  }
  return(tlsf);
}

internal RB_TlsfAllocation
rb_tlsf_alloc(RB_Tlsf *tlsf, SizeAlign size_align)
{
  Assert(size_align.size > 0);
  Assert(size_align.align > 0 && IsPow2(size_align.align), "Alignment must be a power of 2 ({})", fmt_int(size_align.align));
  RB_TlsfAllocation allocation = {0};

  i64 size        = AlignPow2(size_align.size, cast(i64)RB_TLSF_MIN_BLOCK_SIZE);
  i64 align       = DOT_MAX(size_align.align, cast(i64)RB_TLSF_MIN_BLOCK_SIZE);
  i64 search_size = size + align - RB_TLSF_MIN_BLOCK_SIZE;
  i64 index       = rb_tlsf_free_block_find(tlsf, search_size);
  if(!index){
    return(allocation);
  }

  RB_TlsfBlock *block = &tlsf->blocks[index];
  i64 padding   = AlignPow2(block->offset, align) - block->offset;
  i64 rest_size = block->size - padding - size;
  i64 split_block_count = (padding > 0) + (rest_size > 0);
  b32 has_split_blocks  = rb_tlsf_spare_block_count(tlsf) >= split_block_count;
  Assert(has_split_blocks, "TLSF out of blocks ({})", fmt_int(tlsf->block_capacity));
  if(!has_split_blocks){
    return(allocation);
  }

  rb_tlsf_free_list_remove(tlsf, index);
  if(padding){
    i64 padding_index = index;
    rb_tlsf_block_split(tlsf, padding_index, padding);
    index = tlsf->blocks[padding_index].next_physical;
    rb_tlsf_free_list_remove(tlsf, index);
    rb_tlsf_free_list_insert(tlsf, padding_index);
    block = &tlsf->blocks[index];
  }
  if(block->size > size){
    rb_tlsf_block_split(tlsf, index, size);
    block = &tlsf->blocks[index];
  }
  block->is_allocated = true;

  allocation.offset = block->offset;
  allocation.size   = block->size;
  allocation.block  = index;
  return(allocation);
}

internal void
rb_tlsf_free(RB_Tlsf *tlsf, RB_TlsfAllocation allocation)
{
  i64 index = allocation.block;
  b32 is_block_in_range = index > 0 && index < tlsf->block_count;
  Assert(is_block_in_range, "Invalid TLSF block ({})", fmt_int(index));
  if(!is_block_in_range){
    return;
  }
  RB_TlsfBlock *block = &tlsf->blocks[index];
  b32 is_live_allocation = block->is_allocated && block->offset == allocation.offset;
  Assert(is_live_allocation, "TLSF allocation freed twice or stale");
  if(!is_live_allocation){
    return;
  }
  block->is_allocated = false;

  i64 prev_index   = block->prev_physical;
  b32 prev_is_free = prev_index && !tlsf->blocks[prev_index].is_allocated;
  if(prev_is_free){
    RB_TlsfBlock *prev = &tlsf->blocks[prev_index];
    rb_tlsf_free_list_remove(tlsf, prev_index);
    prev->size          += block->size;
    prev->next_physical  = block->next_physical;
    if(block->next_physical){
      tlsf->blocks[block->next_physical].prev_physical = prev_index;
    }
    rb_tlsf_block_release(tlsf, index);
    index = prev_index;
    block = prev;
  }

  i64 next_index   = block->next_physical;
  b32 next_is_free = next_index && !tlsf->blocks[next_index].is_allocated;
  if(next_is_free){
    RB_TlsfBlock *next = &tlsf->blocks[next_index];
    rb_tlsf_free_list_remove(tlsf, next_index);
    block->size          += next->size;
    block->next_physical  = next->next_physical;
    if(next->next_physical){
      tlsf->blocks[next->next_physical].prev_physical = index;
    }
    rb_tlsf_block_release(tlsf, next_index);
  }

  rb_tlsf_free_list_insert(tlsf, index);
}

////////////////////////////////////////////////////////////////
/// Gpu TLSF heap

internal RB_GpuTlsfHeap
rb_gpu_tlsf_heap_create(RB_Device device, Arena *arena, i64 size, i64 block_capacity)
{
  Assert(size > 0, "Size must be bigger than 0");
  RB_GpuTlsfHeap tlsf_heap = {0};
  tlsf_heap.heap     = rb_gpu_heap_create(device, RB_MemoryKind_GpuOnly, size);
  tlsf_heap.gpu_base = rb_gpu_heap_address(tlsf_heap.heap);
  tlsf_heap.tlsf     = rb_tlsf_create(arena, size, block_capacity);
  return(tlsf_heap);
}

internal RB_GpuTlsfAllocation
rb_gpu_tlsf_heap_alloc(RB_GpuTlsfHeap *tlsf_heap, i64 size)
{
  Assert(size > 0);
  SizeAlign size_align = { .size = size, .align = RB_GPU_ARENA_ALIGN };
  RB_GpuTlsfAllocation allocation = {0};
  allocation.tlsf_allocation = rb_tlsf_alloc(&tlsf_heap->tlsf, size_align);
  b32 heap_has_room = allocation.tlsf_allocation.block != 0;
  if(heap_has_room){
    allocation.address = tlsf_heap->gpu_base + cast(u64)allocation.tlsf_allocation.offset;
  }
  return(allocation);
}

internal void
rb_gpu_tlsf_heap_destroy(RB_GpuTlsfHeap *tlsf_heap)
{
  rb_gpu_heap_destroy(tlsf_heap->heap);
  MemoryZeroStruct(tlsf_heap);
}

////////////////////////////////////////////////////////////////
/// Texture heap

internal RB_TextureHeapArena
rb_texture_heap_arena_create(RB_Device device, Arena *arena, i64 size, i64 block_capacity)
{
  RB_TextureHeapArena heap_arena = {0};
  heap_arena.heap = rb_texture_heap_create(device, size);
  heap_arena.tlsf = rb_tlsf_create(arena, size, block_capacity);
  return(heap_arena);
}

internal RB_TlsfAllocation
rb_texture_heap_arena_place(RB_TextureHeapArena *heap_arena, SizeAlign size_align)
{
  RB_TlsfAllocation allocation = rb_tlsf_alloc(&heap_arena->tlsf, size_align);
  Assert(allocation.block, "Texture heap exhausted ({} bytes, align {})", fmt_int(size_align.size), fmt_int(size_align.align));
  return(allocation);
}

internal void
rb_texture_heap_arena_free(RB_TextureHeapArena *heap_arena, RB_TlsfAllocation allocation)
{
  rb_tlsf_free(&heap_arena->tlsf, allocation);
}

internal void
rb_texture_heap_arena_destroy(RB_TextureHeapArena *heap_arena)
{
  rb_texture_heap_destroy(heap_arena->heap);
  MemoryZeroStruct(heap_arena);
}

internal RB_DeleteQueue
rb_delete_queue_create(RB_TimelineSemaphore timeline, u64 reserve_size)
{
  Assert(RB_HANDLE_VALID(timeline));

  RB_DeleteQueue q = {0};
  q.timeline              = timeline;
  q.recording_frame_value = 1;
  q.arena                 = arena_create(.reserve_size = reserve_size);
  q.entries_arena_pos     = q.arena->used;
  q.entries               = cast(RB_DeleteQueueEntry*)(q.arena->base + q.entries_arena_pos);
  Assert(cast(uptr)q.entries % AlignOf(RB_DeleteQueueEntry) == 0, "Delete queue entries start unaligned");
  return(q);
}

internal void
rb_delete_queue_destroy(RB_DeleteQueue *q)
{
  Assert(q->count == 0, "Destroying a delete queue with {} entries left, drain it first", fmt_int(q->count));
  arena_destroy(q->arena);
  MemoryZeroStruct(q);
}

internal void
rb_delete_queue_defer(RB_DeleteQueue *q, RB_DeleteQueueEntryKind kind, RB_DeleteQueueEntry payload)
{
  RB_DeleteQueueEntry *entry = push_struct_no_zero(q->arena, RB_DeleteQueueEntry);
  Assert(entry == q->entries + q->count, "Something else pushed onto the delete queue arena");
  *entry = payload;
  entry->retire_value = q->recording_frame_value;
  entry->kind         = kind;

  q->count += 1;
}

internal void
rb_delete_queue_defer_texture(RB_DeleteQueue *q, RB_Texture handle)
{
  rb_delete_queue_defer(q, RB_DeleteQueueEntryKind_Texture, (RB_DeleteQueueEntry){.texture = handle});
}

internal void
rb_delete_queue_defer_pso(RB_DeleteQueue *q, RB_PSO handle)
{
  rb_delete_queue_defer(q, RB_DeleteQueueEntryKind_PSO, (RB_DeleteQueueEntry){.pso = handle});
}

internal void
rb_delete_queue_defer_gpu_heap(RB_DeleteQueue *q, RB_GpuHeap heap)
{
  rb_delete_queue_defer(q, RB_DeleteQueueEntryKind_GpuHeap, (RB_DeleteQueueEntry){.gpu_heap = heap});
}

internal void
rb_delete_queue_defer_texture_heap(RB_DeleteQueue *q, RB_TextureHeap heap)
{
  rb_delete_queue_defer(q, RB_DeleteQueueEntryKind_TextureHeap, (RB_DeleteQueueEntry){.texture_heap = heap});
}

internal void
rb_delete_queue_defer_render_view(RB_DeleteQueue *q, RB_RenderView view)
{
  rb_delete_queue_defer(q, RB_DeleteQueueEntryKind_RenderView, (RB_DeleteQueueEntry){.render_view = view});
}

internal void
rb_delete_queue_defer_tlsf_free(RB_DeleteQueue *q, RB_Tlsf *tlsf, RB_TlsfAllocation allocation)
{
  RB_DeferredTlsfFree tlsf_free = { .tlsf = tlsf, .allocation = allocation };
  rb_delete_queue_defer(q, RB_DeleteQueueEntryKind_TlsfAllocation, (RB_DeleteQueueEntry){.tlsf_free = tlsf_free});
}

internal void
rb_delete_queue_run_entry(RB_DeleteQueueEntry *entry)
{
  switch(entry->kind){
  case RB_DeleteQueueEntryKind_Texture:     rb_texture_destroy(entry->texture);          break;
  case RB_DeleteQueueEntryKind_PSO:         rb_pso_destroy(entry->pso);                  break;
  case RB_DeleteQueueEntryKind_GpuHeap:     rb_gpu_heap_destroy(entry->gpu_heap);        break;
  case RB_DeleteQueueEntryKind_TextureHeap: rb_texture_heap_destroy(entry->texture_heap); break;
  case RB_DeleteQueueEntryKind_RenderView:  rb_render_view_destroy(entry->render_view);   break;
  case RB_DeleteQueueEntryKind_TlsfAllocation: rb_tlsf_free(entry->tlsf_free.tlsf, entry->tlsf_free.allocation); break;
  default: FatalError("Invalid delete queue entry kind {}", fmt_int(entry->kind));
  }
}

internal void
rb_delete_queue_collect(RB_DeleteQueue *q, u64 completed_value)
{
  i64 retired_count = 0;
  while(retired_count < q->count){
    RB_DeleteQueueEntry *entry = &q->entries[retired_count];
    b32 gpu_may_still_use = entry->retire_value > completed_value;
    if(gpu_may_still_use){
      break;
    }
    rb_delete_queue_run_entry(entry);
    retired_count += 1;
  }
  if(retired_count == 0){
    return;
  }

  i64 waiting_count = q->count - retired_count;
  MemoryCopy(q->entries, q->entries + retired_count, cast(u64)waiting_count * sizeof(RB_DeleteQueueEntry));
  q->count = waiting_count;
  arena_pop_to(q->arena, q->entries_arena_pos + cast(u64)waiting_count * sizeof(RB_DeleteQueueEntry));
}

internal void
rb_delete_queue_tick(RB_DeleteQueue *q, u64 recording_frame_value)
{
  Assert(recording_frame_value >= q->recording_frame_value, "delete queue frame values must be nondecreasing");
  if(q->count != 0){
    u64 completed_value = rb_timeline_completed_value(q->timeline);
    rb_delete_queue_collect(q, completed_value);
  }
  q->recording_frame_value = recording_frame_value;
}

internal void
rb_delete_queue_drain(RB_DeleteQueue *q)
{
  rb_delete_queue_collect(q, U64_MAX);
}

internal bool
rb_sampler_desc_match(const RB_SamplerDesc *a, const RB_SamplerDesc *b)
{
  bool result = a->min_filter     == b->min_filter
    && a->mag_filter     == b->mag_filter
    && a->mipmap_filter  == b->mipmap_filter
    && a->address_mode_u == b->address_mode_u
    && a->address_mode_v == b->address_mode_v
    && a->address_mode_w == b->address_mode_w
    && a->max_anisotropy == b->max_anisotropy
    && a->is_compare_enabled == b->is_compare_enabled
    && (!a->is_compare_enabled || a->compare_op == b->compare_op);
  return(result);
}
