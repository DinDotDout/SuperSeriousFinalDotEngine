internal Arena*
arena__create(ArenaInitParams *params)
{
    AssertAt(params->location, params->reserve_size > ARENA_HEADER_SIZE_B, "Arena metadata cannot fit in reserved space");
    Arena *arena;
    if(params->buffer){
        arena = arena_create_from_memory(params);
    }else if(params->parent){
        arena = arena_create_from_arena(params);
    }else{
        arena = arena_create_from_os(params);
    }
    return arena;
}

internal Arena*
arena_create_from_memory(ArenaInitParams *params)
{
    log_info_at(params->location, "Allocating arena from buffer with {}", fmt_mem_size(params->reserve_size));
    uptr base = cast(uptr)params->buffer;
    uptr align = ALIGN_POW2(base, ARENA_HEADER_ALIGN);
    iptr diff = align - base;
    u64 usable_reserved = params->reserve_size - diff;
    if(params->sparse){
        log_warning("Trying to create sparse non owning arena, this flag only applies to OS arenas");
    }

    // If the buffer came from a sparse parent, it is raw reserved-but-uncommitted
    // VA space (mprotect(PROT_NONE)/PAGE_NOACCESS): we must physically commit our
    // own initial slice and track real committed state, same as an OS-backed
    // arena would, instead of assuming the memory is already backed.
    b32 sparse_backing = params->parent && DOT_BITS_MATCH(params->parent->flags, ArenaFlags_Sparse);
    u64 committed = usable_reserved; // NOTE: default assumes caller-owned memory is already backed
    u64 page_size = params->large_pages ? OS_LARGE_PAGE_SIZE : OS_REGULAR_PAGE_SIZE;
    u64 commit_size = ALIGN_POW2(DOT_MAX(params->commit_size, page_size), page_size);
    if(sparse_backing){
        u64 initial_commit = DOT_MIN(commit_size, usable_reserved);
        if(params->large_pages){
            os_commit_large(cast(void*)align, initial_commit);
        }else{
            os_commit(cast(void*)align, initial_commit);
        }
        committed = initial_commit;
    }

    Arena *arena =              cast(Arena*)align;
    arena->base               = cast(u8*)align,
    arena->reserved           = usable_reserved,
    arena->committed          = committed,
    arena->commit_size        = commit_size,
    arena->flags              = params->large_pages ? ArenaFlags_LargePages : 0,
    arena->name               = params->name,

    arena_reset(arena);
    return arena;
}

internal Arena*
arena_create_from_arena(ArenaInitParams *params)
{
    log_info_at(params->location, "Allocating arena from parent:");
    arena_print_debug(params->parent);
    if(DOT_BITS_MATCH(params->parent->flags, ArenaFlags_Sparse)){
        // Sub-arenas carved from a sparse parent commit their own memory
        // independently via os_commit/mprotect, which only operates at page
        // granularity: both the start and size of each slice must land on a
        // page boundary so siblings can never share (and fight over) a page.
        u64 page_size = params->large_pages ? OS_LARGE_PAGE_SIZE : OS_REGULAR_PAGE_SIZE;
        params->reserve_size = ALIGN_POW2(params->reserve_size, page_size);
        params->buffer = arena_push(params->parent, params->reserve_size, page_size, false);
    }else{
        params->buffer = push_array_no_zero(params->parent, u8, params->reserve_size);
    }
    Arena *arena = arena_create_from_memory(params);
    return arena;
}

internal Arena*
arena_create_from_os(ArenaInitParams *params)
{
    AssertAt(params->location, params->reserve_size > 0, "No reserve_size provided");
    log_info_at(params->location, "Allocating arena from os");
    log_info_at(params->location, "Arena \"{}\": requested {}", fmt_str8(params->name), fmt_mem_size(params->reserve_size));

    u64 page_size = params->large_pages ? OS_LARGE_PAGE_SIZE : OS_REGULAR_PAGE_SIZE;

    u64 reserved    = ALIGN_POW2(params->reserve_size, page_size);
    u64 commit_size = ALIGN_POW2(DOT_MAX(params->commit_size, page_size), page_size);

    void *memory = os_reserve(reserved);

    u64 initial_commit;
    if(params->sparse){
        initial_commit = ALIGN_POW2(ARENA_HEADER_SIZE_B, page_size);
    }else{
        initial_commit = DOT_MIN(commit_size, reserved);
    }

    if(params->large_pages){
        os_commit_large(memory, initial_commit);
    }else{
        os_commit(memory, initial_commit);
    }
    Arena* arena = cast(Arena*) memory;
    *arena = (Arena){
        .base               = memory,
        .reserved           = reserved,
        .committed          = params->sparse ? reserved : initial_commit, // Force max commited to prevent this allocating space
        .commit_size        = commit_size,
        .flags              = ArenaFlags_OwnsMemory
                             | (params->large_pages ? ArenaFlags_LargePages : 0)
                             | (params->sparse ? ArenaFlags_Sparse : 0),
        .name               = params->name,
    };
    arena_reset(arena);
    return arena;
}

internal void
arena__pop_to(Arena *arena, u64 pos, SourceLocation location)
{
    DOT_UNUSED(location);
    u64 new_used = DOT_CLAMP_BOT(ARENA_HEADER_SIZE_B, pos);
    ASAN_POISON(arena->base + new_used, arena->reserved - new_used);
    arena->used = new_used;
}

internal void
arena__reset(Arena *arena, SourceLocation location)
{
    arena__pop_to(arena, 0, location);
}

internal void *
arena_realloc(Arena *arena, void *ptr, u64 old_size, u64 new_size)
{
    void *result = push_array_no_zero(arena, u8, new_size);
    if(ptr && result){ MEMORY_COPY(result, ptr, DOT_MIN(old_size, new_size)); }
    return(result);
}

internal void
arena__destroy(Arena *arena, SourceLocation location)
{
    DOT_UNUSED(location);
    u64 reserved    = arena->reserved;
    void *base      = arena->base;
    arena->used                 = 0;
    arena->reserved             = 0;
    arena->commit_size          = 0;
    if(!DOT_BITS_MATCH(arena->flags, ArenaFlags_OwnsMemory)){
        log_warning_at(location,
            "Trying to free sub-arena '{}'! This arena does not own the memory!",
            fmt_str8(arena->name)
        );
        return;
    }
    log_info("Arena \"{}\": freed {}", fmt_str8(arena->name), fmt_mem_size(arena->reserved));
    os_release(base, reserved);
}

internal void *
arena__push(Arena *arena, u64 alloc_size, u64 alignment, b32 should_zero, SourceLocation location)
{
    DOT_UNUSED(location);
    // NOTE: zero size is valid so we can construct objects / arrays without
    // spreading a bunch of if statements on user code if make a 0 size array
    // (by error), then another array and try to write through first we will
    // corrupt the memory
    if(alloc_size <= 0){
        return NULL;
    }
    uptr arena_base = cast(uptr)arena->base;
    uptr current_address =  arena_base + arena->used;
    uptr aligned_address = ALIGN_POW2(current_address, alignment);
    u8 *mem_offset = cast(u8*) aligned_address;
    AssertAt(location, (aligned_address % alignment) == 0, "Unaligned address");
    usize required_padded = aligned_address - current_address + alloc_size;
    arena->used += required_padded;

    // NOTE: sparse arenas force committed == reserved so the grow-on-demand
    // path below never runs for them; without this check they'd have no
    // guard at all against handing out a pointer past the reserved region.
    if(DOT_UNLIKELY(arena->used > arena->reserved)){
        arena_print_debug(arena);
        arena->used -= required_padded;
        FatalErrorAt(location, "Arena '{}' exceeded reserved capacity (used={}, reserved={})", fmt_str8(arena->name), fmt_mem_size(arena->used), fmt_mem_size(arena->reserved));
    }

    b32 need_more_pages = arena->used > arena->committed;
    b32 is_sparse = DOT_BITS_MATCH(arena->flags, ArenaFlags_Sparse);
    if(need_more_pages && !is_sparse){
        i64 needed_memory = arena->used - arena->committed;

        b32 large_pages = DOT_BITS_MATCH(arena->flags, ArenaFlags_LargePages);
        u64 page_size = large_pages ? OS_LARGE_PAGE_SIZE : OS_REGULAR_PAGE_SIZE;
        usize need_aligned = ALIGN_POW2(needed_memory, page_size);
        usize commit_size  = DOT_MAX(arena->commit_size, need_aligned);
        usize arena_leftover_memory = arena->reserved - arena->committed;
        if(commit_size > arena_leftover_memory) commit_size = need_aligned;
        if(DOT_UNLIKELY(commit_size > arena_leftover_memory)){
            arena_print_debug(arena);
            FatalErrorAt(location, "Can't commit more memory total = {}, needed = {}; leftover = {}", fmt_mem_size(arena->reserved), fmt_mem_size(commit_size), fmt_mem_size(arena_leftover_memory));
        }
        uptr commit_pos = arena_base + arena->committed;
        if(large_pages){
            os_commit_large((void*)commit_pos, commit_size);
        }else{
            os_commit((void*)commit_pos, commit_size);
        }
        arena->committed += commit_size;
    }
    ASAN_UNPOISON(mem_offset, required_padded);

    // New pages are zeroed out + we could incurr writting into non mapped regions
    if(should_zero && !is_sparse){
        MEMORY_ZERO(mem_offset, required_padded);
    }
    return mem_offset;
}

internal void *
arena__push_copy(Arena *arena, void const *data, u64 size, u64 alignment, SourceLocation location)
{
    void *result = arena__push(arena, size, alignment, false, location);
    MEMORY_COPY_NO_ALIAS(result, data, size);
    return result;
}

internal void
arena_free()
{
}

internal String8
arena_to_string(Arena *arena)
{
    String8 str = str8();
    if(!arena){
        str = str8("Arena: <null>\n");
        return str;
    }

    b32 large_pages = DOT_BITS_MATCH(arena->flags, ArenaFlags_LargePages);
    const u64 page_size = large_pages ? OS_LARGE_PAGE_SIZE : OS_REGULAR_PAGE_SIZE;

    b32 sparse = DOT_BITS_MATCH(arena->flags, ArenaFlags_Sparse);
    const u64 committed_pages = arena->committed / page_size;
    const u64 reserved_pages  = arena->reserved / page_size;
    String8 name        = arena->name.size > 0 ? arena->name : str8("<unnamed>");
    String8 sparse_note = sparse ? str8(" [sparse: not actually backed]") : str8();
    String8 page_kind   = large_pages ? str8("large pages") : str8("regular pages");
    str = str8_fmt(arena,
        "Arena '{}'\n"
        "  Base:              {}\n"
        "  Used:              {}\n"
        "  Committed:         {} ({} pages){}\n"
        "  Reserved:          {} ({} pages)\n"
        "  Page size:         {} ({})\n"
        "  Commit size:       {}\n",
        fmt_str8(name),
        fmt_ptr(arena->base),
        fmt_mem_size(arena->used),
        fmt_mem_size(arena->committed), fmt_uint(committed_pages), fmt_str8(sparse_note),
        fmt_mem_size(arena->reserved), fmt_uint(reserved_pages),
        fmt_mem_size(page_size), fmt_str8(page_kind),
        fmt_mem_size(arena->commit_size)
    );
    return str;
}

internal void
arena_print_debug(Arena *arena)
{
    if(!arena){
        log_info("Arena: <null>");
        return;
    }

    b32 large_pages = DOT_BITS_MATCH(arena->flags, ArenaFlags_LargePages);
    const u64 page_size = large_pages ? OS_LARGE_PAGE_SIZE : OS_REGULAR_PAGE_SIZE;

    b32 sparse = DOT_BITS_MATCH(arena->flags, ArenaFlags_Sparse);
    const u64 committed_pages = arena->committed / page_size;
    const u64 reserved_pages  = arena->reserved / page_size;
    String8 name        = arena->name.size > 0 ? arena->name : str8("<unnamed>");
    String8 sparse_note = sparse ? str8(" [sparse: not actually backed]") : str8();
    String8 page_kind   = large_pages ? str8("large pages") : str8("regular pages");
    log_info("Arena '{}'", fmt_str8(name));
    log_info("  Base:              {}", fmt_ptr(arena->base));
    log_info("  Used:              {}", fmt_mem_size(arena->used));
    log_info("  Committed:         {} ({} pages){}", fmt_mem_size(arena->committed), fmt_uint(committed_pages), fmt_str8(sparse_note));
    log_info("  Reserved:          {} ({} pages)", fmt_mem_size(arena->reserved), fmt_uint(reserved_pages));
    log_info("  Page size:         {} ({})", fmt_mem_size(page_size), fmt_str8(page_kind));
    log_info("  Commit size:       {}", fmt_mem_size(arena->commit_size));
}

internal TempArena
temp_arena_start(Arena *arena)
{
    TempArena sa;
    sa.arena = arena;
    sa.prev_offset = arena->used;
    return sa;
}

internal void
temp_arena_restore(TempArena temp)
{
    temp.arena->used = temp.prev_offset;
}

internal inline DOT_TestResults
test_basic_allocation_fn(void)
{
    DOT_TestResults test = {0};

    Arena *arena = arena_create(.reserve_size = DOT_MB(4), .commit_size = DOT_KB(64));

    DOT_TEST_CHECK(test, "Arena created", arena != NULL);
    DOT_TEST_CHECK(test, "Reserve size", arena->reserved >= DOT_MB(4));
    DOT_TEST_CHECK(test, "Commit size", arena->committed >= DOT_KB(64));
    DOT_TEST_CHECK(test, "Initial used", arena->used == ARENA_HEADER_SIZE_B);

    arena_destroy(arena);
    return test;
}

internal inline DOT_TestResults
test_alignment_fn(void)
{
    DOT_TestResults test = {0};

    Arena *arena = arena_create(.reserve_size = DOT_MB(2), .commit_size = DOT_KB(64));

    u8 *p1 = push_array_aligned(arena, u8, 32, 8);
    DOT_TEST_CHECK(test, "Align 8", ((uintptr_t)p1 % 8) == 0);

    u8 *p2 = push_array_aligned(arena, u8, 64, 64);
    DOT_TEST_CHECK(test, "Align 64", ((uintptr_t)p2 % 64) == 0);

    arena_destroy(arena);
    return test;
}

internal inline DOT_TestResults
test_out_of_bounds_fn(void)
{
    DOT_TestResults test = {0};

    Arena *arena = arena_create(.reserve_size = DOT_MB(1), .commit_size = DOT_KB(64));

    push_array(arena, u8, DOT_MB(1) - sizeof(Arena) - 128);

    void *p = push_array_no_zero(arena, u8, DOT_KB(256));
    DOT_TEST_CHECK(test, "Out-of-bounds returns NULL", p == NULL);

    arena_destroy(arena);
    return test;
}

internal inline DOT_TestResults
test_reset_fn(void)
{
    DOT_TestResults test = {0};

    Arena *arena = arena_create(.reserve_size = DOT_MB(2), .commit_size = DOT_KB(64));

    push_array(arena, u8, 128);
    DOT_TEST_CHECK(test, "Used > sizeof(Arena)", arena->used > sizeof(Arena));

    arena_reset(arena);

    DOT_TEST_CHECK(test, "Used reset", arena->used == ARENA_HEADER_SIZE_B);
    DOT_TEST_CHECK(test, "Reserve preserved", arena->reserved >= DOT_MB(2));
    DOT_TEST_CHECK(test, "Commit preserved", arena->committed >= DOT_KB(64));

    arena_destroy(arena);
    return test;
}

internal inline DOT_TestResults
test_large_pages_fn(void)
{
    DOT_TestResults test = {0};

    Arena *arena = arena_create(
        .reserve_size = DOT_MB(32),
        .commit_size = DOT_MB(2),
        .large_pages = true
    );

    DOT_TEST_CHECK(test, "Large pages flag", DOT_BITS_MATCH(arena->flags, ArenaFlags_LargePages));
    DOT_TEST_CHECK(test, "Commit LP aligned", arena->committed % OS_LARGE_PAGE_SIZE == 0);
    DOT_TEST_CHECK(test, "Reserve LP aligned", arena->reserved % OS_LARGE_PAGE_SIZE == 0);

    arena_destroy(arena);
    return test;
}

internal inline DOT_TestResults
test_sparse_fn(void)
{
    DOT_TestResults test = {0};

    Arena *root = arena_create(.reserve_size = DOT_MB(64), .sparse = true);

    DOT_TEST_CHECK(test, "Sparse root created", root != NULL);
    DOT_TEST_CHECK(test, "Sparse flag set", DOT_BITS_MATCH(root->flags, ArenaFlags_Sparse));
    DOT_TEST_CHECK(test, "Sparse committed forced to reserved", root->committed == root->reserved);

    Arena *child_a = arena_create(.parent = root, .reserve_size = DOT_MB(16), .commit_size = DOT_KB(64));
    Arena *child_b = arena_create(.parent = root, .reserve_size = DOT_MB(16), .commit_size = DOT_KB(64));

    DOT_TEST_CHECK(test, "Child A created", child_a != NULL);
    DOT_TEST_CHECK(test, "Child B created", child_b != NULL);
    DOT_TEST_CHECK(test, "Child A not itself sparse", !DOT_BITS_MATCH(child_a->flags, ArenaFlags_Sparse));
    DOT_TEST_CHECK(test, "Child A committed tracks real memory", child_a->committed < child_a->reserved);
    DOT_TEST_CHECK(test, "Child A committed at least commit_size", child_a->committed >= DOT_KB(64));

    u8 *p = push_array(child_a, u8, DOT_MB(1));
    DOT_TEST_CHECK(test, "Child A push succeeded", p != NULL);
    if(p){
        p[0] = 0xAB;
        p[DOT_MB(1) - 1] = 0xCD;
        DOT_TEST_CHECK(test, "Child A memory is actually writable", p[0] == 0xAB && p[DOT_MB(1) - 1] == 0xCD);
    }
    DOT_TEST_CHECK(test, "Child A grew its own commit", child_a->committed >= child_a->used);

    u8 *q = push_array(child_b, u8, 64);
    DOT_TEST_CHECK(test, "Child B push independent of A", q != NULL);
    if(q){
        q[0] = 0xEF;
        DOT_TEST_CHECK(test, "Child B memory is actually writable", q[0] == 0xEF);
    }
    DOT_TEST_CHECK(test, "Siblings didn't overlap", (void*)p != (void*)q);

    arena_destroy(root);
    return test;
}

internal inline DOT_TestResults
test_padding_behavior_fn(void)
{
    DOT_TestResults test = {0};

    Arena *arena = arena_create(.reserve_size = DOT_MB(1), .commit_size = DOT_KB(64));

    u64 before = arena->used;
    u8 *p = push_array_aligned(arena, u8, 16, 64);

    DOT_TEST_CHECK(test, "Ptr not NULL", p != NULL);
    DOT_TEST_CHECK(test, "Alignment 64", ((uintptr_t)p % 64) == 0);
    DOT_TEST_CHECK(test, "Used increased", arena->used >= before + 16);

    arena_destroy(arena);
    return test;
}

// #include <sys/resource.h>
// NO_ASAN internal inline void
// test_page_fault_progression()
// {
//     Arena *arena = arena_create(
//         .reserve_size = DOT_MB(300),
//         .commit_size = DOT_MB(200),
//         // .large_pages = true,
//     );
//
//     struct rusage before, after;
//
//     u64 pages = (arena->reserved / OS_REGULAR_PAGE_SIZE) - 1;
//
//     u64 nofault_start = 0;
//     u64 nofault_count = 0;
//
//     for (u64 i = 0; i < pages; ++i) {
//         getrusage(RUSAGE_SELF, &before);
//
//         u8 *mem = push_array_no_zero(arena, u8, OS_REGULAR_PAGE_SIZE);
//         if (mem) mem[0] = 1;
//
//         getrusage(RUSAGE_SELF, &after);
//
//         long delta = after.ru_minflt - before.ru_minflt;
//
//         if (delta == 0) {
//             // extend no‑fault run
//             if (nofault_count == 0)
//                 nofault_start = i;
//             nofault_count++;
//         } else {
//             // flush no‑fault run before printing the fault
//             if (nofault_count > 0) {
//                 DOT_LOG(
//                     "No‑fault run: %lu DOT_KB (%lu pages) from page %lu to %lu",
//                     nofault_count * (OS_REGULAR_PAGE_SIZE / 1024),
//                     nofault_count,
//                     nofault_start,
//                     nofault_start + nofault_count - 1
//                 );
//                 nofault_count = 0;
//             }
//
//             DOT_LOG(
//                 "FAULT: %ld minor faults at page %lu (offset %M)\n",
//                 delta,
//                 i,
//                 i * OS_REGULAR_PAGE_SIZE
//             );
//         }
//     }
//
//     // flush trailing no‑fault run
//     if (nofault_count > 0) {
//         DOT_LOG(
//             "No‑fault run: %lu DOT_KB (%lu pages) from page %lu to %lu\n",
//             nofault_count * (OS_REGULAR_PAGE_SIZE / 1024),
//             nofault_count,
//             nofault_start,
//             nofault_start + nofault_count - 1
//         );
//     }
//     // print_hugepage_info(arena->base);
//     printf("PID = %d — press ENTER to continue...\n", getpid());
//     getchar();
//     arena_destroy(arena);
// }

DOT_TEST_SUITE(arena_tests)
{
    DOT_TestResults test = {0};
    DOT_MERGE_TEST_RESULTS(test, test_basic_allocation_fn());
    DOT_MERGE_TEST_RESULTS(test, test_alignment_fn());
    // jd: This causes an out of memory and thus the test cannot continue tests. Must think of a way of addressing this
    // DOT_MERGE_TEST_RESULTS(test, test_out_of_bounds_fn());
    DOT_MERGE_TEST_RESULTS(test, test_reset_fn());
    DOT_MERGE_TEST_RESULTS(test, test_large_pages_fn());
    DOT_MERGE_TEST_RESULTS(test, test_sparse_fn());
    DOT_MERGE_TEST_RESULTS(test, test_padding_behavior_fn());
    // test_page_fault_progression(); // This one is just informative
    return test;
}
