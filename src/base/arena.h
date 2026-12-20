#ifndef ARENA_H
#define ARENA_H

// --- ARENA ----
// Bump style allocator over its own OS reservation. We can specify the initial
// commit size as well as how often subsequent ones will force prefaulting
// again. Optionally, on LINUX we may use huge pages through THP. Every arena
// owns its memory: a system creates the arenas it needs, puts its own state at
// the start and destroys them when it dies

#ifndef ARENA_DEFAULT_RESERVE_SIZE
#   define ARENA_DEFAULT_RESERVE_SIZE DOT_MB(64)
#endif
#ifndef ARENA_DEFAULT_COMMIT_SIZE
#   define ARENA_DEFAULT_COMMIT_SIZE  DOT_KB(64)
#endif

enum
{
    ARENA_HEADER_SIZE_B     = ARCH_FALSE_SHARING_SIZE,
    ARENA_HEADER_ALIGN      = ARCH_FALSE_SHARING_SIZE,

    ARENA_DEFAULT_ALIGNMENT = 8,
};

typedef enum ArenaFlags
{
    ArenaFlags_LargePages = DOT_BIT(0),
}ArenaFlags;

struct Arena
{
    u64 used;
    u8 *base;

    u64 reserved; // Total usable memory
    u64 committed;
    u64 commit_size;

    ArenaFlags flags;

    String8 name;

    // Slot in BaseState's tracked arena list, DOT_TRACK_ARENAS only
    i64 tracked_index;
};

StaticAssert(ARENA_HEADER_SIZE_B <= OS_REGULAR_PAGE_SIZE, "Arena header doesn't fit min allocation granularity");
StaticAssert(sizeof(Arena) <= ARENA_HEADER_SIZE_B, "Arena header should fit in ARCH_FALSE_SHARING_SIZE to avoid false sharing on thread arenas");

typedef struct ArenaInitParams
{
    u64 reserve_size; // Virt reserved memory
    u64 commit_size; // Initial commit and the step every later commit grows by
    bool large_pages;

    String8 name;

    // Debug
    SourceLocation location;
}ArenaInitParams;

internal Arena *_arena_create(ArenaInitParams *);
internal void   _arena_destroy(Arena *arena, SourceLocation location);

internal void  *_arena_push(Arena *arena, u64 alloc_size, u64 alignment, b32 should_zero, SourceLocation location);
internal void  *_arena_push_copy(Arena *arena, const void *data, u64 size, u64 alignment, SourceLocation location);
internal void  *arena_realloc(Arena *arena, void *ptr, u64 old_size, u64 new_size); // (jd) Only used by libraries not supporting native arenas
internal void   _arena_reset(Arena *arena, SourceLocation location);
internal void   _arena_pop_to(Arena *arena, u64 pos, SourceLocation location);
internal void   arena_free(); // (jd) NOTE: Stub to pass to generic allocators
                              //
internal void       arena_print_debug(Arena *arena);
internal String8    arena_to_string(Arena *arena);


#define arena_create(...) _arena_create( \
    &(ArenaInitParams){ \
        .reserve_size       = ARENA_DEFAULT_RESERVE_SIZE,\
        .commit_size       = ARENA_DEFAULT_COMMIT_SIZE, \
        .large_pages        = false, \
        .name               = DOT_FILE_LINE, \
        .location           = SourceLocation(), \
        __VA_ARGS__ \
    } \
)

#define arena_reset(a)              _arena_reset((a), SourceLocation())
#define arena_destroy(a)            _arena_destroy((a), SourceLocation())
#define arena_pop_to(a, pos)        _arena_pop_to((a), (pos), SourceLocation())
#define arena_push(a, sz, align, z) _arena_push((a), (sz), (align), (z), SourceLocation())

#define push_array_aligned(arena, T, count, alignment)          (T*)arena_push(arena, sizeof(T) * (count), alignment, true)
#define push_array_no_zero_aligned(arena, T, count, alignment)  (T*)arena_push(arena, sizeof(T) * (count), alignment, false)
#define push_array(arena, T, count)                             push_array_aligned(arena, T, count, DOT_MAX(ARENA_DEFAULT_ALIGNMENT, AlignOf(T)))
#define push_array_no_zero(arena, T, count)                     push_array_no_zero_aligned(arena, T, count, DOT_MAX(ARENA_DEFAULT_ALIGNMENT, AlignOf(T)))

#define push_struct(arena, T)         push_array(arena, T, 1)
#define push_struct_no_zero(arena, T) push_array_no_zero(arena, T, 1)

//////////////////////////////////////////////////////////
/// TempArena
/// 

typedef struct TempArena{
    u64    prev_offset;
    Arena *arena;
}TempArena;

internal TempArena temp_arena_start(Arena *arena);
internal void      temp_arena_restore(TempArena temp);

#endif // !ARENA_H
