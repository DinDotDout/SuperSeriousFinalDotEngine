#ifndef SETTING_H
#define SETTING_H
//
// (jd) NOTE: This isn't really a limit but performance will degrade and become a linear search if load
// factor is high enough
enum{ SETTINGS_SCOPE_BUCKETS_MAX = 32 };
enum{ SETTINGS_BUCKETS_MAX = 64 };

typedef struct DOT_Setting DOT_Setting;
struct alignas(16) DOT_Setting
{
    String8 scope_name;
    String8 setting_name;

    RFL_Type *type_def;
    void     *data;
    b32       boot;

    SourceLocationField(location)

    DOT_Setting *next;
};

typedef struct DOT_SettingScope
{
    String8      scope_name;
    DOT_Setting *first_setting;
}DOT_SettingScope;

typedef struct DOT_SettingKey
{
    String8 scope_name;
    String8 setting_name;
}DOT_SettingKey;

typedef struct DOT_Settings
{
    HashMap(String8, DOT_SettingScope)    setting_scopes;
    HashMap(DOT_SettingKey, DOT_Setting*) settings;
}DOT_Settings;

global DOT_Settings g_settings = {0};

LINKER_SECTION_DECLARE(DOT_Setting);

#define DOT_SETTING_(is_boot, T, scope, var, ...) \
    T var = __VA_ARGS__; \
    LINKER_SECTION_ITEM(DOT_Setting) dot_g_setting_##var = { \
        .scope_name   = str8_lit(scope), \
        .setting_name = str8_lit(#var), \
        .type_def     = rfl_type_def(T), \
        .data         = &(var), \
        .boot         = (is_boot), \
        SourceLocationInit(location) \
    }

#define DOT_SETTING(T, scope, var, ...)      DOT_SETTING_(false, T, scope, var, __VA_ARGS__)
#define DOT_BOOT_SETTING(T, scope, var, ...) DOT_SETTING_(true,  T, scope, var, __VA_ARGS__)

internal u64
dot__setting_key_hasheq(HashMapOpKind op, void *a, void *b, u64 key_size)
{
    DOT_UNUSED(key_size);
    DOT_SettingKey *ka = cast(DOT_SettingKey*) a;
    DOT_SettingKey *kb = cast(DOT_SettingKey*) b;
    switch(op){
    case HashMapOpKind_Hash:  return(hash_xxh3_u64_seed(ka->setting_name.str, cast(u64)ka->setting_name.size, hash_xxh3_u64(ka->scope_name.str, cast(u64)ka->scope_name.size)));
    case HashMapOpKind_Equal: return(string8_equal(ka->scope_name, kb->scope_name) && string8_equal(ka->setting_name, kb->setting_name));
    }
    return(0);
}

#define dot_setting_key_hasheq HM_HASHEQ(DOT_SettingKey, dot__setting_key_hasheq)

internal void
dot_settings_register_all(Arena *arena)
{
    hm_init(arena, &g_settings.setting_scopes, SETTINGS_SCOPE_BUCKETS_MAX, hm_hasheq_string8);
    hm_init(arena, &g_settings.settings, SETTINGS_BUCKETS_MAX, dot_setting_key_hasheq);
    for EACH_LINKER_SECTION_ITEM(DOT_Setting, setting_it){
        DOT_SettingKey key = { .scope_name = setting_it->scope_name, .setting_name = setting_it->setting_name };
        DOT_Setting **slot = hm_get_or_create(arena, &g_settings.settings, key);
        DOT_ASSERT_LOCATION(!*slot, SourceLocationGet(setting_it->location), "Setting [%S] %S registered twice, first at %S:%u", key.scope_name, key.setting_name, SourceLocationGet((*slot)->location).file, SourceLocationGet((*slot)->location).line);
        *slot = setting_it;

        DOT_SettingScope *setting_scope = hm_get_or_create(arena, &g_settings.setting_scopes, setting_it->scope_name);
        setting_scope->scope_name = setting_it->scope_name;
        SLL_STACK_PUSH(setting_scope->first_setting, setting_it);
    }
}

internal DOT_Setting *
dot_setting_find(String8 scope_name, String8 setting_name)
{
    DOT_SettingKey key = { .scope_name = scope_name, .setting_name = setting_name };
    DOT_Setting **found = hm_get(&g_settings.settings, key);
    return(found ? *found : NULL);
}

internal void
dot_settings_print_all(Arena *arena)
{
    for EACH_LINKER_SECTION_ITEM(DOT_Setting, setting_it){
        TempArena temp = temp_arena_start(arena);
        String8 value = rfl_string8_from_any(temp.arena, rfl_any_from_type(setting_it->type_def, setting_it->data));
        DOT_LOG("Setting [%S] %S = %S", setting_it->scope_name, setting_it->setting_name, value);
        temp_arena_restore(temp);
    }
}

////////////////////////////////////////////////////////////////
/// DOT_SETTINGS_CONFIG

internal String8
dot_settings_config_next_line(String8 content, i64 *cursor)
{
    i64 start = *cursor;
    i64 end   = start;
    while(end < content.size && content.str[end] != '\n'){
        end += 1;
    }
    *cursor = end + 1;
    return(string8_trim_whitespace(string8(content.str + start, cast(u64)(end - start))));
}

internal void
dot_settings_config_apply_line(String8 path, u32 line_number, String8 line, String8 *scope)
{
    if(line.size == 0 || line.str[0] == '#' || line.str[0] == ';'){
        return;
    }
    if(line.str[0] == '['){
        if(line.str[line.size - 1] != ']'){
            DOT_WARNING("%S:%u: missing ']' in scope", path, line_number);
            return;
        }
        *scope = string8_trim_whitespace(string8(line.str + 1, cast(u64)line.size - 2));
        return;
    }

    i64 equal_at = -1;
    for(i64 i = 0; i < line.size; ++i){
        if(line.str[i] == '='){ equal_at = i; break; }
    }
    if(equal_at < 0){
        DOT_WARNING("%S:%u: expected 'name = value'", path, line_number);
        return;
    }
    String8 name  = string8_trim_whitespace(string8(line.str, cast(u64)equal_at));
    String8 value = string8_trim_whitespace(string8(line.str + equal_at + 1, cast(u64)(line.size - equal_at - 1)));

    DOT_Setting *setting = dot_setting_find(*scope, name);
    if(!setting){
        DOT_WARNING("%S:%u: unknown setting [%S] %S", path, line_number, *scope, name);
    }else if(!rfl_any_set_from_string8(rfl_any_from_type(setting->type_def, setting->data), value)){
        DOT_WARNING("%S:%u: invalid value '%S' for [%S] %S", path, line_number, value, *scope, name);
    }
}

internal void
dot_settings_apply_config(Arena *arena, String8 path)
{
    if(!os_file_exists(path)){
        DOT_LOG("No config at %S, using defaults", path);
        return;
    }
    String8 content = os_read_entire_file(arena, path);
    String8 scope   = {0};
    u32 line_number = 0;
    for(i64 cursor = 0; cursor <= content.size;){
        String8 line = dot_settings_config_next_line(content, &cursor);
        line_number += 1;
        dot_settings_config_apply_line(path, line_number, line, &scope);
    }
}

#endif // !SETTING_H
