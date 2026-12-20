#ifndef REFLECT_H
#define REFLECT_H

typedef struct RFL_Type RFL_Type;

typedef struct alignas(16) RFL_TagDef
{
    String8         name;
    RFL_Type       *args_type;
    SourceLocation  location;
}RFL_TagDef;

typedef struct RFL_Tag
{
    String8     name;
    String8     args;
    RFL_TagDef *def;
    void       *data;
}RFL_Tag;

typedef struct RFL_Field
{
    String8   name;
    String8   type_name;
    String8   type_arg;
    RFL_Tag  *tags;
    u32       tag_count;
    RFL_Type *type;
    u32       offset;
    u32       array_count;
    u32       pointer_depth;
}RFL_Field;

typedef struct RFL_EnumValue
{
    String8  name;
    i64      value;
    RFL_Tag *tags;
    u32      tag_count;
}RFL_EnumValue;

typedef u32 RFL_ResolveState;
enum
{
    RFL_ResolveState_None,
    RFL_ResolveState_InProgress,
    RFL_ResolveState_Done,
};

typedef u32 RFL_TypeKind;
enum
{
    RFL_TypeKind_Int,
    RFL_TypeKind_Uint,
    RFL_TypeKind_Float,
    RFL_TypeKind_Bool,
    RFL_TypeKind_Enum,
    RFL_TypeKind_Struct,
    RFL_TypeKind_Alias,
};

struct alignas(16) RFL_Type
{
    RFL_TypeKind      kind;
    u32               size;
    u32               align;
    String8           name;

    u32               field_count;
    RFL_Field        *fields;

    u32               value_count;
    RFL_EnumValue    *values;
    RFL_Type         *base;

    u32               tag_count;
    RFL_Tag          *tags;

    String8           body;
    SourceLocation    location;
    RFL_ResolveState  resolve_state;
    RFL_Type         *canonical;
};

typedef struct RFL_Any
{
    RFL_Type *type;
    void     *data;
}RFL_Any;

typedef struct alignas(16) RFL_ConstDef
{
    String8         name;
    i64             value;
    SourceLocation  location;
}RFL_ConstDef;

typedef struct RFL_Const
{
    RFL_Type     *owner;
    RFL_ConstDef *def;
    i64           value;
    b8            value_resolved;
}RFL_Const;

typedef struct RFL_Registry
{
    Arena *arena;
    HashMap(String8, RFL_Type*) types;
    HashMap(String8, RFL_Const) consts;
    HashMap(String8, RFL_TagDef*) tag_defs;
}RFL_Registry;

BASE_STATE(RFL_Registry, rfl_g_registry);

// Shared by every rfl_layout_diff of one pass, so each pointee type is compared once
typedef struct RFL_LayoutDiffCtx
{
    Arena *arena;
    HashMap(u64, b8) visited_pointee_types;
}RFL_LayoutDiffCtx;

typedef struct RFL_LayoutDiffPointee RFL_LayoutDiffPointee;
struct RFL_LayoutDiffPointee
{
    RFL_LayoutDiffPointee *next;
    String8                path;
    String8                type_name;
};

typedef struct RFL_LayoutDiff
{
    // The root's own memory (fields, structs held by value, fixed arrays) differs
    b8                     is_changed;

    // Reflected types behind a pointer that differ, or that have no reflection to compare
    RFL_LayoutDiffPointee *first_changed_pointee;
    RFL_LayoutDiffPointee *last_changed_pointee;

    RFL_LayoutDiffPointee *first_unchecked_pointee;
    RFL_LayoutDiffPointee *last_unchecked_pointee;
}RFL_LayoutDiff;

LINKER_SECTION_DECLARE(RFL_Type);
LINKER_SECTION_DECLARE(RFL_ConstDef);
LINKER_SECTION_DECLARE(RFL_TagDef);

////////////////////////////////
// Internals of the declaration macros below. Not meant to be used directly.

#define RFL_TYPE_MARKER(T) enum { T##_type_is_not_reflected_use_Reflect = 0 }
#define RFL_ENUM_MARKER(T) enum { T##_enum_is_not_reflected_use_Reflect = 0 }

#define RFL_DEFINE_TYPE(T, k, body_text, base_type) \
    LINKER_SECTION_ITEM(RFL_Type) rfl_g_type_##T = { \
        .kind  = (k), \
        .name  = str8_lit(#T), \
        .body  = str8_lit(body_text), \
        .size  = sizeof(T), \
        .align = AlignOf(T), \
        .base  = (base_type), \
        .location = SourceLocationLit(), \
    }

////////////////////////////////
// Declaring: reflected types, constants, tags and their argument types.

#define Reflect(T, ...) \
    typedef struct T __VA_ARGS__ T; \
    RFL_TYPE_MARKER(T); \
    RFL_DEFINE_TYPE(T, RFL_TypeKind_Struct, #__VA_ARGS__, 0)

#define ReflectEnum(size_type, T, ...) \
    typedef size_type T; \
    enum __VA_ARGS__; \
    RFL_ENUM_MARKER(T); \
    RFL_DEFINE_TYPE(T, RFL_TypeKind_Enum, #__VA_ARGS__, rfl_type_def(size_type))

#define ReflectAlias(T, base_T) \
    RFL_TYPE_MARKER(T); \
    RFL_DEFINE_TYPE(T, RFL_TypeKind_Alias, "", rfl_type_def(base_T))

#define ReflectExtern(T, ...) \
    RFL_TYPE_MARKER(T); \
    RFL_DEFINE_TYPE(T, RFL_TypeKind_Struct, #__VA_ARGS__, 0)

#define ReflectConst(c) \
    LINKER_SECTION_ITEM(RFL_ConstDef) rfl_g_const_##c = { \
        .name  = str8_lit(#c), \
        .value = cast(i64)(c), \
        .location = SourceLocationLit(), \
    }

#define ReflectTag(tag_name, ArgsT) \
    LINKER_SECTION_ITEM(RFL_TagDef) rfl_g_tag_##tag_name = { \
        .name      = str8_lit(#tag_name), \
        .args_type = rfl_type_def(ArgsT), \
        .location  = SourceLocationLit(), \
    }

#define rfl(name, ...)      rfl_##name(__VA_ARGS__)
#define rfl_range(min, max) StaticAssertStructBody((min) < (max), "rfl_range(" #min ", " #max "): min must be less than max")

////////////////////////////////
// Using reflection from code that names the type at compile time.
// rfl_type_def is the one usable in static initializers, for registries keyed by type (settings, UI views).

#define rfl_type_def(T)                 (&rfl_g_type_##T)
#define reflect_type(T)                 ((void)T##_type_is_not_reflected_use_Reflect, rfl_g_type_##T.canonical)
#define reflect_enum(T)                 ((void)T##_enum_is_not_reflected_use_Reflect, rfl_g_type_##T.canonical)
#define rfl_any(T, ptr)                 ((RFL_Any){ .type = reflect_type(T), .data = TYPE_CHECKED((T*)0, (ptr)) })
#define rfl_string8_from_enum(T, value) rfl__string8_from_enum(reflect_enum(T), cast(i64)(value))

////////////////////////////////
// Built-in tags.

Reflect(RFL_TagRange, {
    f64 min;
    f64 max;
});
ReflectTag(range, RFL_TagRange);

////////////////////////////////
// Generic reflection: walking values whose type is only known at runtime.
// For tools built on top of reflection (UIs, settings, serialization).

internal RFL_Type *rfl_type_lookup(String8 name);
internal RFL_Any   rfl_any_make(RFL_Type *type, void *data);
internal RFL_Any   rfl_any_field(RFL_Any v, RFL_Field *field, u32 index);
internal RFL_Tag  *rfl_tag_find(RFL_Tag *tags, u32 tag_count, String8 name);
// Copies src into dst when dst's type is another version of src's. Struct fields match by name
// and recurse; numbers (int, uint, float, bool, enum) convert between kinds and sizes; anything
// else copies when its kind and size are unchanged. Fields src doesn't have, or that can't
// convert, keep what dst holds. False when src can't convert to dst at all
internal b32       rfl_any_migrate(RFL_Any dst, RFL_Any src);
// Compares two versions of a type the way rfl_any_migrate pairs them. Memory behind a pointer is
// compared in full, every type reachable from it included. root_name starts the reported paths
internal RFL_LayoutDiffCtx rfl_layout_diff_begin(Arena *arena);
internal RFL_LayoutDiff    rfl_layout_diff(RFL_LayoutDiffCtx *ctx, RFL_Type *old_type, RFL_Type *new_type, String8 root_name);
internal String8   rfl__string8_from_enum(RFL_Type *type, i64 value);
internal String8   rfl_string8_from_any(Arena *arena, RFL_Any value);
internal b32       rfl_any_set_from_string8(RFL_Any value, String8 text);
internal i64       rfl_int_read(void *data, u32 size, b32 is_signed);
internal void      rfl_int_write(void *data, u32 size, i64 value);

////////////////////////////////
// Setup: run once at startup, before anything above is used at runtime.

internal void      rfl_init(Arena *arena);
// Registers this image's types into the existing registry, run again in every hot reloaded image
internal void      rfl_types_register(void);
// Undoes rfl_types_register: registering builds new maps and leaves the saved ones untouched
internal RFL_Registry rfl_registry_save(void);
internal void         rfl_registry_restore(RFL_Registry saved);

#endif // !REFLECT_H
