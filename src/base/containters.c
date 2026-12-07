internal u64
array_bounds_check(u64 elem_idx, u64 capacity, SourceLocation location)
{
    DOT_UNUSED(location);
    if(elem_idx >= capacity){
        FatalErrorAt(location, "Array idx {} out of max capacity {}", fmt_uint(elem_idx), fmt_uint(capacity));
    }
    return elem_idx;
}

internal u8*
raw_buffer_get(u8 raw_buffer[], u32 elem_idx, u32 elem_size)
{
    u8 *res = &raw_buffer[elem_idx*elem_size];
    return(res);
}

// All struct pointers share one representation in C, so checking one covers every list node type
StaticAssert(sizeof(struct PtrReplaceProbe *) == sizeof(void *), "ptr_replace assumes struct pointers are void* sized");

// dst points at a pointer slot: stores src there and returns what it held. memcpy keeps it free of
// void** type punning
internal void *
ptr_replace(void *dst, void *src)
{
    void *old;
    MEMORY_COPY(&old, dst, sizeof(old));
    MEMORY_COPY(dst, &src, sizeof(src));
    return(old);
}

////////////////////////////////////////////////////////////////
///
/// Pool

internal u64
pool_handle_pack(PoolHandle h)
{
    u64 res = (cast(u64)h.gen << 32) | (cast(u64)h.idx);
    return(res);
}

internal PoolHandle
pool_handle_unpack(u64 pack)
{
    PoolHandle h = {
        .idx = cast(u32)pack,
        .gen = cast(u32)(pack >> 32),
    };
    return(h);
}

internal b32
pool_handle_is_default(PoolHandle h)
{
    b32 res = h.idx == POOL_DEFAULT_HANDLE.idx;
    return res;
}

internal u32
pool_handle_to_pool_idx(Pool *p, PoolHandle h)
{
    if(h.idx >= p->capacity){
        log_warning("Pool idx out of bounds. Returning default");
        return 0;
    }
    return h.idx;
}

internal PoolHandle
pool_handle_get_default(Pool *p)
// pool_handle_get_default(Pool *p, u32 elem_size, u8 *data)
{
    Assert(p->capacity > 0, "Uninitialized pool");
    PoolHandle h = POOL_DEFAULT_HANDLE;
    // u32 idx = pool_handle_to_pool_idx(p, h);
    // void *elem = raw_buffer_get(data, idx, elem_size);
    // MEMORY_ZERO(elem, elem_size);
    return(h);
}

internal PoolHandle
pool_alloc(Pool *p, u32 elem_size, void *data)
{
    if (DOT_UNLIKELY(p->allocated_count >= p->capacity)){
        log_warning("Pool capacity exceeded, returning default handle");
        return POOL_DEFAULT_HANDLE;
    }

    PoolHandle h = { .idx = p->idx_buffer[p->allocated_count] };
    p->allocated_count++;

    void *elem = raw_buffer_get(data, h.idx, elem_size);
    MEMORY_ZERO(elem, elem_size);
    return h;
}

internal void
pool_free(Pool *p, PoolHandle h)
{
    Assert(p->capacity > 0, "Uninitialized pool");
    b32 is_default_handle      = h.idx == POOL_DEFAULT_HANDLE.idx;
    b32 only_default_allocated = p->allocated_count == 1;
    if(is_default_handle || only_default_allocated){
        return;
    }
    p->allocated_count -= 1;
    p->idx_buffer[p->allocated_count] = h.idx;
}

internal void*
pool_init(Arena *arena, Pool *p, u32 capacity, u32 elem_size, u32 alignment)
{
    MEMORY_ZERO_STRUCT(p);
    p->capacity        = capacity;
    p->allocated_count = 1;
    p->idx_buffer      = push_array_no_zero(arena, u32, capacity);
    for(u32 i = 0; i < capacity; i++){
        p->idx_buffer[i] = i;
    }
    void *data = push_array_no_zero_aligned(arena, u8, capacity * elem_size, alignment);
    MEMORY_ZERO(data, elem_size); // Zero first element
    return(data);
}

////////////////////////////////////////////////////////////////
///
/// memory pool

internal MemoryPool
memory_pool_create(u32 block_size)
{
    MemoryPool pool = {0};
    pool.block_size_b   = block_size;
    return(pool);
}

internal u8 *
memory_pool_alloc(Arena *arena, MemoryPool *multi_memory_pool)
{
    MemoryPoolBlock *next_free = SLL_STACK_POP(multi_memory_pool->next_free_block);
    if(next_free){
        return next_free->memory;
    }
    MemoryPoolBlock *new_block = (MemoryPoolBlock*)push_array(arena, u8, sizeof(MemoryPoolBlock) + multi_memory_pool->block_size_b);
#if DOT_DEBUG
    new_block->tag = 0xDEADBEEF + multi_memory_pool->block_size_b;
#endif
    return(new_block->memory);
}

internal void
memory_pool_free(MemoryPool *multi_memory_pool, u8 *ptr)
{
    MemoryPoolBlock *block = DOT_CONTAINER_OF(ptr, MemoryPoolBlock, memory);
#if DOT_DEBUG
    u64 tag = block->tag;
    tag -= multi_memory_pool->block_size_b;
    b32 tag_corrupted = tag != 0xDEADBEEF;
    if(tag_corrupted){
        FatalError("Tag corruption. Either you passed in memory not owned by this pool or the tag got corrupted");
    }
#endif
    SLL_STACK_PUSH(multi_memory_pool->next_free_block, block);
}

////////////////////////////////////////////////////////////////
///
///multi memory pool 

#define QS_T MemoryPool
#define QS_COMPARE(a,b) ((a.block_size_b < b.block_size_b) ? -1 : (a.block_size_b > b.block_size_b))
#include "base/templates/sort.h"

internal MultiMemoryPool
multi_memory_pool_create(Arena *arena, MultiMemoryPoolBlockSizes create_info)
{
    MultiMemoryPool multi_pool = {0};
    multi_pool.pools_count = create_info.count;
    multi_pool.memoy_pools = push_array(arena, MemoryPool, multi_pool.pools_count);

    for(u32 i = 0; i < multi_pool.pools_count; ++i){
        u32 block_size = slice_get(create_info, i);
        Assert(IS_POW2(block_size), "pool_size {} isn't a power of 2", fmt_mem_size(block_size));
        *multi_pool.memoy_pools = memory_pool_create(block_size);
    }
    quicksort_MemoryPool(multi_pool.memoy_pools, 0, multi_pool.pools_count - 1);
    return(multi_pool);
}

internal u8 *
multi_memory_pool_alloc(Arena *arena, MultiMemoryPool *multi_memory_pool, u64 size)
{
    MemoryPool *candidate_found = 0;
    for(u32 i = 0; i < multi_memory_pool->pools_count; ++i){
        MemoryPool *pool = &multi_memory_pool->memoy_pools[i];
        if(size > pool->block_size_b){
            candidate_found = pool;
            break;
        }
    }
    if(!candidate_found){
        FatalError("Not pool could satisfy the memory requirement");
    }
    u8 *mem = memory_pool_alloc(arena, candidate_found);
    return(mem);
}

void testsing()
{
    Arena *a = arena_create();
    MULTI_MEMORY_POOL_CREATE(a, 4, 8, 16);
    multi_memory_pool_create(a, (MultiMemoryPoolBlockSizes) slice_lit(u32, 4,8,16));
}

////////////////////////////////////////////////////////////////
///
/// Tree Pool

internal TreeHeader*
tree__header(TreePool *tree_pool, PoolHandle h, u32 elem_size, u8 *data)
{
    Pool *pool = &tree_pool->pool;
    u32 idx = pool_handle_to_pool_idx(pool, h);
    void *elem = raw_buffer_get(data, idx, elem_size);
    TreeHeader *header = cast(TreeHeader*)((cast(u8*)elem) + tree_pool->offsetoff_header);
    return(header);
}

internal void*
tree_init(Arena *arena, TreePool *tree_pool, u32 capacity, u32 elem_size, u32 alignment, u32 offsetoff_header)
{
    void *data = pool_init(arena, &tree_pool->pool, capacity, elem_size, alignment);
    tree_pool->offsetoff_header = offsetoff_header;
    PoolHandle root = pool_alloc(&tree_pool->pool, elem_size, data);
    tree_pool->tree_root = root;
    return(data);
}

internal PoolHandle
tree_get_next_sibling(TreePool *tree_pool, PoolHandle node, u32 elem_size, u8 *data)
{
    TreeHeader *node_header = tree__header(tree_pool, node, elem_size, data);
    PoolHandle sibling = node_header->sibling;
    return(sibling);
}

internal PoolHandle
tree_get_last_child(TreePool *tree_pool, PoolHandle parent, u32 elem_size, u8 *data)
{
    TreeHeader *parent_header = tree__header(tree_pool, parent, elem_size ,data);
    PoolHandle last_child = parent_header->last_child;
    return(last_child);
}

internal PoolHandle
tree_get_first_child(TreePool *tree_pool, PoolHandle parent, u32 elem_size, u8 *data)
{
    PoolHandle last_child = tree_get_last_child(tree_pool, parent, elem_size, data);
    PoolHandle first_child = tree_get_next_sibling(tree_pool, last_child, elem_size, data);
    return(first_child);
}

internal void
tree_push_sibling(TreePool *tree_pool, PoolHandle prev_h, PoolHandle new, u32 elem_size, u8 *data)
{
    TreeHeader *prev_header = tree__header(tree_pool, prev_h, elem_size, data);
    TreeHeader *new_header = tree__header(tree_pool, new, elem_size, data);
    new_header->sibling = prev_header->sibling;
    prev_header->sibling = new;
}

internal void
tree_push_front(TreePool *tree_pool, PoolHandle parent, PoolHandle new, u32 elem_size, u8 *data)
{
    if(parent.idx != 0){
        TreeHeader *parent_header = tree__header(tree_pool, parent, elem_size, data);
        TreeHeader *new_header = tree__header(tree_pool, new, elem_size ,data);
        if(pool_handle_is_default(parent_header->last_child)){
            parent_header->last_child = new;
            new_header->sibling = new;
        }else{
            tree_push_sibling(tree_pool, parent_header->last_child, new, elem_size, data);
        }
    }
}

internal PoolHandle
tree_push_front_new(TreePool *tree_pool, PoolHandle parent, u32 elem_size, u8 *data)
{
    PoolHandle new_elem = pool_alloc(&tree_pool->pool, elem_size, data);
    tree_push_front(tree_pool, parent, new_elem, elem_size, data);
    return(new_elem);
}

internal PoolHandle
tree_pop_sibling(TreePool *tree_pool, PoolHandle node, u32 elem_size, u8 *data)
{
    TreeHeader *node_header = tree__header(tree_pool, node, elem_size, data);
    PoolHandle old_sibling = node_header->sibling;
    TreeHeader *old_header = tree__header(tree_pool, old_sibling, elem_size, data);
    node_header->sibling = old_header->sibling;
    return(old_sibling);
}

internal void
tree_pop_front(TreePool *tree_pool, PoolHandle parent, u32 elem_size, u8 *data)
{
    if(parent.idx != 0){
        TreeHeader *p = tree__header(tree_pool, parent, elem_size, data);
        PoolHandle old_first_h = tree_pop_sibling(tree_pool, p->last_child, elem_size, data);
        pool_free(&tree_pool->pool, old_first_h);
    }
}

// (jd) NOTE: Should we always assume worst case of root containing all children
// or pass in a capacity?
internal TreeIterator
tree_iter_begin(Arena *arena, TreePool *tree_pool, u32 elem_size, u8 *data, PoolHandle iter_root)
{
    u32 stack_capacity = tree_pool->pool.allocated_count - 1; // Zero is reserved, so we skip it
    TreeIterator it = {
        .tree_pool = tree_pool,
        .elem_size = elem_size,
        .data = data,
        .stack_capacity = stack_capacity,
        .stack = push_array_no_zero(arena, PoolHandle, stack_capacity),
        .stack_idx = 0,
    };
    it.stack[it.stack_idx++] = iter_root;
    return it;
}

internal PoolHandle
tree_iter_next(TreeIterator *it)
{
    if(it->stack_idx == 0){
        return(POOL_IT_END);
    }
    PoolHandle curr = it->stack[--it->stack_idx];
    PoolHandle first = tree_get_first_child(it->tree_pool, curr, it->elem_size, it->data);
    if(first.idx == 0){
        return(curr);
    }
    it->stack[it->stack_idx++] = first;
    PoolHandle next = tree_get_next_sibling(it->tree_pool, first, it->elem_size, it->data);
    while (next.idx != first.idx) {
        if (it->stack_idx >= it->stack_capacity) {
          FatalError("Tree iterator capacity exceeded, either the iterator is "
                    "too small or a node has been inserted more than once");
        }
        it->stack[it->stack_idx++] = next;
        next = tree_get_next_sibling(it->tree_pool, next, it->elem_size, it->data);
    }
    return(curr);
}

typedef struct SllTestNode SllTestNode;
struct SllTestNode
{
    SllTestNode *next;
    u32          value;
};

DOT_TEST_SUITE(sll_tests)
{
    DOT_TestResults test = {0};
    SllTestNode a = { .value = 1 };
    SllTestNode b = { .value = 2 };
    SllTestNode *top = NULL;

    SllTestNode *prev_top = SLL_STACK_PUSH(top, &a);
    DOT_TEST_CHECK(test, "Push on empty returns NULL", prev_top == NULL && top == &a);
    prev_top = SLL_STACK_PUSH(top, &b);
    DOT_TEST_CHECK(test, "Push returns the previous top", prev_top == &a && top == &b && b.next == &a);

    SllTestNode *popped = SLL_STACK_POP(top);
    DOT_TEST_CHECK(test, "Pop returns the old top", popped == &b && top == &a);
    popped = SLL_STACK_POP(top);
    DOT_TEST_CHECK(test, "Pop last leaves the stack empty", popped == &a && top == NULL);
    popped = SLL_STACK_POP(top);
    DOT_TEST_CHECK(test, "Pop on empty returns NULL", popped == NULL && top == NULL);
    return(test);
}

DOT_TEST_SUITE(array_tests)
{
    typedef Array(int, 7) intArray7;
    intArray7 arr = array_lit(int, 3, 4, 5, 9);
    (void)arr;

    DOT_TestResults test = {0};
    Array(int, 7) array = array_lit(int, 3, 4, 5, 9);

    int v = array_get(array, 6);
    DOT_TEST_CHECK(test, "Array zero init", v == 0);

    array_get(array, 6) = 5;
    DOT_TEST_CHECK(test, "Array assign", array_get(array, 6) == 5);

    array_push(array, 7);
    DOT_TEST_CHECK(test, "Array assign", array_get(array, array.count - 1) == 7);
    return test;
}

// (jd) Too lazy to add tests since I won't be using this anymore
DOT_TEST_SUITE(slice_test)
{
    typedef Slice(int) IntSlice;

    DOT_TestResults test = {0};
    Slice(int) slice = slice_lit(int, 3, 4, 5, 9, 8, 10, 50);

    int v = slice_get(slice, 6);
    bool valid = v == 10;

    slice_get(slice, 6) = 5;

    slice_get(slice, 2) = 7;
    valid = v == 5;
    (void)valid;

    IntSlice slice2 = slice_lit(int, 3, 4, 5, 9, 8, 10, 50);
    int v2 = slice_get(slice2, 1);
    bool valid2 = v2 == 0;
    slice_get(slice2, 6) = 5;
    (void) valid2;
    return test;
}

DOT_TEST_SUITE(pool_tests)
{
    DOT_TestResults test = {0};
    typedef struct Particle {
        float x, y, z;
        float vx, vy, vz;
        int   alive;
    } Particle;

    Arena *arena = arena_create();

    POOL(Particle) pp;

    POOL_INIT(arena, Particle, &pp, 16);

    PoolHandle h1 = POOL_ALLOC(&pp);
    PoolHandle h2 = POOL_ALLOC(&pp);
    PoolHandle h3 = POOL_ALLOC(&pp);

    DOT_TEST_CHECK(test, "POOL_ALLOC", h1.idx != 0);
    DOT_TEST_CHECK(test, "POOL_ALLOC", h2.idx != 0);
    DOT_TEST_CHECK(test, "POOL_ALLOC", h3.idx != 0);

    Particle p1_init = { .x=1, .y=2, .z=3, .vx=0.1f, .vy=0.2f, .vz=0.3f, .alive=1 };
    *POOL_GET(&pp, h1) = p1_init;
    *POOL_GET(&pp, h3) = (Particle){ .x=4, .y=5, .z=6, .vx=0.5f, .vy=0.5f, .vz=0.6f, .alive=1 };

    DOT_TEST_CHECK(test, "POOL_GET", POOL_GET(&pp, h1)->vz == 0.3f);
    DOT_TEST_CHECK(test, "POOL_GET", POOL_GET(&pp, h3)->vx == 0.5f);
    DOT_TEST_CHECK(test, "POOL_GET", POOL_GET(&pp, h3)->alive == 1);

    u64 packed = pool_handle_pack(h2);
    PoolHandle unpacked = pool_handle_unpack(packed);
    DOT_TEST_CHECK(test, "Handle packing", unpacked.idx == h2.idx);

    // (jd) NOTE: If this starts failing, it might be because I added generational counters
    // and started distributing the selection to spread gen tag reuse
    POOL_FREE(&pp, h2);
    PoolHandle h4 = POOL_ALLOC(&pp);
    DOT_TEST_CHECK(test, "Handle reuse", h4.idx == h2.idx);

    *POOL_GET(&pp, h4) = (Particle){42,0,0,0,0,0,1};
    DOT_TEST_CHECK(test, "Value assign", POOL_GET(&pp, h4)->x == 42);

    // Out-of-capacity behavior
    for(int i = 0; i < 12; i++){
        PoolHandle h = POOL_ALLOC(&pp);
        DOT_TEST_CHECK(test, "Stress test", h.idx != 0);
    }
    PoolHandle h = POOL_ALLOC(&pp);
    DOT_TEST_CHECK(test, "Alloc fail test", h.idx == 0);

    DOT_TEST_CHECK(test, "Reached total count", pp.pool.allocated_count == 16);

    return test;
}

DOT_TEST_SUITE(tree_tests)
{
    Scratch s = scratch_begin(0,0);
    DOT_TestResults test = {0};
    typedef struct SceneNode{
        char *name;
        float       local_xform[16];
        int         mesh_id;
        TreeHeader  node;
    }SceneNode;

    Arena *arena = arena_create();

    TREE_POOL(SceneNode) tp;
    TREE_INIT(arena, SceneNode, &tp, 32);
    PoolHandle root = TREE_GET_ROOT_H(&tp);
    SceneNode *root_n = TREE_GET(&tp, root);
    SceneNode *root_n1 = TREE_GET_ROOT(&tp);

    DOT_TEST_CHECK(test, "compare root", root_n == root_n1);

    root_n->name = "Root";
    root_n->mesh_id = -1;
    // PoolHandle new = TREE_ALLOC(&tp, root);
    // TREE_PUSH_FRONT(&tp, root, new);

    PoolHandle cam  = TREE_PUSH_FRONT_NEW(&tp, root);
    PoolHandle car  = TREE_PUSH_FRONT_NEW(&tp, root);
    PoolHandle lamp = TREE_PUSH_FRONT_NEW(&tp, root);

    SceneNode *cam_n = TREE_GET(&tp, cam);
    cam_n->name = "Camera";

    SceneNode *car_n = TREE_GET(&tp, car);
    car_n->name = "Car";
    car_n->mesh_id = 12;

    SceneNode *lamp_n = TREE_GET(&tp, lamp);
    lamp_n->name = "Lamp";
    lamp_n->mesh_id = 3;


    PoolHandle wheel_fl = TREE_PUSH_FRONT_NEW(&tp, car);
    SceneNode *wheel_fl_n = TREE_GET(&tp, wheel_fl);
    wheel_fl_n->name = "Wheel_fl";
    wheel_fl_n->mesh_id = 100;

    PoolHandle wheel_fr = TREE_PUSH_FRONT_NEW(&tp, car);
    SceneNode *wheel_fr_n = TREE_GET(&tp, wheel_fr);
    wheel_fr_n->name = "Wheel_fr";
    wheel_fr_n->mesh_id = 101;

    TreeIterator it = TREE_ITER_BEGIN(s.arena, &tp, root);
    char *seen[16] = {0};
    int count = 0;

    for EACH_TREE_NODE(h, &it){
        seen[count++] = TREE_GET(&tp, h)->name;
    }
    scratch_end(s);

    // Expected preorder visit
    //
    // Root
    //   Camera
    //   Car
    //     Wheel_fl
    //     Wheel_fr
    //   Lamp

    DOT_TEST_CHECK(test, "Test push count", count == 6);
    DOT_TEST_CHECK(test, "Test tree layout", strcmp(seen[0], "Root")        == 0);
    DOT_TEST_CHECK(test, "Test tree layout", strcmp(seen[1], "Camera")      == 0);
    DOT_TEST_CHECK(test, "Test tree layout", strcmp(seen[2], "Car")         == 0);
    DOT_TEST_CHECK(test, "Test tree layout", strcmp(seen[3], "Wheel_fl")    == 0);
    DOT_TEST_CHECK(test, "Test tree layout", strcmp(seen[4], "Wheel_fr")    == 0);
    DOT_TEST_CHECK(test, "Test tree layout", strcmp(seen[5], "Lamp")        == 0);

    TREE_POP_FRONT(&tp, car); // pop wheel fl
    it = TREE_ITER_BEGIN(s.arena, &tp, root);
    count = 0;
    MEMORY_ZERO_ARRAY(seen);
    for EACH_TREE_NODE(h, &it){
        seen[count++] = TREE_GET(&tp, h)->name;
    }
    scratch_end(s);
    DOT_TEST_CHECK(test, "Test tree layout", strcmp(seen[4], "wheel_fr") != 0);

    TREE_POP_FRONT(&tp, root); // pop lamp
    it = TREE_ITER_BEGIN(s.arena, &tp, root);
    count = 0;
    MEMORY_ZERO_ARRAY(seen);
    for EACH_TREE_NODE(h, &it){
        seen[count++] = TREE_GET(&tp, h)->name;
    }
    scratch_end(s);
    DOT_TEST_CHECK(test, "Test tree layout", strcmp(seen[3], "Lamp") != 0);

    return test;
}
