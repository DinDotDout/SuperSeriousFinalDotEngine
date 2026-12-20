internal String8
str8_make(u8 *s, u64 size)
{
    String8 str = {.str = s, .size = size};
    return str;
}

internal b32
char_is_whitespace(u8 c)
{
    return c == ' ' || cast(u8)(c - '\t') < 5;
}

internal b32
char_is_slash(u8 c)
{
  return (c == '/' || c == '\\');
}

internal b32
char_is_digit(u8 c)
{
    return c >= '0' && c <= '9';
}

internal b32
char_is_alpha(u8 c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

internal b32
char_is_alnum(u8 c)
{
    return char_is_alpha(c) || char_is_digit(c);
}

internal b32
char_is_hex_digit(u8 c)
{
    return char_is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

internal u8
char_to_lower(u8 c)
{
    return(cast(u8)(c | (cast(u8)(c - 'A') < 26) << 5));
}

internal b32
char_equal_no_case(u8 a, u8 b)
{
    return char_to_lower(a) == char_to_lower(b);
}

internal u32
char_hex_value(u8 c)
{
    if(char_is_digit(c)){ return cast(u32)(c - '0'); }
    if(c >= 'a' && c <= 'f'){ return cast(u32)(c - 'a' + 10); }
    if(c >= 'A' && c <= 'F'){ return cast(u32)(c - 'A' + 10); }
    return 0;
}

internal String8
str8_append_string8(Arena *arena, String8 a, String8 b)
{
    String8 new_str = {
        .size = a.size+b.size,
        .str = push_array_no_zero(arena, u8, new_str.size + 1)
    };
    MemoryCopy(new_str.str, a.str, a.size);
    MemoryCopy(new_str.str + a.size, b.str, b.size);
    new_str.str[new_str.size] = 0;
    return(new_str);
}

internal b32
str8_starts_with(String8 string, String8 tok)
{
    if(string.size < tok.size)
        return false;
    String8 new = str8_make(string.str, tok.size);
    return str8_equal(new, tok);
}

internal String8
str8_skip_last_slash(String8 string)
{
    if(string.size == 0){
        return string;
    }
    u8 *ptr = string.str + string.size - 1;
    for(;ptr >= string.str; ptr -= 1){
        if(char_is_slash(*ptr)){
            break;
        }
    }
    if(ptr >= string.str){
        ptr += 1;
        string.size = (u64)(string.str + string.size - ptr);
        string.str = ptr;
    }
    return string;
}

internal String8
str8_trim_whitespace(String8 string)
{
    while(string.size > 0 && char_is_whitespace(string.str[0])){
        string.str  += 1;
        string.size -= 1;
    }
    while(string.size > 0 && char_is_whitespace(string.str[string.size - 1])){
        string.size -= 1;
    }
    return(string);
}

internal String8
str8_prefix(String8 string, i64 size)
{
    string.size = DOT_CLAMP(size, 0, string.size);
    return(string);
}

internal String8
str8_skip(String8 string, i64 size)
{
    i64 skip_size = DOT_CLAMP(size, 0, string.size);
    string.str  += skip_size;
    string.size -= skip_size;
    return(string);
}

internal String8
str8_file_stem(String8 path)
{
    String8 name = str8_skip_last_slash(path);
    for(i64 c = 0; c < name.size; ++c){
        if(name.str[c] == '.'){
            name.size = c;
            break;
        }
    }
    return(name);
}

internal String8
str8_chop_last_slash(String8 string)
{
    if(string.size == 0){
        return string;
    }
    u8 *ptr = string.str + string.size - 1;
    for(;ptr >= string.str; --ptr){
        if(char_is_slash(*ptr)){
            break;
        }
    }
    if(ptr >= string.str){
        string.size = cast(u64)(ptr - string.str);
    }else{
        string.size = 0;
    }
    return(string);
}

internal String8
str8_strip_file_extension(String8 string)
{
    if(string.size <= 0){
        return string;
    }
    u8 *ptr = string.str + string.size - 1;
    for(;ptr >= string.str; --ptr){
        if(*ptr == '.'){
            break;
        }
    }
    if(ptr >= string.str){
        string.size = cast(u64)(ptr - string.str);
    }else{
        string.size = 0;
    }
    return(string);
}

internal String8
str8_file_extension(String8 string)
{
    if(string.size <= 0){
        return string;
    }
    u8 *ptr = string.str + string.size - 1;
    for(;ptr >= string.str; --ptr){
        if(*ptr == '.'){
            break;
        }
    }
    if(ptr >= string.str){
        u8 *end = string.str + string.size;
        string.str  = ++ptr;
        string.size = cast(u64)(end - string.str);
    }else{
        string.size = 0;
    }
    return(string);
}

internal String8
str8_copy(Arena *arena, String8 string)
{
  String8 str;
  str.size = string.size;
  str.str = push_array_no_zero(arena, u8, str.size + 1);
  if(string.size > 0){
      MemoryCopy(str.str, string.str, string.size);
  }
  str.str[str.size] = 0;
  return str;
}

internal b32
str8_equal(String8 a, String8 b)
{
    if(a.size == b.size){
        b32 result = MemoryEqual(a.str, b.str, a.size);
        return result;
    }
    return false;
}

internal i64
str8_find(String8 haystack, String8 needle)
{
    i64 result = -1;
    if(needle.size == 0 || haystack.size < needle.size){
        return(result);
    }
    for(i64 i = 0; i <= haystack.size - needle.size; ++i){
        String8 candidate = str8_make(haystack.str + i, cast(u64)needle.size);
        if(str8_equal(candidate, needle)){
            result = i;
            break;
        }
    }
    return(result);
}

internal i64
str8_find_last(String8 haystack, String8 needle)
{
    i64 result = -1;
    for(i64 i = haystack.size - needle.size; i >= 0; --i){
        String8 candidate = str8_make(haystack.str + i, cast(u64)needle.size);
        if(str8_equal(candidate, needle)){
            result = i;
            break;
        }
    }
    return(result);
}

internal b32
str8_find_substring(String8 haystack, String8 needle)
{
    if(needle.size == 0 || haystack.size < needle.size){
        return false;
    }

    for(i64 i = 0; i <= haystack.size - needle.size; ++i){
        if(haystack.str[i] == needle.str[0]){
            b32 match = true;

            for(i64 j = 1; j < needle.size; ++j){
                if(haystack.str[i + j] != needle.str[j]){
                    match = false;
                    break;
                }
            }

            if(match){
                return true;
            }
        }
    }

    return false;
}

internal b32
str8_contains(String8 haystack, String8 needle)
{
    if(needle.size == 0 || haystack.size < needle.size){
        return false;
    }
    b32 found = false;
    for(i64 i = 0; i <= haystack.size - needle.size; ++i){
        if(haystack.str[i] == needle.str[0]){

            b32 is_word = true;
            for(i64 j = 1; j < needle.size; ++j){
                if(haystack.str[j+i] != needle.str[j]){
                    is_word = false;
                    break;
                }
            }
            if(is_word){
                found = true;
                break;
            }
        }
    }
    return found;
}

internal b32
str8_array_contains(u64 size, String8 *arr, String8 b)
{
    b32 found = false;
    for(u64 i = 0; i < size; ++i){
        found = str8_equal(arr[i], b);
        if(found){
            break;
        }
    }
    return found;
}

internal String8
str8_from_cstring(char *c)
{
    String8 result = {.cstr = c, .size = strlen(c)};
    return result;
}

internal char *
cstr_from_string8(Arena *arena, String8 string)
{
    String8 copy = str8_copy(arena, string);
    return(copy.cstr);
}

internal const char**
cstr_array_from_string8_array(Arena *arena, u64 size, const String8 src[])
{
    const char **dst = push_array(arena, const char*, size);
    for(u64 i = 0; i < size; ++i){
        dst[i] = src[i].cstr;
    }
    return dst;
}

internal i64
str8_compare(String8 a, String8 b)
{
    for(u32 i = 0; i < DOT_MIN(a.size, b.size); ++i){
        u8 char_a = a.str[i];
        u8 char_b = b.str[i];
        if(char_a < char_b){
            return -1;
        }else if(char_a > char_b){
            return 1;
        }
    }
    return a.size == b.size ? 0 : (a.size > b.size ? 1 : -1);
}

internal u64
u64_hash_from_string8(String8 string, u64 seed)
{
    u64 result = seed != U64_MAX ? seed : 5381;
    for(i64 i = 0; i < string.size; ++i){
        result = ((result << 5) + result) + string.str[i];
    }
    return result;
}

internal u64
u64_from_string8(String8 string)
{
    u64 result = 0;
    for(i64 i = 0; i < string.size && char_is_digit(string.str[i]); ++i){
        result = result * 10 + cast(u64)(string.str[i] - '0');
    }
    return(result);
}

internal String8
str8_from_cstring_capped(void *cstr, void *cap)
{
    u8 *start = cast(u8 *)cstr;
    u8 *end   = cast(u8 *)cap;

    u64 cap_size = cast(u64)(end - start);

    // search for '\0' within the cap
    u8 *nul = cast(u8 *)memchr(start, 0, cap_size);

    u64 size = nul ? cast(u64)(nul - start) : cap_size;
    return (String8){.str = start, .size = size};
}

internal void
str8_list_push_node(Arena *arena, String8List *list, String8 string)
{
    String8Node *str8node = push_struct(arena, String8Node);
    str8node->str = string;
    SLL_QUEUE_PUSH(list->first, list->last, str8node);
    list->count += 1;
    list->total_size += string.size;
}

internal String8List
str8_split(Arena *arena, String8 string, u64 split_char_count, u8 *split_chars)
{
    String8List list = {0};
    u8 *substr = string.str;

    u8 *head = string.str;
    u8 *tail = (string.str+string.size);
    for(;head < tail; ++head){
        u8 curr = *head;
        b32 is_split = false;
        for(u64 j = 0; j < split_char_count; ++j){
            if(curr == split_chars[j]){
                is_split = true;
                break;
            }
        }
        if(is_split){
            String8 str = str8_make(substr, head - substr);
            str8_list_push_node(arena, &list, str);
            substr = head + 1;
        }
    }
    if(substr < tail){
        String8 str = str8_make(substr, head - substr);
        str8_list_push_node(arena, &list, str);
    }
    return list;
}

internal String8
str8_list_join(Arena *arena, String8List *list)
{
    String8 res = {0};
    res.size = list->total_size;
    res.str = push_array_no_zero(arena, u8, list->total_size);

    u64 pos = 0;
    for(String8Node *curr_node = list->first; curr_node; curr_node = curr_node->next){
        String8 curr_str = curr_node->str;
        MemoryCopy(res.str+pos, curr_str.str, curr_str.size);
        pos += curr_str.size;
    }
    return res;
}
