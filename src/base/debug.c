enum
{
    LOG_LINE_END_RESERVE     = 4,
    LOG_STACKTRACE_LINE_SIZE = 1024,
};

typedef i32 LOG_OutputKind;
enum
{
    LOG_OutputKind_Log,
    LOG_OutputKind_Report,
};

typedef struct LOG_Ctx
{
    b8 initialized;
    b8 stderr_has_color;

    LOG_SeverityKind min_severity;
}LOG_Ctx;

global LOG_Ctx          g_log_ctx;
global thread_local i32 t_log_nesting_depth;

global read_only String8 log_severity_names[] = {
    [LOG_SeverityKind_Debug]   = str8_lit("debug"),
    [LOG_SeverityKind_Info]    = str8_lit("info"),
    [LOG_SeverityKind_Warning] = str8_lit("warning"),
    [LOG_SeverityKind_Error]   = str8_lit("error"),
    [LOG_SeverityKind_Fatal]   = str8_lit("fatal"),
    [LOG_SeverityKind_Assert]  = str8_lit("assert"),
};
StaticAssert(LOG_SeverityKind_Count == ArrayCount(log_severity_names));

global read_only String8 log_severity_colors[] = {
    [LOG_SeverityKind_Debug]   = str8_lit("\x1b[90m"),
    [LOG_SeverityKind_Info]    = str8_lit("\x1b[36m"),
    [LOG_SeverityKind_Warning] = str8_lit("\x1b[33m"),
    [LOG_SeverityKind_Error]   = str8_lit("\x1b[31m"),
    [LOG_SeverityKind_Fatal]   = str8_lit("\x1b[1;31m"),
    [LOG_SeverityKind_Assert]  = str8_lit("\x1b[35m"),
};
StaticAssert(LOG_SeverityKind_Count == ArrayCount(log_severity_colors));

////////////////////////////////////////////////////////////////
/// LOG

internal void
log_init(void)
{
    g_log_ctx.stderr_has_color = cast(b8)os_stderr_color_enable();
    g_log_ctx.initialized      = true;
}

internal void
log_set_min_severity(LOG_SeverityKind min_severity)
{
    g_log_ctx.min_severity = min_severity;
}

internal void
log_emit(LOG_OutputKind output_kind, String8 text)
{
    FILE *stream = output_kind == LOG_OutputKind_Report ? stdout : stderr;
    fwrite(text.str, 1, text.size, stream);
}

internal void
log_line_format(FMT_Buffer *buffer, LOG_SeverityKind severity, SourceLocation location, String8 condition, char *fmt, FMT_Args args)
{
    String8 color_reset    = str8("\x1b[0m");
    String8 separator      = str8(": ");
    String8 truncated_mark = str8("...");

    i64 full_capacity = buffer->capacity;
    buffer->capacity  = DOT_MAX(full_capacity - LOG_LINE_END_RESERVE, 0);

    fmt_to_buffer(buffer, "{}:{}: ", fmt_str8(location.file), fmt_uint(location.line));
    b32 term_has_color = g_log_ctx.stderr_has_color;
    if(term_has_color){
        fmt_buffer_write_string8(buffer, log_severity_colors[severity]);
    }
    fmt_buffer_write_string8(buffer, log_severity_names[severity]);
    if(term_has_color){
        fmt_buffer_write_string8(buffer, color_reset);
    }
    fmt_buffer_write_string8(buffer, separator);
    if(condition.size > 0){
        fmt_to_buffer(buffer, "({}) ", fmt_str8(condition));
    }
    fmt_buffer_format(buffer, fmt, args);

    buffer->capacity = full_capacity;
    if(fmt_buffer_truncated(*buffer)){
        fmt_buffer_write_string8(buffer, truncated_mark);
    }
    fmt_buffer_write_char(buffer, '\n');
}

internal void
log_write_args(LOG_SeverityKind severity, SourceLocation location, String8 condition, char *fmt, FMT_Args args)
{
    b32 always_written = severity == LOG_SeverityKind_Fatal || severity == LOG_SeverityKind_Assert;
    if(!always_written && severity < g_log_ctx.min_severity){
        return;
    }
    if(!g_log_ctx.initialized){
        log_init();
    }
    t_log_nesting_depth += 1;

    u8 stack_memory[FMT_STACK_BUFFER_SIZE];
    FMT_Buffer buffer = fmt_buffer_from_memory(stack_memory, sizeof(stack_memory));
    log_line_format(&buffer, severity, location, condition, fmt, args);

    Scratch scratch     = {0};
    b32 use_scratch = fmt_buffer_truncated(buffer)
        && severity != LOG_SeverityKind_Fatal
        && t_log_nesting_depth == 1;

    if(use_scratch){
        scratch = scratch_begin(0,0);
        u8 *scratch_memory = push_array_no_zero(scratch.arena, u8, buffer.needed_size);
        buffer = fmt_buffer_from_memory(scratch_memory, buffer.needed_size);
        log_line_format(&buffer, severity, location, condition, fmt, args);
    }

    String8 line = str8_from_fmt_buffer(buffer);
    log_emit(LOG_OutputKind_Log, line);

    if(use_scratch){
        scratch_end(scratch);
    }
    t_log_nesting_depth -= 1;
}

internal void
log_report_args(char *fmt, FMT_Args args)
{
    Scratch scratch = scratch_begin(0, 0);
    String8 text    = str8_fmt_args(scratch.arena, fmt, args);
    log_emit(LOG_OutputKind_Report, text);
    scratch_end(scratch);
}

internal void
log__stacktrace_item(OS_StacktraceItem *item)
{
    if(item->index == 1){
        String8 header = str8("Callstack:\n");
        log_emit(LOG_OutputKind_Log, header);
    }

    String8    inlined_str = item->inlined ? str8(" (inlined)") : str8();
    u8         memory[LOG_STACKTRACE_LINE_SIZE];
    FMT_Buffer buffer = fmt_buffer_from_memory(memory, sizeof(memory));

    if(item->file.size == 0){
        item->file = str8("No Location");
    }
    fmt_to_buffer(&buffer, "{>3}. [0x{0>16x}] {}, {} {}:{}{}\n",
        fmt_uint(item->index),
        fmt_uint(item->address),
        fmt_str8(item->binary_name),
        fmt_str8(item->func),
        fmt_str8(item->file),
        fmt_uint(item->line),
        fmt_str8(inlined_str));

    String8 line = str8_from_fmt_buffer(buffer);
    log_emit(LOG_OutputKind_Log, line);
}

////////////////////////////////////////////////////////////////
/// DEBUG NAMES

internal void
dot_debug_name_set(i64 capacity, char *ptr, String8 src)
{
    if(src.size >= capacity){
        log_warning("Truncating name: {}", fmt_str8(src));
        src.str  += src.size - (capacity - 1);
        src.size  = capacity - 1;
    }
    if(src.size > 0){
        MEMORY_COPY(ptr, src.str, src.size);
    }
    ptr[src.size] = 0;
}

#if DOT_DEBUG_ALLOCATORS

internal void *
malloc_debug(u64 size, SourceLocation location)
{
    void *mem = malloc(size);
    log_info_at(location, "malloc {} {}", fmt_ptr(mem), fmt_mem_size(size));
    return(mem);
}

internal void *
realloc_debug(void *ptr, u64 new_size, SourceLocation location)
{
    void *mem = realloc(ptr, new_size);
    log_info_at(location, "realloc {} -> {} {}", fmt_ptr(ptr), fmt_ptr(mem), fmt_mem_size(new_size));
    return(mem);
}

internal void
free_debug(void *ptr, SourceLocation location)
{
    log_info_at(location, "free {}", fmt_ptr(ptr));
    free(ptr);
}
#endif
