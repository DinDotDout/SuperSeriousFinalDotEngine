internal u64
hash_fnv1a_u64(void *data, u64 size)
{
    u8 *p = cast(u8*) data;
    u64 h = FNV1A_OFFSET;
    for(u64 i = 0; i < size; ++i){
        h ^= p[i];
        h *= FNV1A_PRIME;
    }
    return(h);
}

internal u64
hash_djb2_u64(void *data, u64 size)
{
    u8 *p = cast(u8*) data;
    u64 h = 5381;
    for(u64 i = 0; i < size; ++i){
        h = ((h << 5) + h) + p[i];
    }
    return(h);
}

internal u64
hash_mix_u64(u64 x)
{
    x += 0x9e3779b97f4a7c15ull;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
    return(x ^ (x >> 31));
}

internal u64
hash_xxh3_u64(void const *data, u64 size)
{
    return(XXH3_64bits(data, size));
}

internal u64
hash_xxh3_u64_seed(void const *data, u64 size, u64 seed)
{
    return(XXH3_64bits_withSeed(data, size, seed));
}

internal Hash128
hash_xxh3_128(void const *data, u64 size, u64 seed)
{
    XXH128_hash_t hash = XXH3_128bits_withSeed(data, size, seed);
    return((Hash128){ .lo = hash.low64, .hi = hash.high64 });
}

internal u64
hm__hasheq_bytes(HashMapOpKind op, void *a, void *b, u64 key_size)
{
    switch(op){
    case HashMapOpKind_Hash:  return(HASH_MAP_DEFAULT_HASH(a, key_size));
    case HashMapOpKind_Equal: return(memcmp(a, b, key_size) == 0);
    }
    return(0);
}

internal u64
hm__hasheq_string8(HashMapOpKind op, void *a, void *b, u64 key_size)
{
    DOT_UNUSED(key_size);
    String8 *sa = cast(String8*) a;
    String8 *sb = cast(String8*) b;
    switch(op){
    case HashMapOpKind_Hash:  return(HASH_MAP_DEFAULT_HASH(sa->str, sa->size));
    case HashMapOpKind_Equal: return(string8_equal(*sa, *sb));
    }
    return(0);
}

internal u64
hm__hasheq_u64(HashMapOpKind op, void *a, void *b, u64 key_size)
{
    DOT_ASSERT(key_size == sizeof(u64), "hm_hasheq_u64 needs 8-byte keys, got %" PRIu64, key_size);
    u64 ka = *cast(u64*) a;
    switch(op){
    case HashMapOpKind_Hash:  return(hash_mix_u64(ka));
    case HashMapOpKind_Equal: return(ka == *cast(u64*) b);
    }
    return(0);
}

internal void *
hm__node_key(HashMapCtx *ctx, HashMapNode *node)
{
    return(cast(u8*) node + ctx->layout.key_offset);
}

internal void *
hm__node_value(HashMapCtx *ctx, HashMapNode *node)
{
    return(cast(u8*) node + ctx->layout.value_offset);
}

internal void
hm__init(Arena *arena, HashMapCtx *ctx, u32 bucket_count, HashMapLayout layout, HashMapHashEq *hasheq)
{
    DOT_ASSERT(IS_POW2(bucket_count) && bucket_count > 0, "Bucket count must be a power of 2!");
    DOT_ASSERT(hasheq, "Hashmap needs a hash/eq function, see hm_hasheq_*");
    DOT_ASSERT(layout.key_offset >= DOT_OFFSETOF(HashMapNode, payload) 
        && layout.entry_align >= DOT_ALIGNOF(HashMapNode),
        "Entry layout must start with HashMapNode's fields");

    MEMORY_ZERO_STRUCT(ctx);
    ctx->buckets      = PUSH_ARRAY(arena, HashMapNode*, bucket_count);
    ctx->bucket_count = bucket_count;
    ctx->layout       = layout;
    ctx->hasheq       = hasheq;
}

internal u64
hm__hash(HashMapCtx *ctx, void *key)
{
    DOT_ASSERT(ctx->hasheq, "Hashmap may not have been initialized");
    return(ctx->hasheq(HashMapOpKind_Hash, key, NULL, ctx->layout.key_size));
}

internal HashMapNode *
hm__find(HashMapCtx *ctx, void *key, u64 hash)
{
    DOT_ASSERT(ctx->bucket_count > 0, "Hashmap may not have been initialized");
    HashMapNode *first = ctx->buckets[MOD_POW2(hash, ctx->bucket_count)];
    for(HashMapNode *it = first; it; it = it->header.next){
        if(it->header.hash == hash && ctx->hasheq(HashMapOpKind_Equal, key, hm__node_key(ctx, it), ctx->layout.key_size)){
            return(it);
        }
    }
    return(NULL);
}

internal void *
hm__get(HashMapCtx *ctx, void *key)
{
    u64 hash = hm__hash(ctx, key);
    HashMapNode *node = hm__find(ctx, key, hash);
    return(node ? hm__node_value(ctx, node) : NULL);
}

internal HashMapNode *
hm__entry_alloc(Arena *arena, HashMapCtx *ctx)
{
    return(ARENA_PUSH(arena, ctx->layout.entry_size, ctx->layout.entry_align, true));
}

internal void *
hm__insert(HashMapCtx *ctx, void *key, HashMapNode *node, void *default_value)
{
    u64 hash = hm__hash(ctx, key);
    DOT_ASSERT(node, "hm_insert needs a node, see hm_entry_alloc");
    HashMapNode *existing = hm__find(ctx, key, hash);
    DOT_ASSERT(!existing, "hm_insert: key is already in the map");
    node->header.hash = hash;
    MEMORY_COPY(hm__node_key(ctx, node), key, ctx->layout.key_size);
    MEMORY_COPY(hm__node_value(ctx, node), default_value, ctx->layout.value_size);

    HashMapNode **bucket = &ctx->buckets[MOD_POW2(hash, ctx->bucket_count)];
    SLL_STACK_PUSH_NEXT(*bucket, node, header.next);
    ctx->count += 1;
    return(hm__node_value(ctx, node));
}

internal void *
hm__get_or_create(Arena *arena, HashMapCtx *ctx, void *key, void *default_value)
{
    void *value = hm__get(ctx, key);
    if(!value){
        HashMapNode *node = hm__entry_alloc(arena, ctx);
        value = hm__insert(ctx, key, node, default_value);
    }
    return(value);
}

internal void *
hm__iter_next(HashMapCtx *ctx, HashMapIter *it)
{
    if(it->node && it->node->header.next){
        it->node = it->node->header.next;
        return(hm__node_value(ctx, it->node));
    }
    for(u32 i = it->bucket_idx; i < ctx->bucket_count; ++i){
        if(ctx->buckets[i]){
            it->bucket_idx = i + 1;
            it->node       = ctx->buckets[i];
            return(hm__node_value(ctx, it->node));
        }
    }
    return(NULL);
}

internal HashMapNode *
hm__remove(HashMapCtx *ctx, void *key)
{
    u64 hash = hm__hash(ctx, key);
    HashMapNode **link = &ctx->buckets[MOD_POW2(hash, ctx->bucket_count)];
    while(*link){
        HashMapNode *node = *link;
        if(node->header.hash == hash && ctx->hasheq(HashMapOpKind_Equal, key, hm__node_key(ctx, node), ctx->layout.key_size)){
            *link             = node->header.next;
            node->header.next = NULL;
            ctx->count -= 1;
            return(node);
        }
        link = &node->header.next;
    }
    return(NULL);
}

DOT_TEST_SUITE(hm_tests)
{
    DOT_TestResults test = {0};
    Arena *arena = ARENA_CREATE();

    String8 alpha = str8("alpha");
    String8 beta  = str8("beta");
    String8 gamma = str8("gamma");

    HashMap(String8, u32) names = {0};
    names.default_value = 7;
    hm_init(arena, &names, 4, hm_hasheq_string8);

    *cast(u32*)hm_get_or_create(arena, &names, alpha) = 1;
    *cast(u32*)hm_get_or_create(arena, &names, alpha) = 1;
    *cast(u32*)hm_get_or_create(arena, &names, beta)  = 2;
    String8 alpha_copy = string8_copy(arena, alpha);
    DOT_TEST_CHECK(test, "String8 keys compare by content", *cast(u32*)hm_get(&names, alpha_copy) == 1);
    DOT_TEST_CHECK(test, "Missing key returns NULL", hm_get(&names, gamma) == NULL);
    DOT_TEST_CHECK(test, "New values start as default_value", *cast(u32*)hm_get_or_create(arena, &names, gamma) == 7);
    DOT_TEST_CHECK(test, "Count", hm_count(&names) == 3);
    DOT_TEST_CHECK(test, "Two lookups in one expression", *cast(u32*)hm_get(&names, alpha) + *cast(u32*)hm_get(&names, beta) == 3);

    HashMap(u64, f32) by_id = {0};
    hm_init(arena, &by_id, 2, hm_hasheq_u64);
    for(u64 i = 0; i < 64; ++i){
        *cast(f32*)hm_get_or_create(arena, &by_id, i) = cast(f32) i;
    }
    u64 key_41  = 41;
    u64 key_100 = 100;
    DOT_TEST_CHECK(test, "Chained buckets", *cast(f32*)hm_get(&by_id, key_41) == 41.0f);

    f32 sum = 0.0f;
    u32 visited = 0;
    HashMapIter it = {0};
    for(f32 *v = hm_iter_next(&by_id, &it); v; v = hm_iter_next(&by_id, &it)){
        sum += *v;
        visited += 1;
    }
    DOT_TEST_CHECK(test, "Iteration visits every entry", visited == 64 && sum == 2016.0f);

    f32 *removed_slot = hm_get(&by_id, key_41);
    HashMapNode *removed = hm_remove(&by_id, key_41);
    DOT_TEST_CHECK(test, "Remove existing key", removed && hm_get(&by_id, key_41) == NULL && hm_count(&by_id) == 63);
    DOT_TEST_CHECK(test, "Remove missing key", hm_remove(&by_id, key_41) == NULL);
    f32 *reused_slot = hm_insert(&by_id, key_100, removed);
    DOT_TEST_CHECK(test, "Caller reuses the removed node", reused_slot == removed_slot && *cast(f32*)hm_get(&by_id, key_100) == 0.0f);

    u64 key_200 = 200;
    HashMapNode *node_200 = hm_entry_alloc(arena, &by_id);
    f32 *inserted = hm_insert(&by_id, key_200, node_200);
    *inserted = 2.5f;
    DOT_TEST_CHECK(test, "Alloc + insert", *cast(f32*)hm_get(&by_id, key_200) == 2.5f && hm_count(&by_id) == 65);

    ARENA_DESTROY(arena);
    return(test);
}
