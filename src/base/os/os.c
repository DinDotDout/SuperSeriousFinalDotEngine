enum
{
    OS_STACKTRACE_MAX_FRAMES                = 256,
    OS_STACKTRACE_MAX_INLINED               = 32,
    OS_STACKTRACE_NAME_SIZE                 = 512,
    OS_STACKTRACE_FRAME_BACKING_TEXT_SIZE   = 8192,
};

typedef struct OS_StacktraceEntry
{
    String8 func;
    String8 file;
    u32     line;
}OS_StacktraceEntry;

// Inlined calls first, the last entry is the function the frame address belongs to
typedef struct OS_StacktraceFrame
{
    String8            binary_path;
    OS_StacktraceEntry entries[OS_STACKTRACE_MAX_INLINED];
    u32                entry_count;

    u8  backing_text[OS_STACKTRACE_FRAME_BACKING_TEXT_SIZE];
    i64 backing_text_used;
}OS_StacktraceFrame;

internal String8             os_stacktrace_frame_push_string8(OS_StacktraceFrame *frame, String8 string);
internal OS_StacktraceEntry *os_stacktrace_frame_push_entry(OS_StacktraceFrame *frame, String8 func, String8 file, u32 line);

////////////////////////////////////////////////////////////////
//
// Backends
//
#if DOT_OS_POSIX
#   include "base/os/os_posix.c"
#endif

#if DOT_OS_LINUX
#   include "base/os/os_linux.c"
#elif DOT_OS_MAC
#   include "base/os/os_mac.c"
#elif DOT_OS_WINDOWS
#   include "base/os/os_windows.c"
#endif

////////////////////////////////////////////////////////////////
//
// Setup

internal void
os_set_working_directory_to_project_root(void)
{
    TempArena temp = temp_arena_start(g_os->arena);

    u8      exe_path_memory[OS_PATH_MAX];
    String8 exe_path    = os_executable_path(exe_path_memory, sizeof(exe_path_memory));
    String8 exe_folder  = str8_chop_last_slash(exe_path);
    String8 root        = str8_chop_last_slash(exe_folder);
    if(root.size == 0){
        log_warning("Could not resolve the project root from the executable path");
    }else{
        String8 root_path = str8_copy(temp.arena, root);
        if(!os_working_directory_set(root_path)){
            log_warning("Could not change working directory to {}", fmt_str8(root_path));
        }
    }

    temp_arena_restore(temp);
}

internal void
os_init(void)
{
    g_os = os_ctx_create();
    if(DOT_ENABLED(DOT_CRASH_HANDLERS)){
        os_install_handlers();
    }
    if(DOT_ENABLED(DOT_WORKING_DIRECTORY_PROJECT_ROOT)){
        os_set_working_directory_to_project_root();
    }
}

////////////////////////////////////////////////////////////////
//
// Stacktrace

internal String8
os_stacktrace_frame_push_string8(OS_StacktraceFrame *frame, String8 string)
{
    i64 backing_text_left = OS_STACKTRACE_FRAME_BACKING_TEXT_SIZE - frame->backing_text_used;
    i64 size              = DOT_MIN(string.size, backing_text_left);
    String8 result = str8_make(frame->backing_text + frame->backing_text_used, cast(u64)size);
    MEMORY_COPY_NO_ALIAS(result.str, string.str, size);

    frame->backing_text_used += size;
    return(result);
}

internal OS_StacktraceEntry *
os_stacktrace_frame_push_entry(OS_StacktraceFrame *frame, String8 func, String8 file, u32 line)
{
    if(frame->entry_count >= OS_STACKTRACE_MAX_INLINED){
        return(NULL);
    }
    OS_StacktraceEntry *entry = &frame->entries[frame->entry_count];
    MEMORY_ZERO_STRUCT(entry);
    entry->func = func;
    entry->file = file;
    entry->line = line;
    frame->entry_count += 1;
    return(entry);
}

no_inline internal void
os_stacktrace_walk(u32 skip_frame_count, OS_StacktraceItemFn *item_fn)
{
    DOT_UNUSED(skip_frame_count, item_fn);
#if DOT_DEBUG
    void *frames[OS_STACKTRACE_MAX_FRAMES];
    u32 frame_count = os_stacktrace_capture(frames, OS_STACKTRACE_MAX_FRAMES);
    u32 first_frame = DOT_MIN(skip_frame_count, frame_count);

    OS_Symbolizer symbolizer = {0};
    os_symbolizer_begin(&symbolizer);

    OS_StacktraceFrame frame;
    u32 item_index = 0;
    for(u32 frame_index = first_frame; frame_index < frame_count; ++frame_index){
        u64 address = cast(u64)frames[frame_index];

        frame.binary_path       = str8();
        frame.entry_count       = 0;
        frame.backing_text_used = 0;

        os_symbolizer_resolve(&symbolizer, address, &frame);
        if(frame.entry_count == 0){
            os_stacktrace_frame_push_entry(&frame, str8(), str8(), 0);
        }
        String8 binary_name = str8_skip_last_slash(frame.binary_path);
        for EACH_INDEX(entry_index, frame.entry_count){
            OS_StacktraceEntry *entry = &frame.entries[entry_index];
            item_index += 1;
            OS_StacktraceItem item = {
                .index       = item_index,
                .address     = address,
                .binary_name = binary_name,
                .func        = entry->func,
                .file        = str8_skip_last_slash(entry->file),
                .line        = entry->line,
                .inlined     = cast(b8)(entry_index + 1 < frame.entry_count),
            };
            item_fn(&item);
        }
    }

    os_symbolizer_end(&symbolizer);
#endif // DOT_DEBUG
}

////////////////////////////////////////////////////////////////
//
// Files

internal b32
os_file_exists(String8 path)
{
    return(os_file_properties(path).exists);
}

internal b32
os_file_is_newer(String8 a, String8 b)
{
    OS_FileProperties props_a = os_file_properties(a);
    OS_FileProperties props_b = os_file_properties(b);
    if(!props_a.exists){
        return(false);
    }
    if(!props_b.exists){
        return(true);
    }
    return(props_a.modified_ns > props_b.modified_ns);
}

internal String8
os_read_entire_file(Arena *arena, String8 path)
{
    String8 result = {0};
    OS_File file = os_file_open(path, OS_FileAccessFlag_Read);
    if(!os_file_is_open(file)){
        return(result);
    }
    u64 size = os_file_size(file);
    if(size > 0){
        u8 *data = push_array(arena, u8, size + 1);
        String8 read = os_file_read_at(file, 0, data, size);
        if(read.size == cast(i64)size){
            result = read;
        }else{
            log_warning("Could not read file {}", fmt_str8(path));
        }
    }
    os_file_close(file);
    return(result);
}

internal b32
os_write_entire_file(String8 path, const void *data, u64 size)
{
    OS_File file = os_file_open(path, OS_FileAccessFlag_Write | OS_FileAccessFlag_Create | OS_FileAccessFlag_Truncate);
    if(!os_file_is_open(file)){
        return(false);
    }
    i64 written = os_file_write_at(file, 0, data, size);
    b32 result = written == cast(i64)size;
    if(!result){
        log_warning("Could not write file {}", fmt_str8(path));
    }
    os_file_close(file);
    return(result);
}

internal b32
os_file_copy(String8 src, String8 dst)
{
    u8      chunk[DOT_KB(64)];
    OS_File src_file = os_file_open(src, OS_FileAccessFlag_Read);
    OS_File dst_file = os_file_open(dst, OS_FileAccessFlag_Write | OS_FileAccessFlag_Create | OS_FileAccessFlag_Truncate);
    b32 res = os_file_is_open(src_file) && os_file_is_open(dst_file);

    u64 size   = res ? os_file_size(src_file) : 0;
    u64 offset = 0;
    while(res && offset < size){
        u64     chunk_size = DOT_MIN(size - offset, sizeof(chunk));
        String8 read       = os_file_read_at(src_file, offset, chunk, chunk_size);
        i64     written    = os_file_write_at(dst_file, offset, read.str, cast(u64)read.size);
        res     = read.size == cast(i64)chunk_size && written == read.size;
        offset += chunk_size;
    }

    if(!res){
        log_warning("Could not copy {} to {}", fmt_str8(src), fmt_str8(dst));
    }
    os_file_close(src_file);
    os_file_close(dst_file);
    return(res);
}

////////////////////////////////////////////////////////////////
//
// Time

internal u64
os_cpu_timer_read(void)
{
#if DOT_ARCH_X64 || DOT_ARCH_X86
    return(__rdtsc());
#elif DOT_ARCH_ARM64 && (DOT_COMPILER_CLANG || DOT_COMPILER_GCC)
    u64 result;
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(result));
    return(result);
#else
#   error "os_cpu_timer_read not implemented for this architecture"
#endif
}

internal u64
os_cpu_timer_estimate_freq(void)
{
    u64 wait_ns   = SEC_TO_NS(1) / 10;
    u64 cpu_start = os_cpu_timer_read();
    u64 os_start  = os_time_ns();
    u64 os_elapsed = 0;
    while(os_elapsed < wait_ns){
        os_elapsed = os_time_ns() - os_start;
    }
    u64 cpu_elapsed = os_cpu_timer_read() - cpu_start;
    return(cpu_elapsed * SEC_TO_NS(1) / os_elapsed);
}

////////////////////////////////////////////////////////////////
//
// Windowing

internal b32
os_window_system_is_native(OS_WindowSystemKind kind)
{
#if DOT_OS_WINDOWS
    return(kind == OS_WindowSystemKind_Win32);
#elif DOT_OS_LINUX
    return(kind == OS_WindowSystemKind_Xlib || kind == OS_WindowSystemKind_Wayland);
#else
    DOT_UNUSED(kind);
    return(false);
#endif
}

internal String8
os_window_system_name(OS_WindowSystemKind kind)
{
    switch(kind){
    case OS_WindowSystemKind_None:      return(str8("None"));
    case OS_WindowSystemKind_Win32:     return(str8("Win32"));
    case OS_WindowSystemKind_Xlib:      return(str8("Xlib"));
    case OS_WindowSystemKind_Wayland:   return(str8("Wayland"));
    case OS_WindowSystemKind_Count:     break;
    }
    return(str8("Unknown"));
}
