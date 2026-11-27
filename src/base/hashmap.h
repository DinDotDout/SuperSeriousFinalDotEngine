#ifndef HASHMAP_H
#define HASHMAP_H

////////////////////////////////////////////////////////////////
/// Static hashing

#define FNV1A_OFFSET 0xcbf29ce484222325ull
#define FNV1A_PRIME  0x100000001b3ull

#define FNV1A_OFFSET 0xcbf29ce484222325ull
#define FNV1A_PRIME  0x100000001b3ull

#define DOT_FNV1A_STEP(h, c) ((h ^ (unsigned char)(c)) * FNV1A_PRIME)

#define DOT_FNV1A_1_UNCHECKED(s)  DOT_FNV1A_STEP(FNV1A_OFFSET, s[0])
#define DOT_FNV1A_2_UNCHECKED(s)  DOT_FNV1A_STEP(DOT_FNV1A_1_UNCHECKED(s), s[1])
#define DOT_FNV1A_3_UNCHECKED(s)  DOT_FNV1A_STEP(DOT_FNV1A_2_UNCHECKED(s), s[2])
#define DOT_FNV1A_4_UNCHECKED(s)  DOT_FNV1A_STEP(DOT_FNV1A_3_UNCHECKED(s), s[3])
#define DOT_FNV1A_5_UNCHECKED(s)  DOT_FNV1A_STEP(DOT_FNV1A_4_UNCHECKED(s), s[4])
#define DOT_FNV1A_6_UNCHECKED(s)  DOT_FNV1A_STEP(DOT_FNV1A_5_UNCHECKED(s), s[5])
#define DOT_FNV1A_7_UNCHECKED(s)  DOT_FNV1A_STEP(DOT_FNV1A_6_UNCHECKED(s), s[6])
#define DOT_FNV1A_8_UNCHECKED(s)  DOT_FNV1A_STEP(DOT_FNV1A_7_UNCHECKED(s), s[7])

#define DOT_FNV1A_1(s)  (DOT_STATIC_ASSERT_LITERAL_LEN(s,1), DOT_FNV1A_1_UNCHECKED(s))
#define DOT_FNV1A_2(s)  (DOT_STATIC_ASSERT_LITERAL_LEN(s,2), DOT_FNV1A_2_UNCHECKED(s))
#define DOT_FNV1A_3(s)  (DOT_STATIC_ASSERT_LITERAL_LEN(s,3), DOT_FNV1A_3_UNCHECKED(s))
#define DOT_FNV1A_4(s)  (DOT_STATIC_ASSERT_LITERAL_LEN(s,4), DOT_FNV1A_4_UNCHECKED(s))
#define DOT_FNV1A_5(s)  (DOT_STATIC_ASSERT_LITERAL_LEN(s,5), DOT_FNV1A_5_UNCHECKED(s))
#define DOT_FNV1A_6(s)  (DOT_STATIC_ASSERT_LITERAL_LEN(s,6), DOT_FNV1A_6_UNCHECKED(s))
#define DOT_FNV1A_7(s)  (DOT_STATIC_ASSERT_LITERAL_LEN(s,7), DOT_FNV1A_7_UNCHECKED(s))
#define DOT_FNV1A_8(s)  (DOT_STATIC_ASSERT_LITERAL_LEN(s,8), DOT_FNV1A_8_UNCHECKED(s))

#define FNV1A_PAD_4(s)  ("" s "\0\0\0")
#define FNV1A_PAD_6(s)  ("" s "\0\0\0\0\0")
#define FNV1A_PAD_8(s)  ("" s "\0\0\0\0\0\0\0")
#define FNV1A_PAD_16(s) ("" s "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0")

#define FNV1A_STEP(p, s, i, h) (((h) ^ (u8)(p)[i]) * ((i) < sizeof(s) - 1 ? FNV1A_PRIME : 1ull))

#define FNV1A_UPTO_4(p, s, h) \
	FNV1A_STEP(p, s, 3,        \
	FNV1A_STEP(p, s, 2,        \
	FNV1A_STEP(p, s, 1,        \
	FNV1A_STEP(p, s, 0, h))))

#define FNV1A_UPTO_8(p, s, h) \
	FNV1A_STEP(p, s, 7,        \
	FNV1A_STEP(p, s, 6,        \
	FNV1A_STEP(p, s, 5,        \
	FNV1A_STEP(p, s, 4,        \
	FNV1A_UPTO_4(p, s, h)))))

#define FNV1A_UPTO_6(p, s, h) \
	FNV1A_STEP(p, s, 5,        \
	FNV1A_STEP(p, s, 4,        \
	FNV1A_UPTO_4(p, s, h)))

#define FNV1A_UPTO_16(p, s, h) \
	FNV1A_STEP(p, s, 15,        \
	FNV1A_STEP(p, s, 14,        \
	FNV1A_STEP(p, s, 13,        \
	FNV1A_STEP(p, s, 12,        \
	FNV1A_STEP(p, s, 11,        \
	FNV1A_STEP(p, s, 10,        \
	FNV1A_STEP(p, s, 9,         \
	FNV1A_STEP(p, s, 8,         \
	FNV1A_UPTO_8(p, s, h)))))))))

// Using + opearator allows storing the has in a static variable
#define STATIC_FNV1A_4(str)  (DOT_STATIC_ASSERT_EXPR(sizeof(str) - 1 <= 4,  "STATIC_FNV1A_4: string longer than 4 chars, use STATIC_FNV1A_6") \
    + (u64)FNV1A_UPTO_4(FNV1A_PAD_4(str), str, FNV1A_OFFSET))

#define STATIC_FNV1A_6(str)  (DOT_STATIC_ASSERT_EXPR(sizeof(str) - 1 <= 6,  "STATIC_FNV1A_6: string longer than 6 chars, use STATIC_FNV1A_8") \
    + (u64)FNV1A_UPTO_6(FNV1A_PAD_6(str), str, FNV1A_OFFSET))

#define STATIC_FNV1A_8(str)  (DOT_STATIC_ASSERT_EXPR(sizeof(str) - 1 <= 8,  "STATIC_FNV1A_8: string longer than 8 chars, use STATIC_FNV1A_16") \
    + (u64)FNV1A_UPTO_8(FNV1A_PAD_8(str), str, FNV1A_OFFSET))

#define STATIC_FNV1A_16(str) (DOT_STATIC_ASSERT_EXPR(sizeof(str) - 1 <= 16, "STATIC_FNV1A_16: string longer than 16 chars, use hash_fnv1a_u64") \
    + (u64)FNV1A_UPTO_16(FNV1A_PAD_16(str), str, FNV1A_OFFSET))

#define STATIC_FNV1A(str) STATIC_FNV1A_6(str)

////////////////////////////////////////////////////////////////
/// Dynamic hashing

typedef enum HashMapOpKind
{
    HashMapOpKind_Hash,
    HashMapOpKind_Equal,
}HashMapOpKind;

typedef u64 HashMapHashEq(HashMapOpKind op, void *a, void *b, u64 key_size);

typedef struct Hash128
{
    u64 lo;
    u64 hi;
}Hash128;

internal u64     hash_fnv1a_u64(void *data, u64 size);
internal u64     hash_djb2_u64(void *data, u64 size);
internal u64     hash_mix_u64(u64 x);
internal u64     hash_xxh3_u64(void const *data, u64 size);
internal u64     hash_xxh3_u64_seed(void const *data, u64 size, u64 seed);
internal Hash128 hash_xxh3_128(void const *data, u64 size, u64 seed);

#ifndef HASH_MAP_DEFAULT_HASH
#define HASH_MAP_DEFAULT_HASH hash_fnv1a_u64
#endif

typedef struct HashMapNode HashMapNode;
typedef struct HashMapNodeHeader
{
    HashMapNode *next;
    u64          hash;
}HashMapNodeHeader;

struct HashMapNode
{
    HashMapNodeHeader header;
    u8                payload[]; // K key; V value;
};

typedef struct HashMapLayout
{
    u32 entry_size;
    u32 entry_align;

    u32 key_offset;
    u32 key_size;

    u32 value_offset;
    u32 value_size;
}HashMapLayout;

typedef struct HashMapCtx
{
    HashMapNode  **buckets;
    u32            bucket_count;
    u32            count;

    HashMapLayout  layout;
    HashMapHashEq *hasheq;
}HashMapCtx;

typedef struct HashMapIter
{
    u32          bucket_idx;
    HashMapNode *node;
}HashMapIter;

// The entry pointer is type only, never set: it carries K and V for the macros below. It starts with
// HashMapNodeHeader instead of embedding HashMapNode (a struct with a flexible array can't be nested)
#define HashMap(K, V) \
struct \
{ \
    HashMapCtx ctx; \
    V default_value; \
    struct { HashMapNodeHeader header; K key; V value; } *entry; \
}

////////////////////////////////////////////////////////////////
/// Internal: used by macros

internal u64   hm__hasheq_bytes(HashMapOpKind op, void *a, void *b, u64 key_size);
internal u64   hm__hasheq_string8(HashMapOpKind op, void *a, void *b, u64 key_size);
internal u64   hm__hasheq_u64(HashMapOpKind op, void *a, void *b, u64 key_size);

internal void         hm__init(Arena *arena, HashMapCtx *ctx, u32 bucket_count, HashMapLayout layout, HashMapHashEq *hasheq);
internal u64          hm__hash(HashMapCtx *ctx, void *key);
internal void        *hm__get(HashMapCtx *ctx, void *key);
internal HashMapNode *hm__entry_alloc(Arena *arena, HashMapCtx *ctx);
internal void        *hm__insert(HashMapCtx *ctx, void *key, HashMapNode *node, void *default_value);
internal void        *hm__get_or_create(Arena *arena, HashMapCtx *ctx, void *key, void *default_value);
internal void        *hm__iter_next(HashMapCtx *ctx, HashMapIter *it);
internal HashMapNode *hm__remove(HashMapCtx *ctx, void *key);

// key_size also checks that the hasheq's key type matches the map's (sizeof doesn't evaluate it)
#define HM__LAYOUT(hm, typed_hasheq) \
((HashMapLayout){ \
    .entry_size   = sizeof(*(hm)->entry), \
    .entry_align  = DOT_ALIGNOF_EXPR(*(hm)->entry), \
    .key_offset   = DOT_OFFSETOF_EXPR((hm)->entry, key), \
    .key_size     = sizeof(*TYPE_CHECKED(&(hm)->entry->key, (typed_hasheq).key_type)), \
    .value_offset = DOT_OFFSETOF_EXPR((hm)->entry, value), \
    .value_size   = sizeof((hm)->entry->value), \
})

// Typed value pointer with typeof, plain void* without it
#define HM__CAST(hm) cast_typeof(&(hm)->entry->value)
//
#define HashMapHashEqOf(K) struct { HashMapHashEq *hasheq; K *key_type; }
#define HM_HASHEQ(K, fn)  ((HashMapHashEqOf(K)){ .hasheq = (fn) })


////////////////////////////////////////////////////////////////
/// HashMap API
//

#define hm_hasheq_bytes(K)  HM_HASHEQ(K, hm__hasheq_bytes)
#define hm_hasheq_string8   HM_HASHEQ(String8, hm__hasheq_string8)
#define hm_hasheq_u64       HM_HASHEQ(u64, hm__hasheq_u64)

#define hm_init(arena, hm, bucket_count, typed_hasheq) \
    hm__init((arena), &(hm)->ctx, (bucket_count), HM__LAYOUT(hm, typed_hasheq), (typed_hasheq).hasheq)

#define hm_hash(hm, k)                  hm__hash(&(hm)->ctx, &(k))
#define hm_get(hm, k)                   (HM__CAST(hm) hm__get(&(hm)->ctx, &(k)))
#define hm_iter_next(hm, it)            (HM__CAST(hm) hm__iter_next(&(hm)->ctx, (it)))
#define hm_count(hm)                    ((hm)->ctx.count)

#define hm_entry_alloc(arena, hm)       hm__entry_alloc((arena), &(hm)->ctx)
#define hm_insert(hm, k, node)          (HM__CAST(hm) hm__insert(&(hm)->ctx, &(k), (node), &(hm)->default_value))
#define hm_remove(hm, k)                hm__remove(&(hm)->ctx, &(k))
#define hm_get_or_create(arena, hm, k)  (HM__CAST(hm) hm__get_or_create((arena), &(hm)->ctx, &(k), &(hm)->default_value))

#endif // !HASHMAP_H
