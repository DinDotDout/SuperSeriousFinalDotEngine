#ifndef FMT_H
#define FMT_H

////////////////////////////////////////////////////////////////
/// LEGEND
//
// Placeholder   {[fill]align}{width}{.precision}{radix}
//   {}          next argument, default formatting
//   {{ and }}   literal '{' and '}'
//   align       '<' left, '>' right, '^' center. Default: numbers and pointers right, the rest left
//   fill        any char right before align, default ' '. {*^9} {0>8}
//   width       minimum width in bytes, only pads, never cuts
//   .precision  float: digits after the point (none given: %g style, FMT_FLOAT_DEFAULT_PRECISION significant digits)
//               mem_size: digits after the point (default 2)
//               str8 / cstr: max bytes printed
//               ignored by the rest
//   radix       x lower hex, X upper hex, b binary, o octal. int, uint and char only
//
// Arguments
//   fmt_int(x)                any signed int, hex/binary of negatives keeps the source width: (i8)-1 -> ff
//   fmt_uint(x)               any unsigned int
//   fmt_float(x)              f32 / f64
//   fmt_str8(x)               String8
//   fmt_cstr(x)               char *, NULL prints (null)
//   fmt_char(x)               one char, with a radix prints its code
//   fmt_bool(x)               true / false
//   fmt_ptr(x)                0x + 16 hex digits
//   fmt_mem_size(x)           byte count as B / KiB / MiB / GiB / TiB / PiB
//   fmt_f32x2 fmt_f32x3       math types as (x, y, ...). Precision and radix go to every element,
//   fmt_f32x4 fmt_quat        width and align pad the whole value
//   fmt_i32x2 fmt_i32x3
//   fmt_u32x2 fmt_u32x3
//   fmt_f32x4x4               rows on one line: ((m00, m01, m02, m03), (m10, ...), ...)
//   fmt_custom(T, fn, value)  any other type, see Adding below
//
// Examples
//   "{} meshes in {.2} ms"    fmt_uint(12), fmt_float(3.14159)       12 meshes in 3.14 ms
//   "[{>6}] [{<6}] [{*^7}]"   fmt_int(42), fmt_cstr("ab"), fmt_cstr("mid")   [    42] [ab    ] [**mid**]
//   "{0>8x} {b} {X}"          fmt_uint(0xBEEF), fmt_uint(5), fmt_int(255)    0000beef 101 FF
//   "{} / {.1}"               fmt_mem_size(1536), fmt_mem_size(3ull << 30)   1.50 KiB / 3.0 GiB
//   "{.3}"                    fmt_str8(str8("albedo"))               alb
//   "pos {.2}"                fmt_f32x3(position)                    pos (1.00, 2.50, -3.25)
//
// Errors written into the output
//   {MISSING}          more placeholders than arguments
//   {EXTRA ARGS}       more arguments than placeholders
//   {BAD PLACEHOLDER}  spec could not be parsed, its argument is skipped
//   {BAD SPEC}         radix on a float, string or bool (debug builds only)
//   {BAD ARG}          unknown argument kind
//
// Log colors, only when stderr is a terminal
//   debug    grey      \x1b[90m
//   info     cyan      \x1b[36m
//   warning  yellow    \x1b[33m
//   error    red       \x1b[31m
//   fatal    bold red  \x1b[1;31m
//   assert   magenta   \x1b[35m
//
// Adding
//   a type     write a FMT_ProcedureCustom and wrap it once:
//                  internal void fmt__aabb(FMT_Buffer *buffer, void *value, FMT_Spec spec);
//                  #define fmt_aabb(...) fmt_custom(AABB, fmt__aabb, __VA_ARGS__)
//              the fn gets the spec: clear width/align and pass it to fmt_render_arg for each component
//              so {.3} reaches them and the outer width pads the whole value (fmt_arg_tuple does this
//              for "(a, b, ...)" lists, see the MATH section). Must be pure, it can run twice
//   a kind     FMT_ArgKind value + fmt_ constructor + case in fmt_render_arg + fmt_default_align_from_kind
//   a radix    FMT_Radix value + fmt_radix_from_char + fmt_u64_radix
//   a color    log_severity_colors in debug.c

#ifndef FMT_FLOAT_DEFAULT_PRECISION
#   define FMT_FLOAT_DEFAULT_PRECISION 6
#endif

typedef u8 FMT_ArgKind;
enum
{
    FMT_ArgKind_None,
    FMT_ArgKind_Int,
    FMT_ArgKind_UInt,
    FMT_ArgKind_Float,
    FMT_ArgKind_Str8,
    FMT_ArgKind_CStr,
    FMT_ArgKind_Char,
    FMT_ArgKind_Bool,
    FMT_ArgKind_Ptr,
    FMT_ArgKind_MemSize,
    FMT_ArgKind_F32x2,
    FMT_ArgKind_F32x3,
    FMT_ArgKind_F32x4,
    FMT_ArgKind_F32x4x4,
    FMT_ArgKind_I32x2,
    FMT_ArgKind_I32x3,
    FMT_ArgKind_U32x2,
    FMT_ArgKind_U32x3,
    FMT_ArgKind_Custom,
};

typedef u8 FMT_AlignKind;
enum
{
    FMT_AlignKind_Default,
    FMT_AlignKind_Left,
    FMT_AlignKind_Right,
    FMT_AlignKind_Center,
};

typedef u8 FMT_Radix;
enum
{
    FMT_RadixKind_Decimal,
    FMT_RadixKind_HexLower,
    FMT_RadixKind_HexUpper,
    FMT_RadixKind_Binary,
    FMT_RadixKind_Octal,
};

typedef struct FMT_Buffer
{
    u8 *data;
    i64 size;
    i64 capacity;
    i64 needed_size;
}FMT_Buffer;

typedef struct FMT_Spec
{
    u16 width;
    i16 precision;

    FMT_AlignKind align;
    u8           fill;

    FMT_Radix radix;
}FMT_Spec;

typedef void FMT_ProcedureCustom(FMT_Buffer *buffer, void *value, FMT_Spec spec);

typedef struct FMT_Custom
{
    void                *value;
    FMT_ProcedureCustom *fn;
}FMT_Custom;

typedef struct FMT_Arg
{
    FMT_ArgKind kind;
    u8          source_size;
    union{
        const char *cstr;
        String8  str8;

        i64      int_value;
        u64      uint_value;
        f64      float_value;

        f32x2    f32x2_value;
        f32x3    f32x3_value;
        f32x4    f32x4_value;
        f32x4x4 *f32x4x4_ptr;

        i32x2    i32x2_value;
        i32x3    i32x3_value;

        u32x2    u32x2_value;
        u32x3    u32x3_value;

        const void  *ptr;

        FMT_Custom  custom;
    };
}FMT_Arg;
StaticAssert(sizeof(void*) != 8 || sizeof(FMT_Arg) == 24);

struct FMT_Args
{
    FMT_Arg *items;
    i64      count;
};

////////////////////////////////////////////////////////////////
/// ARGS

#define fmt_int(x)      ((FMT_Arg){ .kind = FMT_ArgKind_Int,     .source_size = sizeof(x), .int_value   = (x) })
#define fmt_uint(x)     ((FMT_Arg){ .kind = FMT_ArgKind_UInt,    .source_size = sizeof(x), .uint_value  = (x) })
#define fmt_float(x)    ((FMT_Arg){ .kind = FMT_ArgKind_Float,   .source_size = sizeof(x), .float_value = (x) })
#define fmt_str8(x)     ((FMT_Arg){ .kind = FMT_ArgKind_Str8,    .str8 = (x) })
#define fmt_cstr(x)     ((FMT_Arg){ .kind = FMT_ArgKind_CStr,    .cstr = (x) })
#define fmt_char(x)     ((FMT_Arg){ .kind = FMT_ArgKind_Char,    .uint_value = cast(u8)(x) })
#define fmt_bool(x)     ((FMT_Arg){ .kind = FMT_ArgKind_Bool,    .uint_value = (x) ? 1u : 0u })
#define fmt_ptr(x)      ((FMT_Arg){ .kind = FMT_ArgKind_Ptr,     .ptr = (x) })
#define fmt_mem_size(x) ((FMT_Arg){ .kind = FMT_ArgKind_MemSize, .uint_value = (x) })

#define fmt_f32x2(...)      ((FMT_Arg){ .kind = FMT_ArgKind_F32x2,   .f32x2_value = (__VA_ARGS__) })
#define fmt_f32x3(...)      ((FMT_Arg){ .kind = FMT_ArgKind_F32x3,   .f32x3_value = (__VA_ARGS__) })
#define fmt_f32x4(...)      ((FMT_Arg){ .kind = FMT_ArgKind_F32x4,   .f32x4_value = (__VA_ARGS__) })
#define fmt_quat(...)       ((FMT_Arg){ .kind = FMT_ArgKind_F32x4,   .f32x4_value = (__VA_ARGS__) })
#define fmt_i32x2(...)      ((FMT_Arg){ .kind = FMT_ArgKind_I32x2,   .i32x2_value = (__VA_ARGS__) })
#define fmt_i32x3(...)      ((FMT_Arg){ .kind = FMT_ArgKind_I32x3,   .i32x3_value = (__VA_ARGS__) })
#define fmt_u32x2(...)      ((FMT_Arg){ .kind = FMT_ArgKind_U32x2,   .u32x2_value = (__VA_ARGS__) })
#define fmt_u32x3(...)      ((FMT_Arg){ .kind = FMT_ArgKind_U32x3,   .u32x3_value = (__VA_ARGS__) })
#define fmt_f32x4x4(...)    ((FMT_Arg){ .kind = FMT_ArgKind_F32x4x4, .f32x4x4_ptr = (f32x4x4[1]){ (__VA_ARGS__) } })

#define fmt_custom(T, custom_fn, ...) ( \
    (FMT_Arg){ \
        .kind = FMT_ArgKind_Custom, \
        .custom = { \
            .value = (T[1]){ (__VA_ARGS__) },\
            .fn = (custom_fn), \
        } \
    } )

// {0} adds an empty argument first so that we can still use 
#define FMT_ARGS(...) ((FMT_Args){ \
    .items = (FMT_Arg[]){ {0}, __VA_ARGS__ } + 1, \
    .count = CountOfArgs(FMT_Arg, {0}, __VA_ARGS__) - 1 })

#define fmt_to_buffer(buffer, fmt, ...)  fmt_buffer_format((buffer), (fmt), FMT_ARGS(__VA_ARGS__))
#define fmt_measure(fmt, ...)            fmt_measure_args((fmt), FMT_ARGS(__VA_ARGS__))
#define str8_fmt(arena, fmt, ...)     str8_fmt_args((arena), (fmt), FMT_ARGS(__VA_ARGS__))

////////////////////////////////////////////////////////////////
/// BUFFER

internal FMT_Buffer    fmt_buffer_from_memory(void *memory, i64 capacity);
internal void          fmt_buffer_write(FMT_Buffer *buffer, const void *src, i64 size);
internal void          fmt_buffer_fill(FMT_Buffer *buffer, u8 c, i64 count);
internal void          fmt_buffer_write_char(FMT_Buffer *buffer, u8 c);
internal void          fmt_buffer_write_cstr(FMT_Buffer *buffer, char *cstr);
internal void          fmt_buffer_write_string8(FMT_Buffer *buffer, String8 string);
internal b32           fmt_buffer_truncated(FMT_Buffer buffer);
internal String8       str8_from_fmt_buffer(FMT_Buffer buffer);

////////////////////////////////////////////////////////////////
/// FORMAT

internal void    fmt_render_arg(FMT_Buffer *buffer, FMT_Arg arg, FMT_Spec spec);
internal void    fmt_buffer_format(FMT_Buffer *buffer, char *fmt, FMT_Args args);
internal i64     fmt_measure_args(char *fmt, FMT_Args args);
internal String8 str8_fmt_args(Arena *arena, char *fmt, FMT_Args args);

#endif // !FMT_H
