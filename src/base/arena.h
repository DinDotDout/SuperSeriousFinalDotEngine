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

DOT_STATIC_ASSERT(ARENA_HEADER_SIZE_B <= OS_REGULAR_PAGE_SIZE, "Arena header doesn't fit min allocation granularity");
DOT_STATIC_ASSERT(sizeof(Arena) <= ARENA_HEADER_SIZE_B, "Arena header should fit in ARCH_FALSE_SHARING_SIZE to avoid false sharing on thread arenas");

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

typedef struct ArenaOpParams{
    Arena *arena;
    SourceLocationField(location)
}ArenaOpParams;

internal Arena  *arena_create_(ArenaInitParams *);
internal void   arena_destroy(ArenaOpParams *);

internal Arena  *arena_create_from_memory(ArenaInitParams *);
internal Arena  *arena_create_from_arena(ArenaInitParams *);
internal Arena  *arena_create_from_os(ArenaInitParams *);

internal void  *arena_push(ArenaOpParams *, u64 alloc_size, u64 alignment, b32 should_zero);
internal void  *arena_push_copy(ArenaOpParams *op, void const *data, u64 size, u64 alignment);
internal void  *arena_realloc(Arena *arena, void *ptr, u64 old_size, u64 new_size); // (jd) Only used by libraries not supporting native arenas
internal void   arena_reset(ArenaOpParams *);
internal void   arena_pop_to(ArenaOpParams *, u64 pos);
internal void   arena_free(); // (jd) NOTE: Stub to pass to generic allocators
                              //
internal void       arena_print_debug(Arena *arena);
internal String8    arena_to_string(Arena *arena);


#define ARENA_DEFAULT_PARAMS(...) \
    &(ArenaInitParams){ \
        .reserve_size       = ARENA_DEFAULT_RESERVE_SIZE,\
        .parent             = NULL, \
        .commit_size        = ARENA_DEFAULT_COMMIT_SIZE, \
        .large_pages        = false, \
        .name               = DOT_FILE_LINE, \
        SourceLocationInit(location) \
        __VA_ARGS__ \
    }
#define ARENA_OP_PARAMS(...) \
    &(ArenaOpParams){ \
        SourceLocationInit(location) \
        __VA_ARGS__ \
    }


#define ARENA_CREATE(...)           arena_create_(ARENA_DEFAULT_PARAMS(__VA_ARGS__))
#define ARENA_RESET(a)              arena_reset(ARENA_OP_PARAMS(.arena = (a)));
#define ARENA_DESTROY(a)            arena_destroy(ARENA_OP_PARAMS(.arena = (a)));

#define ARENA_PUSH(a, sz, align, z) arena_push(ARENA_OP_PARAMS(.arena = (a)), (sz), (align), (z))

#define PUSH_SIZE_NO_ZERO(arena, size)      ARENA_PUSH(arena, size, ARENA_DEFAULT_ALIGNMENT, false)
#define PUSH_SIZE(arena, size)              ARENA_PUSH(arena, size, ARENA_DEFAULT_ALIGNMENT, true)

#define PUSH_ARRAY_ALIGNED(arena, T, count, alignment)          (T*)ARENA_PUSH(arena, sizeof(T) * (count), alignment, true)
#define PUSH_ARRAY_NO_ZERO_ALIGNED(arena, T, count, alignment)  (T*)ARENA_PUSH(arena, sizeof(T) * (count), alignment, false)
#define PUSH_ARRAY(arena, T, count)                             (T*)ARENA_PUSH(arena, sizeof(T) * (count), DOT_MAX(ARENA_DEFAULT_ALIGNMENT, DOT_ALIGNOF(T)), true)
#define PUSH_ARRAY_NO_ZERO(arena, T, count)                     (T*)ARENA_PUSH(arena, sizeof(T) * (count), DOT_MAX(ARENA_DEFAULT_ALIGNMENT, DOT_ALIGNOF(T)), false)

// (jd) NOTE: This is used to bypass type checking in certain cases we are sure the types will match
#define PUSH_ARRAY_UNTYPED(arena, elem_0_t, count)              (void*) ARENA_PUSH(arena, sizeof(elem_0_t) * (count), DOT_MAX(ARENA_DEFAULT_ALIGNMENT, DOT_ALIGNOF(elem_0_t)), true)

#define PUSH_STRUCT_NO_ZERO(arena, T) (T*)PUSH_ARRAY_NO_ZERO(arena, T, 1)
#define PUSH_STRUCT(arena, T) (T*)PUSH_ARRAY(arena, T, 1)

#define PUSH_COPY(a, ...) (cast_typeof((__VA_ARGS__)) arena_push_copy(ARENA_OP_PARAMS(.arena = (a)), (__VA_ARGS__), sizeof(*(__VA_ARGS__)), DOT_ALIGNOF_EXPR(*(__VA_ARGS__))))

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
