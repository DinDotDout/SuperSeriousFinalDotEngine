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
    b8        boot_only;

    SourceLocation location;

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
    Arena                                *arena;
    HashMap(String8, DOT_SettingScope)    setting_scopes;
    HashMap(DOT_SettingKey, DOT_Setting*) settings;
}DOT_Settings;

// Points at DOT_Engine.settings, every engine image registers its own setting variables into it
BASE_STATE(DOT_Settings, g_settings);

internal void dot_settings_reload(void);
BASE_STATE_HOOK(dot_settings_reload); // Hot reload entry point

LINKER_SECTION_DECLARE(DOT_Setting);

#define DOT_SETTING_(is_boot_only, T, scope, var, ...) \
    T var = __VA_ARGS__; \
    LINKER_SECTION_ITEM(DOT_Setting) dot_g_setting_##var = { \
        .scope_name   = str8_lit(scope), \
        .setting_name = str8_lit(#var), \
        .type_def     = rfl_type_def(T), \
        .data         = &(var), \
        .boot_only    = (is_boot_only), \
        .location     = SourceLocationLit(), \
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
    case HashMapOpKind_Equal: return(str8_equal(ka->scope_name, kb->scope_name) && str8_equal(ka->setting_name, kb->setting_name));
    }
    return(0);
}

#define dot_setting_key_hasheq HM_HASHEQ(DOT_SettingKey, dot__setting_key_hasheq)

internal void
dot_settings_register_all(Arena *arena)
{
    g_settings->arena = arena;
    hm_init(arena, &g_settings->setting_scopes, SETTINGS_SCOPE_BUCKETS_MAX, hm_hasheq_string8);
    hm_init(arena, &g_settings->settings, SETTINGS_BUCKETS_MAX, dot_setting_key_hasheq);
    for EACH_LINKER_SECTION_ITEM(DOT_Setting, setting_it){
        DOT_SettingKey key = { .scope_name = setting_it->scope_name, .setting_name = setting_it->setting_name };
        DOT_Setting **slot = hm_get_or_create(arena, &g_settings->settings, key);
        AssertAt(setting_it->location, !*slot,
                 "Setting [{}] {} registered twice, first at {}:{}",
                 fmt_str8(key.scope_name), fmt_str8(key.setting_name),
                 fmt_str8((*slot)->location.file),
                 fmt_uint((*slot)->location.line));
        *slot = setting_it;

        DOT_SettingScope *setting_scope = hm_get_or_create(arena, &g_settings->setting_scopes, setting_it->scope_name);
        setting_scope->scope_name = setting_it->scope_name;
        SLL_STACK_PUSH(setting_scope->first_setting, setting_it);
    }
}

// BASE_STATE_HOOK: registers this image's setting variables and copies the previous image's
// values into them
internal void
dot_settings_reload(void)
{
    if(!g_settings){
        return;
    }
    DOT_Settings previous_settings = *g_settings;
    dot_settings_register_all(previous_settings.arena);
    for EACH_LINKER_SECTION_ITEM(DOT_Setting, setting_it){ // (jd) Linker section of current DLL contains the new settings
        DOT_SettingKey key = { .scope_name = setting_it->scope_name, .setting_name = setting_it->setting_name };
        DOT_Setting **previous_slot = hm_get(&previous_settings.settings, key);
        if(!previous_slot){
            continue;
        }
        DOT_Setting *previous_setting = *previous_slot;
        RFL_Any value          = rfl_any_from_type(setting_it->type_def, setting_it->data);
        RFL_Any previous_value = rfl_any_from_type(previous_setting->type_def, previous_setting->data);
        b32 is_migrated = rfl_any_migrate(value, previous_value);
        if(!is_migrated){
            log_warning("Setting [{}] {} changed type from {} to {}, using its default",
                        fmt_str8(key.scope_name), fmt_str8(key.setting_name), fmt_str8(previous_setting->type_def->name), fmt_str8(setting_it->type_def->name));
        }
    }
}

internal DOT_Setting *
dot_setting_find(String8 scope_name, String8 setting_name)
{
    DOT_SettingKey key = { .scope_name = scope_name, .setting_name = setting_name };
    DOT_Setting **found = hm_get(&g_settings->settings, key);
    return(found ? *found : NULL);
}

internal void
dot_settings_print_all(Arena *arena)
{
    for EACH_LINKER_SECTION_ITEM(DOT_Setting, setting_it){
        TempArena temp = temp_arena_start(arena);
        String8 value = rfl_string8_from_any(temp.arena, rfl_any_from_type(setting_it->type_def, setting_it->data));
        log_info("Setting [{}] {} = {}", fmt_str8(setting_it->scope_name), fmt_str8(setting_it->setting_name), fmt_str8(value));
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
    String8 res = str8_trim_whitespace(str8_make(content.str + start, cast(u64)(end - start)));
    return(res);
}

internal void
dot_settings_config_apply_line(String8 path, u32 line_number, String8 line, String8 *scope)
{
    if(line.size == 0 || line.str[0] == '#' || line.str[0] == ';'){
        return;
    }
    if(line.str[0] == '['){
        if(line.str[line.size - 1] != ']'){
            log_warning("{}:{}: missing ']' in scope", fmt_str8(path), fmt_uint(line_number));
            return;
        }
        *scope = str8_trim_whitespace(str8_make(line.str + 1, cast(u64)line.size - 2));
        return;
    }

    i64 equal_at = -1;
    for(i64 i = 0; i < line.size; ++i){
        if(line.str[i] == '='){ equal_at = i; break; }
    }
    if(equal_at < 0){
        log_warning("{}:{}: expected 'name = value'", fmt_str8(path), fmt_uint(line_number));
        return;
    }
    String8 name  = str8_trim_whitespace(str8_make(line.str, cast(u64)equal_at));
    String8 value = str8_trim_whitespace(str8_make(line.str + equal_at + 1, cast(u64)(line.size - equal_at - 1)));

    DOT_Setting *setting = dot_setting_find(*scope, name);
    if(!setting){
        log_warning("{}:{}: unknown setting [{}] {}", fmt_str8(path), fmt_uint(line_number), fmt_str8(*scope), fmt_str8(name));
    }else if(!rfl_any_set_from_string8(rfl_any_from_type(setting->type_def, setting->data), value)){
        log_warning("{}:{}: invalid value '{}' for [{}] {}", fmt_str8(path), fmt_uint(line_number), fmt_str8(value), fmt_str8(*scope), fmt_str8(name));
    }
}

internal void
dot_settings_apply_config(Arena *arena, String8 path)
{
    if(!os_file_exists(path)){
        log_info("No config at {}, using defaults", fmt_str8(path));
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
