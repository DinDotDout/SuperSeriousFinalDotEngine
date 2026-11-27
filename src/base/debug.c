global DOT_LogLevelKind g_log_level = DOT_LogLevelKind_Log;

internal void
dot_set_log_level(DOT_LogLevelKind new_log_level)
{
    g_log_level = new_log_level;
}

internal inline String8
print_log_level_kind(DOT_LogLevelKind debug_kind){
    DOT_ASSERT(debug_kind < DOT_LogLevelKind_Count);
    String8 ret = dot_log_level_kind_str[debug_kind];
    return ret;
}

// --- Logging ---
// Maybe the logging system should just be tied to a frame arena / thread arena
enum { DOT_MAX_LOG_LEVEL_LENGTH = 2048 };

internal void
dot_print(const char *fmt, ...)
{
    local_persist thread_local char buf[DOT_MAX_LOG_LEVEL_LENGTH];
    va_list args;
    va_start(args, fmt);
    dot_vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    fputs(buf, stdout);
}

internal void
dot_print_debug_(DOT_LogLevelKind log_level, SourceLocation location, const char *fmt, ...)
{
    if(log_level < g_log_level) return;
    local_persist thread_local char buf[DOT_MAX_LOG_LEVEL_LENGTH] = {0};
    FILE* out = log_level == DOT_LogLevelKind_Log ? stdout : stderr;

    va_list args;
    va_start(args, fmt);
    dot_vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    String8 log_level_str = print_log_level_kind(log_level);
    fprintf(out, str_fmt": "str_fmt":%u -> %s\n", str_arg(log_level_str), str_arg(location.file), location.line, buf);
}

internal void
dot_debug_name_set(i64 capacity, char *ptr, String8 src)
{
    if(src.size >= capacity){
        DOT_WARNING("Truncating name: %S", src);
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
    DOT_LOG_LOCATION(location, "malloc %p %M", mem, size);
    return(mem);
}

internal void *
realloc_debug(void *ptr, u64 new_size, SourceLocation location)
{
    void *mem = realloc(ptr, new_size);
    DOT_LOG_LOCATION(location, "realloc %p -> %p %M", ptr, mem, new_size);
    return(mem);
}

internal void
free_debug(void *ptr, SourceLocation location)
{
    DOT_LOG_LOCATION(location, "free %p", ptr);
    free(ptr);
}
#endif
