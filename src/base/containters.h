#ifndef CONTAINERS_H
#define CONTAINERS_H

internal u8   *raw_buffer_get(u8 raw_buffer[], u32 elem_idx, u32 elem_size);
internal i64   array_bounds_check(i64 elem_idx, i64 capacity, SourceLocation location);
internal RangeI64 range_bounds_check(RangeI64 range, i64 count, SourceLocation location);
internal void *ptr_replace(void *dst, void *src); // Returns old value in dst

////////////////////////////////////////////////////////////////
///
/// Linked lists
///
/// Use _NEXT versions direction if "next" field has some other name

#define PTR_REPLACE_CHECKED(dst, src) (cast_typeof(dst) ptr_replace(&(dst), TYPE_CHECKED(dst, src)))

#define SLL_STACK_PUSH(top, node) SLL_STACK_PUSH_NEXT(top, node, next)
#define SLL_STACK_PUSH_NEXT(top, node, next)  ((node)->next = PTR_REPLACE_CHECKED(top, node))

#define SLL_STACK_POP(top)      SLL_STACK_POP_NEXT((top), next)
#define SLL_STACK_POP_Z(top)    SLL_STACK_POP_NEXT_Z(top, next)

#define SLL_STACK_POP_NEXT(top, next)   ((top) ? PTR_REPLACE_CHECKED((top), (top)->next) : NULL)
#define SLL_STACK_POP_NEXT_Z(top, next) ((top) ? MemoryZeroStruct(PTR_REPLACE_CHECKED(top, top->next)) : NULL)

#define DLL_PUSH_FRONT(head, node) DLL_PUSH_FRONT_NEXT_PREV(head, node, next, prev)
#define DLL_PUSH_FRONT_NEXT_PREV(head, node, next, prev) \
  do{ \
    (node)->prev = 0; \
    (node)->next = (head); \
    if(head){ (head)->prev = (node); } \
    (head) = (node); \
  }while(0)

#define DLL_REMOVE(head, node) DLL_REMOVE_NEXT_PREV(head, node, next, prev)
#define DLL_REMOVE_NEXT_PREV(head, node, next, prev) \
  ( \
    ((node)->prev ? ((node)->prev->next = (node)->next) : ((head) = (node)->next)), \
    ((node)->next ? ((node)->next->prev = (node)->prev) : 0), \
    (node)->next = 0, \
    (node)->prev = 0, \
    (node) \
    )

#define SLL_QUEUE_PUSH(first, last, node) SLL_QUEUE_PUSH_NEXT(first, last, node, next)
#define SLL_QUEUE_PUSH_NEXT(first, last, node, next) \
  do{ \
    (node)->next = 0; \
    if(last){ (last)->next = (node); }else{ (first) = (node); } \
    (last) = (node); \
  }while(0)

////////////////////////////////////////////////////////////////
///
/// SLICE

#define Slice(T) \
  struct{ \
    i64 count; \
    T   *data; \
  }

#define slc_lit(T, ...) \
{ \
  .count = CountOfArgs(T, __VA_ARGS__), \
  .data = (T[]){__VA_ARGS__}, \
}

#define slc_init(arena, slc, c)\
  do{ \
    (slc)->count = c; \
    (slc)->data = arena_push((arena), sizeof(*(slc)->data) * cast(u64)(c), Max(ARENA_DEFAULT_ALIGNMENT, ExprAlignOf(*(slc)->data)), true); \
  }while(0)

#define slc_create(arena, T, c) \
{ \
  .count = c, \
  .data = push_array(arena, T, c), \
}

////////////////////////////////////////////////////////////////
///
/// Array

#define Array(T) \
struct{ \
  i64  count; \
  i64  capacity; \
  T   *data; \
}

#define arr_init(arena, arr, cap) \
do{ \
  (arr)->count    = 0; \
  (arr)->capacity = (cap); \
  (arr)->data     = arena_push((arena), sizeof(*(arr)->data) * cast(u64)(cap), Max(ARENA_DEFAULT_ALIGNMENT, ExprAlignOf(*(arr)->data)), true); \
}while(0)

#define arr_create(arena, T, cap) \
{ \
  .count    = 0, \
  .capacity = (cap), \
  .data     = push_array(arena, T, cast(u64)(cap)), \
}

#define arr_get_checked(arr, count, idx) ((arr).data[array_bounds_check((idx), (count), SourceLocation())])

#define arr_get(arr, idx)       arr_get_checked((arr), (arr).count, (idx))
#define arr_set(arr, idx, elem) (arr_get(arr, idx) = (elem))
#define arr_push(arr)           (arr_get_checked((arr), (arr).capacity, (arr).count++))
#define arr_push_copy(arr, ...) (arr_push((arr)) = (__VA_ARGS__), &arr_last(arr))
#define arr_last(arr)           arr_get_checked((arr), (arr).count, (arr).count - 1)
#define arr_first(arr)          arr_get_checked((arr), (arr).count, 0)
#define arr_count(arr)          ((arr).count)
#define arr_cap(arr)            ((arr).capacity)

#define EachIn(it, container)       (i64 it = 0; it < container.count; ++it)

#define slc_get(slc, idx)       arr_get_checked((slc), (slc).count, (idx))
#define slc_set(slc, idx, elem) (slc_get(slc, idx) = (elem))
#define slc_last(slc)           arr_last(slc)
#define slc_first(slc)          arr_first(slc)

#define slc_lit_arr(arr) \
{ \
    .data = (arr).data, \
    .count = (arr).count, \
}

#define slc_lit_arr_range(arr, rng) \
{ \
    .data = (arr).data + range_bounds_check((rng), (arr).count, SourceLocation()).min, \
    .count = (rng).max - (rng).min, \
}

#define slc_arr_init_range(slc, arr, rng) \
  do{ \
    (slc).data  = (arr).data + range_bounds_check((rng), (arr).count, SourceLocation()).min; \
    (slc).count = (rng).max - (rng).min; \
  }while(0)

#define slc_arr_init(slc, arr) \
do{ \
  (slc).data  = (arr).data; \
  (slc).count = (arr).count; \
}while(0)

////////////////////////////////////////////////////////////////
///
/// Binary search
/// Define a compare for your element type and call through the macros:
/// internal i32 heap_range_compare(void *element, void *key){ ... return < 0, 0, > 0; }
///   i64 idx = BINARY_SEARCH_LAST_LE(ranges, count, &address, heap_range_compare);

// (jd) Compares the element against the searched key, element side first.
typedef i32 BinarySearchCompare(void *element, void *key);

// (jd) First index whose element is >= key, count if there's none. Also the insertion point
internal force_inline i64
binary_search__lower_bound(void *base, i64 count, u64 elem_size, void *key, BinarySearchCompare *compare)
{
  i64 lo = 0;
  i64 hi = count;
  while(lo < hi){
    i64 mid = lo + (hi - lo) / 2;
    if(compare(cast(u8*) base + cast(u64) mid * elem_size, key) < 0){ lo = mid + 1; }else{ hi = mid; }
  }
  return(lo);
}

// (jd) First index whose element is > key, count if there's none
  internal force_inline i64
binary_search__upper_bound(void *base, i64 count, u64 elem_size, void *key, BinarySearchCompare *compare)
{
  i64 lo = 0;
  i64 hi = count;
  while(lo < hi){
    i64 mid = lo + (hi - lo) / 2;
    if(compare(cast(u8*) base + cast(u64) mid * elem_size, key) <= 0){ lo = mid + 1; }else{ hi = mid; }
  }
  return(lo);
}

// (jd) Last index whose element is <= key, -1 if there's none. What range lookups want
  internal force_inline i64
binary_search__last_le(void *base, i64 count, u64 elem_size, void *key, BinarySearchCompare *compare)
{
  return(binary_search__upper_bound(base, count, elem_size, key, compare) - 1);
}

// (jd) Index of an element matching key, -1 if there's none.
  internal force_inline i64
binary_search__find(void *base, i64 count, u64 elem_size, void *key, BinarySearchCompare *compare)
{
  i64 idx = binary_search__lower_bound(base, count, elem_size, key, compare);
  if(idx < count && compare(cast(u8*) base + cast(u64) idx * elem_size, key) == 0){
    return(idx);
  }
  return(-1);
}

// (jd) Inserts keeping the array sorted, shifting the tail up. Returns the index written to.
  internal force_inline i64
binary_search__insert(void *base, i64 *count, i64 capacity, u64 elem_size, void *element, void *key, BinarySearchCompare *compare)
{
  Assert(*count < capacity, "Sorted array is full ({} elements)", fmt_int(capacity));
  i64 idx = binary_search__upper_bound(base, *count, elem_size, key, compare);
  u8 *slot = cast(u8*) base + cast(u64) idx * elem_size;

  MemoryCopy(slot + elem_size, slot, cast(u64)(*count - idx) * elem_size);
  MemoryCopy(slot, element, elem_size);
  *count += 1;
  return(idx);
}

// (jd) Removes a known index, shifting the tail down.
  internal inline void
_remove_swap(void *base, i64 *count, u64 elem_size, i64 idx)
{
  Assert(idx >= 0 && idx < *count, "Sorted array remove index {} out of range", fmt_int(idx));
  u8 *slot = cast(u8*) base + cast(u64) idx * elem_size;

  *count -= 1;
  MemoryCopy(slot, slot + elem_size, cast(u64)(*count - idx) * elem_size);
}

#define BINARY_SEARCH_LOWER_BOUND(arr, count, key, compare) binary_search__lower_bound((arr), (count), sizeof(*(arr)), (key), (compare))
#define BINARY_SEARCH_UPPER_BOUND(arr, count, key, compare) binary_search__upper_bound((arr), (count), sizeof(*(arr)), (key), (compare))
#define BINARY_SEARCH_LAST_LE(arr, count, key, compare)     binary_search__last_le((arr), (count), sizeof(*(arr)), (key), (compare))
#define BINARY_SEARCH_FIND(arr, count, key, compare)        binary_search__find((arr), (count), sizeof(*(arr)), (key), (compare))

// (jd) count is taken by pointer, these update it
#define BINARY_SEARCH_INSERT(arr, count, capacity, element, key, compare) binary_search__insert((arr), (count), (capacity), sizeof(*(arr)), (element), (key), (compare))
#define REMOVE_SWAP(arr, count, idx)                          _remove_swap((arr), (count), sizeof(*(arr)), (idx))

////////////////////////////////////////////////////////////////
///
/// Unordered arrays
/// Removing moves the last element into the hole, so it is O(1) and the order is not kept:
///   swap_remove(handles, &count, &handle);

// Index of the first element with the same bytes as element, -1 if there's none
  internal force_inline i64
_linear_search_find(void *base, i64 count, u64 elem_size, void *element)
{
  for(i64 i = 0; i < count; ++i){
    if(MemoryEqual(cast(u8*) base + cast(u64) i * elem_size, element, elem_size)){
      return(i);
    }
  }
  return(-1);
}

internal force_inline b32
_swap_remove_at(void *base, i64 *count, u64 elem_size, i64 idx)
{
  if(idx < 0 || idx >= *count){
    Assert(false, "Swap remove index {} out of range", fmt_int(idx));
    return false;
  }
  *count -= 1;
  u8 *slot = cast(u8*) base + cast(u64) idx * elem_size;
  u8 *last = cast(u8*) base + cast(u64) *count * elem_size;
  if(slot != last){
    MemoryCopyNoAlias(slot, last, elem_size);
  }
  return true;
}

// Removes the first element with the same bytes as element, returns whether there was one
internal force_inline b32
_swap_remove(void *base, i64 *count, u64 elem_size, void *element)
{
  i64 idx = _linear_search_find(base, *count, elem_size, element);
  if(idx < 0){
    return(false);
  }
  b32 res = _swap_remove_at(base, count, elem_size, idx);
  return(res);
}

#define LINEAR_SEARCH_FIND(arr, count, element) _linear_search_find((arr), (count), sizeof(*(arr)), (element))

// count is taken by pointer, these update it
#define swap_remove_at(arr, count, idx)   _swap_remove_at((arr), (count), sizeof(*(arr)), (idx))
#define swap_remove(arr, count, element)  _swap_remove((arr), (count), sizeof(*(arr)), (element))

////////////////////////////////////////////////////////////////
///
/// Pool
/// Go to definition for example usage: pool_tests()

typedef struct PoolHandle{
  u32 idx;
  u32 gen;
  // u16 kind; // Use in multipool
}PoolHandle;

internal u64        pool_handle_pack(PoolHandle h);
internal PoolHandle pool_handle_unpack(u64 pack);
internal b32        pool_handle_is_default(PoolHandle h);

#define POOL_DEFAULT_HANDLE (PoolHandle){0}

typedef struct Pool{
  u32 *idx_buffer; // allocated_count; maps handle -> raw_buffer index
  u32  allocated_count;
  // u32  head; // Make it a ring buffer when adding refcount to spread gen usage
  // u32  tail;
  u32  capacity;
}Pool;

internal void*      pool_init(Arena *arena, Pool *p, u32 capacity, u32 elem_size, u32 alignment);
internal PoolHandle pool_alloc(Pool *p, u32 elem_size, void *data);
internal u32        pool_handle_to_pool_idx(Pool *p, PoolHandle h);
internal void       pool_free(Pool *p, PoolHandle h);
internal PoolHandle pool_handle_get_default(Pool *p);
// internal PoolHandle pool_handle_get_default(Pool *p, u32 elem_size, u8 *data);

#define POOL(T) struct{ \
  Pool pool; \
  T *data; \
}

#define POOL_ELEM_(tp) (*(tp)->data)

// (jd) The ref deref crazyness is just there to preserve the syntax of how you would call the functions
#define POOL_INIT(arena, T, tp, cap)((tp)->data = pool_init((arena), &(tp)->pool, (cap), sizeof(POOL_ELEM_(tp)), AlignOf(T)))
#define POOL_ALLOC(tp)              pool_alloc(&(tp)->pool, sizeof(POOL_ELEM_(tp)), (tp)->data)
#define POOL_GET(tp, h)             ((tp)->data + pool_handle_to_pool_idx(&(tp)->pool, (h)))
// #define POOL_HANDLE_GET_DEFAULT(tp) pool_handle_get_default(&(tp)->pool, sizeof(POOL_ELEM_(tp)), (u8*)(tp)->data)
#define POOL_REF_COPY(tp, handle)   pool_ref_copy(&(tp)->pool, (handle))
#define POOL_FREE(tp, handle)       pool_free(&(tp)->pool, (handle))
#define POOL_IT_END                 POOL_DEFAULT_HANDLE


////////////////////////////////////////////////////////////////
///
/// MultiMemoryPool
/// Go to definition for example usage:

typedef struct MemoryPoolBlock MemoryPoolBlock;
struct MemoryPoolBlock
{
  MemoryPoolBlock *next;
#if DOT_DEBUG
  u64 tag;
#endif
  u8 memory[];
};

typedef struct MemoryPool
{
  u32             block_size_b;
  MemoryPoolBlock *next_free_block;
}MemoryPool;

internal MemoryPool memory_pool_create(u32 block_size);
internal u8        *memory_pool_alloc(Arena *arena, MemoryPool *memory_pool);
internal void       memory_pool_free(MemoryPool *memory_pool, u8 *ptr);

////////////////////////////////////////////////////////////////
///
/// MultiMemoryPool
/// Go to definition for example usage:

typedef struct
{
  u32 count;
  u32 *data;
}MultiMemoryPoolBlockSizes;

typedef struct MultiMemoryPool
{
  u32 pools_count;
  MemoryPool *memoy_pools;
}MultiMemoryPool;

internal MultiMemoryPool multi_memory_pool_create(Arena *arena, MultiMemoryPoolBlockSizes create_info);
internal u8              *multi_memory_pool_alloc(Arena *arena, MultiMemoryPool *multi_memory_pool, u64 size);

#define MULTI_MEMORY_POOL_CREATE(a, ...) multi_memory_pool_create(a, (MultiMemoryPoolBlockSizes)slc_lit(u32, __VA_ARGS__));

////////////////////////////////////////////////////////////////
///
/// TreePool
/// Go to definition for example usage: tree_tests()

typedef struct TreePool
{
  Pool         pool;
  PoolHandle  tree_root;

  // Offset off TreeHeader in node. Caching this to avoid passing T, node each time
  u32         offsetoff_header;
}TreePool;

typedef struct TreeHeader
{
  PoolHandle sibling;
  PoolHandle last_child; // should we embed the pool? or just pass it in in the methods
}TreeHeader;

typedef struct TreeIterator
{
  TreePool   *tree_pool;
  PoolHandle *stack;
  u32         elem_size;
  u8         *data;
  u32         stack_idx;
  u32         stack_capacity;
}TreeIterator;

// internal u8 *tree_push_front(Pool *p, TreeHeader *header, u32 elem_size, u32 header_offset);
internal void*          tree_init(Arena *arena, TreePool *tp, u32 capacity, u32 elem_size, u32 alignment, u32 offsetoff_header);
internal PoolHandle     tree_push_front_new(TreePool *tree_pool, PoolHandle parent, u32 elem_size, u8 *data);
internal void           tree_push_front(TreePool *tree_pool, PoolHandle parent, PoolHandle new, u32 elem_size, u8 *data);
internal void           tree_pop_front(TreePool *tree_pool, PoolHandle parent, u32 elem_size, u8 *data);
internal TreeHeader*    tree__header(TreePool *tree_pool, PoolHandle h, u32 elem_size, u8 *data);

// (jd) NOTE: We could define a iteration methods if needed and specify in on iter begin
// Right to left, depth first, preorder
internal TreeIterator   tree_iter_begin(Arena *arena, TreePool *tree_pool, u32 elem_size, u8 *data, PoolHandle iter_root);
internal PoolHandle     tree_iter_next(TreeIterator *it);

#define TREE_POOL(T) \
  struct \
{ \
  TreePool tree_pool; \
  T *data; \
}

#define TREE_BASE_(ttp) (ttp)->tree_pool

// (jd) This is in case our created tree node isn't named node because it clashes with something else
// #define TREE_INIT_NAME(arena, ttp, T, capacity, field_name) tree_init((arena), &TREE_BASE_(ttp), (capacity), sizeof(*((ttp)->last_accessed)), AlignOf(POOL_ELEM_(ttp)), OffsetOf(T, field_name))

#define TREE_INIT(arena, T, ttp, capacity)  ((ttp)->data = tree_init((arena), &TREE_BASE_(ttp), (capacity), sizeof(POOL_ELEM_(ttp)), AlignOf(T), OffsetOf(T, node)))
#define TREE_ALLOC(ttp, parent)             pool_alloc(&TREE_BASE_(ttp).pool, sizeof(POOL_ELEM_(ttp)), (ttp)->data)
#define TREE_PUSH_FRONT(ttp, parent, new)   tree_push_front(&TREE_BASE_(ttp), (parent), (new))
#define TREE_PUSH_FRONT_NEW(ttp, parent)    tree_push_front_new(&TREE_BASE_(ttp), (parent), sizeof(POOL_ELEM_(ttp)), (u8*)((ttp)->data))
#define TREE_POP_FRONT(ttp, parent)         tree_pop_front(&TREE_BASE_(ttp), (parent), sizeof(POOL_ELEM_(ttp)), (u8*)(ttp)->data)
#define TREE_GET(ttp, h)                    ((ttp)->data + pool_handle_to_pool_idx(&TREE_BASE_(ttp).pool, h))
#define TREE_GET_ROOT_H(ttp)                (TREE_BASE_(ttp).tree_root)
#define TREE_GET_ROOT(ttp)                  TREE_GET(ttp, TREE_GET_ROOT_H(ttp))

#define TREE_ITER_BEGIN(a, ttp, node)   tree_iter_begin(a, &TREE_BASE_(ttp), sizeof(POOL_ELEM_(ttp)), (u8*)(ttp)->data, node)
#define EACH_TREE_NODE(h, it)           (PoolHandle h; (h = tree_iter_next(it), h.idx);) 

#endif // !CONTAINERS_H
