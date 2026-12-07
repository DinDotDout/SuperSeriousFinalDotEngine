#ifndef ARENA_H
#define ARENA_H

// --- ARENA ----
// Bump style allocator that allows specifying how much memory we want to
// physically back it instead of allowing regular OS lazy page mapping. We can
// specify initial commit size as well as how often subsequent ones will force
// prefaulting again. Optionally, on LINUX we may use huge pages through THP
//
// A "sparse" arena (ArenaFlags_Sparse) reserves a large chunk of virtual
// address space (eg 64GB) but never commits any of it itself: its committed
// field is forced to equal reserved right away, so arena_push's grow-on-demand
// path is never triggered on it. It exists only to be carved up: sub-arenas
// created with .parent pointing at it (eg 8GB each) get their own slice of
// that VA range and are the ones that actually commit pages, independently,
// as they are used.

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
    ArenaFlags_OwnsMemory = DOT_BIT(0),
    ArenaFlags_LargePages = DOT_BIT(1),
    ArenaFlags_Sparse     = DOT_BIT(2), // Reserve-only: committed is forced to reserved so it never self-commits; meant to be carved into sub-arenas
    // ArenaFlags_ChainArena = DOT_BIT(3),
}ArenaFlags;

typedef struct ArenaDebugScope ArenaDebugScope;
struct ArenaDebugScope
{
    Arena *this;
    ArenaDebugScope *next_sibling;
    ArenaDebugScope *last_child;
};

global ArenaDebugScope g_arena_debug_scope_root = {
    .this = NULL,
    .next_sibling = &g_arena_debug_scope_root,
    .last_child   = &g_arena_debug_scope_root,
};

struct Arena
{
    u64 used;
    u8 *base;

    u64 reserved; // Total usable memory
    u64 committed;
    u64 commit_size;

    ArenaFlags flags;

    String8 name;
};

StaticAssert(ARENA_HEADER_SIZE_B <= OS_REGULAR_PAGE_SIZE, "Arena header doesn't fit min allocation granularity");
StaticAssert(sizeof(Arena) <= ARENA_HEADER_SIZE_B, "Arena header should fit in ARCH_FALSE_SHARING_SIZE to avoid false sharing on thread arenas");

typedef struct ArenaInitParams
{
    // These 2 will be used to alloc from if not empty, otherwise we will make a new os alloc
    Arena *parent;
    u8 *buffer;

    u64 reserve_size; // Virt reserved memory
    u64 commit_size; // Initial commit and the step every later commit grows by
    bool large_pages;

    // If true, this arena only reserves virtual memory (committed is forced
    // to reserved so arena_push never grows it). Intended to be a single big
    // VA-space source (eg 64GB) that sub-arenas carve fixed-size ranges out
    // of via .parent; each sub-arena then commits its own memory on demand
    // as it is used, independently of its siblings.
    bool sparse;

    String8 name;
 
    // Debug
    SourceLocationField(location)
}ArenaInitParams;

internal Arena *arena__create(ArenaInitParams *);
internal void   arena__destroy(Arena *arena, SourceLocation location);

internal Arena  *arena_create_from_memory(ArenaInitParams *);
internal Arena  *arena_create_from_arena(ArenaInitParams *);
internal Arena  *arena_create_from_os(ArenaInitParams *);

internal void  *arena__push(Arena *arena, u64 alloc_size, u64 alignment, b32 should_zero, SourceLocation location);
internal void  *arena__push_copy(Arena *arena, void const *data, u64 size, u64 alignment, SourceLocation location);
internal void  *arena_realloc(Arena *arena, void *ptr, u64 old_size, u64 new_size); // (jd) Only used by libraries not supporting native arenas
internal void   arena__reset(Arena *arena, SourceLocation location);
internal void   arena__pop_to(Arena *arena, u64 pos, SourceLocation location);
internal void   arena_free(); // (jd) NOTE: Stub to pass to generic allocators
                              //
internal void       arena_print_debug(Arena *arena);
internal String8    arena_to_string(Arena *arena);


#define arena_create(...) arena__create( \
    &(ArenaInitParams){ \
        .reserve_size       = ARENA_DEFAULT_RESERVE_SIZE,\
        .parent             = NULL, \
        .commit_size        = ARENA_DEFAULT_COMMIT_SIZE, \
        .large_pages        = false, \
        .name               = DOT_FILE_LINE, \
        SourceLocationInit(location) \
        __VA_ARGS__ \
    } \
)

#define arena_reset(a)              arena__reset((a), SourceLocation())
#define arena_destroy(a)            arena__destroy((a), SourceLocation())
#define arena_pop_to(a, pos)        arena__pop_to((a), (pos), SourceLocation())

#define arena_push(a, sz, align, z) arena__push((a), (sz), (align), (z), SourceLocation())

#define push_array_aligned(arena, T, count, alignment)          (T*)arena_push(arena, sizeof(T) * (count), alignment, true)
#define push_array_no_zero_aligned(arena, T, count, alignment)  (T*)arena_push(arena, sizeof(T) * (count), alignment, false)
#define push_array(arena, T, count)                             push_array_aligned(arena, T, count, DOT_MAX(ARENA_DEFAULT_ALIGNMENT, DOT_ALIGNOF(T)))
#define push_array_no_zero(arena, T, count)                     push_array_no_zero_aligned(arena, T, count, DOT_MAX(ARENA_DEFAULT_ALIGNMENT, DOT_ALIGNOF(T)))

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
