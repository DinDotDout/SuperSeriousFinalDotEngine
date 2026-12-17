enum
{
    FMT_STACK_BUFFER_SIZE = 1024,
};

////////////////////////////////////////////////////////////////
/// STB MIRROR DEFINES
// Maybe we should eventually just take out the functions we need from stb to here
// instead of having to mirror this partially

// STBSP__SPECIAL in stb_sprintf.h: decimal_pos stbsp__real_to_str returns for Inf/NaN
#define FMT_FLOAT_SPECIAL_DECIMAL_POS       0x7000
// Must match the 0x80000000 bit stbsp__real_to_str reads from frac_digits: when set, round to significant digits instead of digits after the point
#define FMT_FLOAT_SIGNIFICANT_DIGITS_FLAG   0x80000000u

////////////////////////////////////////////////////////////////
/// BUFFER

internal FMT_Buffer
fmt_buffer_from_memory(void *memory, i64 capacity)
{
    FMT_Buffer result = { .data = cast(u8*)memory, .capacity = capacity };
    return(result);
}

internal void
fmt_buffer_write(FMT_Buffer *buffer, const void *src, i64 size)
{
    buffer->needed_size += size;
    i64 room      = buffer->capacity - buffer->size;
    i64 copy_size = DOT_MIN(size, room);
    if(copy_size > 0){
        MemoryCopyNoAlias(buffer->data + buffer->size, src, copy_size);
        buffer->size += copy_size;
    }
}

internal void
fmt_buffer_fill(FMT_Buffer *buffer, u8 c, i64 count)
{
    buffer->needed_size += count;
    i64 room       = buffer->capacity - buffer->size;
    i64 fill_count = DOT_MIN(count, room);
    if(fill_count > 0){
        memset(buffer->data + buffer->size, c, fill_count);
        buffer->size += fill_count;
    }
}

internal void
fmt_buffer_write_char(FMT_Buffer *buffer, u8 c)
{
    fmt_buffer_write(buffer, &c, 1);
}

internal void
fmt_buffer_write_cstr(FMT_Buffer *buffer, char *cstr)
{
    i64 size = cast(i64)strlen(cstr);
    fmt_buffer_write(buffer, cstr, size);
}

internal void
fmt_buffer_write_string8(FMT_Buffer *buffer, String8 string)
{
    fmt_buffer_write(buffer, string.str, string.size);
}

internal b32
fmt_buffer_truncated(FMT_Buffer buffer)
{
    return(buffer.needed_size > buffer.size);
}

internal String8
str8_from_fmt_buffer(FMT_Buffer buffer)
{
    String8 result = str8_make(buffer.data, buffer.size);
    return(result);
}

////////////////////////////////////////////////////////////////
/// MATH

internal void
fmt_arg_tuple(FMT_Buffer *buffer, FMT_Arg *args, i64 count, FMT_Spec spec)
{
    String8  separator    = str8(", ");
    FMT_Spec element_spec = spec;
    element_spec.width = 0;
    element_spec.align = FMT_AlignKind_Default;
    fmt_buffer_write_char(buffer, '(');
    for(i64 i = 0; i < count; ++i){
        if(i > 0){
            fmt_buffer_write_string8(buffer, separator);
        }
        fmt_render_arg(buffer, args[i], element_spec);
    }
    fmt_buffer_write_char(buffer, ')');
}

internal void
fmt_render_f32x2(FMT_Buffer *buffer, f32x2 v, FMT_Spec spec)
{
    FMT_Arg args[] = { fmt_float(v.x), fmt_float(v.y) };
    fmt_arg_tuple(buffer, args, CountOfArray(args), spec);
}

internal void
fmt_render_f32x3(FMT_Buffer *buffer, f32x3 v, FMT_Spec spec)
{
    FMT_Arg args[] = { fmt_float(v.x), fmt_float(v.y), fmt_float(v.z) };
    fmt_arg_tuple(buffer, args, CountOfArray(args), spec);
}

internal void
fmt_render_f32x4(FMT_Buffer *buffer, f32x4 v, FMT_Spec spec)
{
    FMT_Arg args[] = { fmt_float(v.x), fmt_float(v.y), fmt_float(v.z), fmt_float(v.w) };
    fmt_arg_tuple(buffer, args, CountOfArray(args), spec);
}

internal void
fmt_render_f32x4x4(FMT_Buffer *buffer, f32x4x4 *m, FMT_Spec spec)
{
    String8 separator = str8(", ");
    fmt_buffer_write_char(buffer, '(');
    for(i32 row = 0; row < 4; ++row){
        if(row > 0){
            fmt_buffer_write_string8(buffer, separator);
        }
        FMT_Arg args[] = {
            fmt_float(m->cols[0].e[row]),
            fmt_float(m->cols[1].e[row]),
            fmt_float(m->cols[2].e[row]),
            fmt_float(m->cols[3].e[row]),
        };
        fmt_arg_tuple(buffer, args, CountOfArray(args), spec);
    }
    fmt_buffer_write_char(buffer, ')');
}

internal void
fmt_render_i32x2(FMT_Buffer *buffer, i32x2 v, FMT_Spec spec)
{
    FMT_Arg args[] = { fmt_int(v.x), fmt_int(v.y) };
    fmt_arg_tuple(buffer, args, CountOfArray(args), spec);
}

internal void
fmt_render_i32x3(FMT_Buffer *buffer, i32x3 v, FMT_Spec spec)
{
    FMT_Arg args[] = { fmt_int(v.x), fmt_int(v.y), fmt_int(v.z) };
    fmt_arg_tuple(buffer, args, CountOfArray(args), spec);
}

internal void
fmt_render_u32x2(FMT_Buffer *buffer, u32x2 v, FMT_Spec spec)
{
    FMT_Arg args[] = { fmt_uint(v.x), fmt_uint(v.y) };
    fmt_arg_tuple(buffer, args, CountOfArray(args), spec);
}

internal void
fmt_render_u32x3(FMT_Buffer *buffer, u32x3 v, FMT_Spec spec)
{
    FMT_Arg args[] = { fmt_uint(v.x), fmt_uint(v.y), fmt_uint(v.z) };
    fmt_arg_tuple(buffer, args, CountOfArray(args), spec);
}

////////////////////////////////////////////////////////////////
/// RENDER

internal void
fmt_u64_decimal(FMT_Buffer *buffer, u64 value)
{
    char digits[20];
    i64 count = 0;
    do{
        count += 1;
        digits[20 - count] = cast(char)('0' + value % 10);
        value /= 10;
    }while(value);
    fmt_buffer_write(buffer, digits + 20 - count, count);
}

internal void
fmt_u64_radix(FMT_Buffer *buffer, u64 value, FMT_Radix radix)
{
    u32 shift = 4;
    u64 mask  = 0xF;
    switch(radix){
    case FMT_RadixKind_Binary:   shift = 1; mask = 0x1; break;
    case FMT_RadixKind_Octal:    shift = 3; mask = 0x7; break;
    default: break;
    }
    char *symbols = radix == FMT_RadixKind_HexUpper ? "0123456789ABCDEF" : "0123456789abcdef";
    char digits[64];
    i64 count = 0;
    do{
        count += 1;
        digits[64 - count] = symbols[value & mask];
        value >>= shift;
    }while(value);
    fmt_buffer_write(buffer, digits + 64 - count, count);
}

internal void
fmt_u64(FMT_Buffer *buffer, u64 value, FMT_Radix radix)
{
    if(radix == FMT_RadixKind_Decimal){
        fmt_u64_decimal(buffer, value);
    }else{
        fmt_u64_radix(buffer, value, radix);
    }
}

internal void
fmt_bad_spec(FMT_Buffer *buffer, FMT_Spec spec)
{
#if DOT_DEBUG
    if(spec.radix != FMT_RadixKind_Decimal){
        String8 text = str8("{BAD SPEC}");
        fmt_buffer_write_string8(buffer, text);
    }
#else
    DOT_UNUSED(buffer, spec);
#endif
}

internal void
fmt_float_digits(FMT_Buffer *buffer, b32 negative, char *digits, i64 digit_count, i32 decimal_pos, i32 fraction_count)
{
    if(negative){
        fmt_buffer_write_char(buffer, '-');
    }
    if(decimal_pos == FMT_FLOAT_SPECIAL_DECIMAL_POS){
        fmt_buffer_write(buffer, digits, digit_count);
        return;
    }

    if(decimal_pos <= 0){
        fmt_buffer_write_char(buffer, '0');
        if(fraction_count > 0){
            fmt_buffer_write_char(buffer, '.');
        }
        i64 leading_zero_count = DOT_MIN(-decimal_pos, fraction_count);
        i64 copy_count         = DOT_MIN(digit_count, fraction_count - leading_zero_count);
        fmt_buffer_fill(buffer, '0', leading_zero_count);
        fmt_buffer_write(buffer, digits, copy_count);
        fmt_buffer_fill(buffer, '0', fraction_count - leading_zero_count - copy_count);
    }else if(decimal_pos >= digit_count){
        fmt_buffer_write(buffer, digits, digit_count);
        fmt_buffer_fill(buffer, '0', decimal_pos - digit_count);
        if(fraction_count > 0){
            fmt_buffer_write_char(buffer, '.');
            fmt_buffer_fill(buffer, '0', fraction_count);
        }
    }else{
        fmt_buffer_write(buffer, digits, decimal_pos);
        if(fraction_count > 0){
            fmt_buffer_write_char(buffer, '.');
        }
        i64 copy_count = DOT_MIN(digit_count - decimal_pos, fraction_count);
        fmt_buffer_write(buffer, digits + decimal_pos, copy_count);
        fmt_buffer_fill(buffer, '0', fraction_count - copy_count);
    }
}

internal void
fmt_render_float(FMT_Buffer *buffer, f64 value, i32 precision)
{
    char        digit_memory[64];
    char *digits      = 0;
    u32         digit_count = 0;
    i32         decimal_pos = 0;

    if(precision >= 0){
        i32 clamped_precision = DOT_MIN(precision, 30);
        b32 negative = stbsp__real_to_str(cast(const char **)&digits, &digit_count, digit_memory, &decimal_pos, value, cast(u32)clamped_precision);
        fmt_float_digits(buffer, negative, digits, digit_count, decimal_pos, clamped_precision);
        return;
    }

    b32 negative   = stbsp__real_to_str(cast(const char **)&digits, &digit_count, digit_memory, &decimal_pos, value, (FMT_FLOAT_DEFAULT_PRECISION - 1) | FMT_FLOAT_SIGNIFICANT_DIGITS_FLAG);
    i32 kept_count = DOT_MIN(cast(i32)digit_count, FMT_FLOAT_DEFAULT_PRECISION);
    while(kept_count > 1 && digits[kept_count - 1] == '0'){
        kept_count -= 1;
    }
    if(decimal_pos != FMT_FLOAT_SPECIAL_DECIMAL_POS && (decimal_pos <= -4 || decimal_pos > FMT_FLOAT_DEFAULT_PRECISION)){
        char text[64];
        i32 written = dot_snprintf(text, sizeof(text), "%g", value);
        fmt_buffer_write(buffer, text, DOT_MAX(written, 0));
        return;
    }
    i32 fraction_count = decimal_pos > 0 ? DOT_MAX(kept_count - decimal_pos, 0) : -decimal_pos + kept_count;
    fmt_float_digits(buffer, negative, digits, kept_count, decimal_pos, fraction_count);
}

internal void
fmt_render_arg(FMT_Buffer *buffer, FMT_Arg arg, FMT_Spec spec)
{
    switch(arg.kind){
    case FMT_ArgKind_Int:{
        if(spec.radix != FMT_RadixKind_Decimal){
            u64 value = arg.uint_value;
            if(arg.source_size > 0 && arg.source_size < 8){
                value &= (1ull << (arg.source_size * 8)) - 1;
            }
            fmt_u64(buffer, value, spec.radix);
        }else if(arg.int_value < 0){
            fmt_buffer_write_char(buffer, '-');
            fmt_u64_decimal(buffer, 0 - arg.uint_value);
        }else{
            fmt_u64_decimal(buffer, arg.uint_value);
        }
    }break;

    case FMT_ArgKind_UInt:{
        fmt_u64(buffer, arg.uint_value, spec.radix);
    }break;

    case FMT_ArgKind_Float:{
        fmt_bad_spec(buffer, spec);
        fmt_render_float(buffer, arg.float_value, spec.precision);
    }break;

    case FMT_ArgKind_Str8:{
        i64 size = arg.str8.size;
        if(spec.precision >= 0){
            size = DOT_MIN(size, spec.precision);
        }
        fmt_bad_spec(buffer, spec);
        fmt_buffer_write(buffer, arg.str8.str, size);
    }break;

    case FMT_ArgKind_CStr:{
        const char *cstr = arg.cstr ? arg.cstr : "(null)";
        i64 size = cast(i64)strlen(cstr);
        if(spec.precision >= 0){
            size = DOT_MIN(size, spec.precision);
        }
        fmt_bad_spec(buffer, spec);
        fmt_buffer_write(buffer, cstr, size);
    }break;

    case FMT_ArgKind_Char:{
        if(spec.radix != FMT_RadixKind_Decimal){
            fmt_u64_radix(buffer, arg.uint_value, spec.radix);
        }else{
            fmt_buffer_write_char(buffer, cast(u8)arg.uint_value);
        }
    }break;

    case FMT_ArgKind_Bool:{
        String8 text = arg.uint_value ? str8("true") : str8("false");
        fmt_bad_spec(buffer, spec);
        fmt_buffer_write_string8(buffer, text);
    }break;

    case FMT_ArgKind_Ptr:{
        char text[18] = "0x";
        u64 value = cast(u64)cast(uptr)arg.ptr;
        for EACH_INDEX(nibble, 16){
            text[17 - nibble] = "0123456789abcdef"[(value >> (nibble * 4)) & 0xF];
        }
        fmt_buffer_write(buffer, text, sizeof(text));
    }break;

    case FMT_ArgKind_MemSize:{
        local_persist String8 units[] = { str8_lit("B"), str8_lit("KiB"), str8_lit("MiB"), str8_lit("GiB"), str8_lit("TiB"), str8_lit("PiB") };
        if(arg.uint_value < 1024){
            fmt_u64_decimal(buffer, arg.uint_value);
            fmt_buffer_write_char(buffer, ' ');
            fmt_buffer_write_string8(buffer, units[0]);
        }else{
            f64 value = cast(f64)arg.uint_value;
            u32 unit  = 0;
            while(value >= 1024.0 && unit < CountOfArray(units) - 1){
                value /= 1024.0;
                unit  += 1;
            }
            i32 precision = spec.precision >= 0 ? spec.precision : 2;
            fmt_render_float(buffer, value, precision);
            fmt_buffer_write_char(buffer, ' ');
            fmt_buffer_write_string8(buffer, units[unit]);
        }
    }break;

    case FMT_ArgKind_F32x2:   { fmt_render_f32x2(buffer, arg.f32x2_value, spec); }break;
    case FMT_ArgKind_F32x3:   { fmt_render_f32x3(buffer, arg.f32x3_value, spec); }break;
    case FMT_ArgKind_F32x4:   { fmt_render_f32x4(buffer, arg.f32x4_value, spec); }break;
    case FMT_ArgKind_F32x4x4: { fmt_render_f32x4x4(buffer, arg.f32x4x4_ptr, spec); }break;
    case FMT_ArgKind_I32x2:   { fmt_render_i32x2(buffer, arg.i32x2_value, spec); }break;
    case FMT_ArgKind_I32x3:   { fmt_render_i32x3(buffer, arg.i32x3_value, spec); }break;
    case FMT_ArgKind_U32x2:   { fmt_render_u32x2(buffer, arg.u32x2_value, spec); }break;
    case FMT_ArgKind_U32x3:   { fmt_render_u32x3(buffer, arg.u32x3_value, spec); }break;

    case FMT_ArgKind_Custom:{
        arg.custom.fn(buffer, arg.custom.value, spec);
    }break;

    default:{
        String8 text = str8("{BAD ARG}");
        fmt_buffer_write_string8(buffer, text);
    }break;
    }
}

internal FMT_AlignKind
fmt_default_align_from_kind(FMT_ArgKind kind)
{
    switch(kind){
    case FMT_ArgKind_Int:
    case FMT_ArgKind_UInt:
    case FMT_ArgKind_Float:
    case FMT_ArgKind_MemSize:
    case FMT_ArgKind_Ptr:
        return(FMT_AlignKind_Right);
    default:
        return(FMT_AlignKind_Left);
    }
}

internal void
fmt_pad(FMT_Buffer *buffer, i64 start_size, i64 start_needed_size, FMT_Spec spec, FMT_AlignKind default_align)
{
    i64 rendered_size = buffer->needed_size - start_needed_size;
    if(spec.width <= rendered_size){
        return;
    }

    i64          pad_count  = spec.width - rendered_size;
    FMT_AlignKind align      = spec.align != FMT_AlignKind_Default ? spec.align : default_align;
    i64          left_count = 0;
    if(align == FMT_AlignKind_Right){
        left_count = pad_count;
    }else if(align == FMT_AlignKind_Center){
        left_count = pad_count / 2;
    }
    i64 right_count = pad_count - left_count;

    if(left_count > 0){
        i64 stored_size = buffer->size - start_size;
        i64 moved_start = start_size + left_count;
        i64 kept_size   = 0;
        if(moved_start < buffer->capacity){
            kept_size = DOT_MIN(stored_size, buffer->capacity - moved_start);
        }
        if(kept_size > 0){
            MemoryCopy(buffer->data + moved_start, buffer->data + start_size, kept_size);
        }
        i64 fill_count = DOT_MIN(left_count, buffer->capacity - start_size);
        if(fill_count > 0){
            memset(buffer->data + start_size, spec.fill, fill_count);
        }
        buffer->size         = start_size + fill_count + kept_size;
        buffer->needed_size += left_count;
    }
    fmt_buffer_fill(buffer, spec.fill, right_count);
}

////////////////////////////////////////////////////////////////
/// PARSE

internal FMT_AlignKind
fmt_align_from_char(char c)
{
    switch(c){
    case '<': return(FMT_AlignKind_Left);
    case '>': return(FMT_AlignKind_Right);
    case '^': return(FMT_AlignKind_Center);
    default:  return(FMT_AlignKind_Default);
    }
}

internal FMT_Radix
fmt_radix_from_char(char c)
{
    switch(c){
    case 'x': return(FMT_RadixKind_HexLower);
    case 'X': return(FMT_RadixKind_HexUpper);
    case 'b': return(FMT_RadixKind_Binary);
    case 'o': return(FMT_RadixKind_Octal);
    default:  return(FMT_RadixKind_Decimal);
    }
}

internal char *
fmt_parse_spec(char *at, FMT_Spec *out_spec)
{
    FMT_Spec spec = { .precision = -1, .fill = ' ' };

    FMT_AlignKind fill_align = FMT_AlignKind_Default;
    if(at[0] != 0 && at[0] != '}'){
        fill_align = fmt_align_from_char(at[1]);
    }
    if(fill_align != FMT_AlignKind_Default){
        spec.fill  = cast(u8)at[0];
        spec.align = fill_align;
        at += 2;
    }else{
        spec.align = fmt_align_from_char(at[0]);
        if(spec.align != FMT_AlignKind_Default){
            at += 1;
        }
    }

    u32 width = 0;
    while(char_is_digit(cast(u8)*at)){
        width = DOT_MIN(width * 10 + cast(u32)(*at - '0'), 0xFFFF);
        at += 1;
    }
    spec.width = cast(u16)width;

    if(*at == '.'){
        at += 1;
        if(!char_is_digit(cast(u8)*at)){
            return(NULL);
        }
        i32 precision = 0;
        while(char_is_digit(cast(u8)*at)){
            precision = DOT_MIN(precision * 10 + (*at - '0'), 999);
            at += 1;
        }
        spec.precision = cast(i16)precision;
    }

    spec.radix = fmt_radix_from_char(*at);
    if(spec.radix != FMT_RadixKind_Decimal){
        at += 1;
    }

    if(*at != '}'){
        return(NULL);
    }
    *out_spec = spec;
    return(at + 1);
}

////////////////////////////////////////////////////////////////
/// FORMAT

internal void
fmt_buffer_format(FMT_Buffer *buffer, char *fmt, FMT_Args args)
{
    i64 next_arg = 0;
    char *at = fmt;

    while(*at){
        char *literal_start = at;
        while(*at && *at != '{' && *at != '}'){
            at += 1;
        }
        if(at != literal_start){
            fmt_buffer_write(buffer, literal_start, at - literal_start);
        }
        if(!*at){
            break;
        }

        if(at[0] == '{' && at[1] == '{'){
            fmt_buffer_write_char(buffer, '{');
            at += 2;
            continue;
        }
        if(at[0] == '}'){
            fmt_buffer_write_char(buffer, '}');
            at += at[1] == '}' ? 2 : 1;
            continue;
        }

        FMT_Spec spec = {0};
        char *spec_end = fmt_parse_spec(at + 1, &spec);
        if(!spec_end){
            String8 text = str8("{BAD PLACEHOLDER}");
            fmt_buffer_write_string8(buffer, text);
            while(*at && *at != '}'){
                at += 1;
            }
            if(*at){
                at += 1;
            }
            if(next_arg < args.count){
                next_arg += 1;
            }
            continue;
        }
        at = spec_end;

        if(next_arg >= args.count){
            String8 text = str8("{MISSING}");
            fmt_buffer_write_string8(buffer, text);
            continue;
        }

        FMT_Arg   arg               = args.items[next_arg];
        i64          start_size        = buffer->size;
        i64          start_needed_size = buffer->needed_size;
        FMT_AlignKind default_align     = fmt_default_align_from_kind(arg.kind);
        next_arg += 1;
        fmt_render_arg(buffer, arg, spec);
        fmt_pad(buffer, start_size, start_needed_size, spec, default_align);
    }

    if(next_arg < args.count){
        String8 text = str8(" {EXTRA ARGS}");
        fmt_buffer_write_string8(buffer, text);
    }
}

internal i64
fmt_measure_args(char *fmt, FMT_Args args)
{
    FMT_Buffer buffer = {0};
    fmt_buffer_format(&buffer, fmt, args);
    return(buffer.needed_size);
}

internal String8
str8_fmt_args(Arena *arena, char *fmt, FMT_Args args)
{
    u8 stack_memory[FMT_STACK_BUFFER_SIZE];
    FMT_Buffer buffer = fmt_buffer_from_memory(stack_memory, sizeof(stack_memory));
    fmt_buffer_format(&buffer, fmt, args);

    String8 result = {0};
    result.size = buffer.needed_size;
    result.str  = push_array_no_zero(arena, u8, result.size + 1);
    if(fmt_buffer_truncated(buffer)){
        FMT_Buffer full_buffer = fmt_buffer_from_memory(result.str, result.size);
        fmt_buffer_format(&full_buffer, fmt, args);
    }else{
        MemoryCopyNoAlias(result.str, stack_memory, result.size);
    }
    result.str[result.size] = 0;
    return(result);
}

////////////////////////////////////////////////////////////////
/// TESTS

typedef struct FmtTestPair
{
    i32 first;
    f32 second;
}FmtTestPair;

internal void
fmt_test_pair(FMT_Buffer *buffer, void *value, FMT_Spec spec)
{
    FmtTestPair *pair      = value;
    String8      separator = str8(", ");
    FMT_Spec inner_spec = spec;
    inner_spec.width = 0;
    inner_spec.align = FMT_AlignKind_Default;
    fmt_buffer_write_char(buffer, '(');
    fmt_render_arg(buffer, fmt_int(pair->first), inner_spec);
    fmt_buffer_write_string8(buffer, separator);
    fmt_render_arg(buffer, fmt_float(pair->second), inner_spec);
    fmt_buffer_write_char(buffer, ')');
}

internal b32
fmt_test_equal(char *expected, char *fmt, FMT_Args args)
{
    u8 memory[256];
    FMT_Buffer buffer = fmt_buffer_from_memory(memory, sizeof(memory));
    fmt_buffer_format(&buffer, fmt, args);
    String8 result          = str8_from_fmt_buffer(buffer);
    String8 expected_string = str8_from_cstring(expected);
    b32 equal = str8_equal(result, expected_string);
    if(!equal){
        log_report("\texpected '{}'\n\tgot      '{}'\n", fmt_cstr(expected), fmt_str8(result));
    }
    return(equal);
}

#define FMT_TEST_CHECK(test, expected, fmt, ...) DOT_TEST_CHECK(test, expected, fmt_test_equal((expected), (fmt), FMT_ARGS(__VA_ARGS__)))

DOT_TEST_SUITE(fmt_tests)
{
    DOT_TestResults test = {0};

    String8     name = str8("albedo.png");
    FmtTestPair pair = { 1, 2.5f };

    FMT_TEST_CHECK(test, "hello world", "hello {}", fmt_cstr("world"));
    FMT_TEST_CHECK(test, "no args", "no args");
    FMT_TEST_CHECK(test, "-42 42 beef BEEF ff 101", "{} {} {x} {X} {x} {b}", fmt_int(-42), fmt_uint(42u), fmt_uint(0xBEEFu), fmt_uint(0xBEEFu), fmt_int(cast(i8)-1), fmt_uint(5u));
    FMT_TEST_CHECK(test, "-9223372036854775808 18446744073709551615 17", "{} {} {o}", fmt_int(INT64_MIN), fmt_uint(UINT64_MAX), fmt_uint(15u));
    FMT_TEST_CHECK(test, "3.14159 2.000 [      1.50] [0000001.50]", "{} {.3} [{>10.2}] [{0>10.2}]", fmt_float(3.14159), fmt_float(2.0), fmt_float(1.5), fmt_float(1.5));
    FMT_TEST_CHECK(test, "[ab      ] [      ab] [   ab   ] [***mid***] [alb]", "[{<8}] [{>8}] [{^8}] [{*^9}] [{.3}]", fmt_cstr("ab"), fmt_cstr("ab"), fmt_cstr("ab"), fmt_cstr("mid"), fmt_str8(name));
    FMT_TEST_CHECK(test, "512 B 1.50 KiB 12.00 MiB 3.0 GiB", "{} {} {} {.1}", fmt_mem_size(512), fmt_mem_size(1536), fmt_mem_size(12ull << 20), fmt_mem_size(3ull << 30));
    FMT_TEST_CHECK(test, "A 41 true false (null)", "{} {x} {} {} {}", fmt_char('A'), fmt_char('A'), fmt_bool(1), fmt_bool(0), fmt_cstr(NULL));
    FMT_TEST_CHECK(test, "0x00000000deadbeef", "{}", fmt_ptr(cast(void*)cast(uptr)0xDEADBEEF));
    FMT_TEST_CHECK(test, "(1, 2.50) [    (3, 1.0)]", "{.2} [{>12.1}]", fmt_custom(FmtTestPair, fmt_test_pair, pair), fmt_custom(FmtTestPair, fmt_test_pair, (FmtTestPair){ 3, 1.0f }));
    FMT_TEST_CHECK(test, "{literal} and } and false", "{{literal}} and }} and {}", fmt_bool(0));
    FMT_TEST_CHECK(test, "1 {MISSING}", "{} {}", fmt_int(1));
    FMT_TEST_CHECK(test, "1 {EXTRA ARGS}", "{}", fmt_int(1), fmt_int(2));
    FMT_TEST_CHECK(test, "{BAD PLACEHOLDER} 8", "{:x} {}", fmt_int(7), fmt_int(8));

    f32x2   position_2d = { .x = 1.0f, .y = 2.0f };
    f32x3   position    = { .x = 1.0f, .y = 2.5f, .z = -3.25f };
    quat    rotation    = { .x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f };
    i32x2   offset      = { .x = -1, .y = 2 };
    i32x3   cell        = { .x = 4, .y = -5, .z = 6 };
    u32x2   extent      = { .x = 1920, .y = 1080 };
    u32x3   dispatch    = { .x = 8, .y = 8, .z = 1 };
    f32x4x4 translation = f32x4x4_identity();
    translation.cols[3] = (f32x4){ .x = 5.0f, .y = 6.0f, .z = 7.0f, .w = 1.0f };
    FMT_TEST_CHECK(test, "(1, 2.5, -3.25) (1.00, 2.50, -3.25)", "{} {.2}", fmt_f32x3(position), fmt_f32x3(position));
    FMT_TEST_CHECK(test, "[    (1.0, 2.0)] [(1.0, 2.0)****]", "[{>14.1}] [{*<14.1}]", fmt_f32x2(position_2d), fmt_f32x2(position_2d));
    FMT_TEST_CHECK(test, "(0.0, 0.0, 0.0, 1.0)", "{.1}", fmt_quat(rotation));
    FMT_TEST_CHECK(test, "(-1, 2) (ffffffff, 2) (4, -5, 6)", "{} {x} {}", fmt_i32x2(offset), fmt_i32x2(offset), fmt_i32x3(cell));
    FMT_TEST_CHECK(test, "(1920, 1080) (8, 8, 1)", "{} {}", fmt_u32x2(extent), fmt_u32x3(dispatch));
    FMT_TEST_CHECK(test, "((1, 0, 0, 5), (0, 1, 0, 6), (0, 0, 1, 7), (0, 0, 0, 1))", "{}", fmt_f32x4x4(translation));
    FMT_TEST_CHECK(test, "(1, 2, 3)", "{}", fmt_f32x3((f32x3){ .x = 1.0f, .y = 2.0f, .z = 3.0f }));

    u8 small_memory[16];
    FMT_Buffer small_buffer = fmt_buffer_from_memory(small_memory, sizeof(small_memory));
    fmt_to_buffer(&small_buffer, "{} + {} = {}", fmt_int(123456), fmt_int(654321), fmt_int(777777));
    String8 small_string = str8_from_fmt_buffer(small_buffer);
    DOT_TEST_CHECK(test, "Truncated buffer", fmt_buffer_truncated(small_buffer) && small_buffer.needed_size == 24 && str8_equal(small_string, str8("123456 + 654321 ")));

    u8 pad_memory[4];
    FMT_Buffer pad_buffer = fmt_buffer_from_memory(pad_memory, sizeof(pad_memory));
    fmt_to_buffer(&pad_buffer, "{>8}", fmt_cstr("abc"));
    String8 pad_string = str8_from_fmt_buffer(pad_buffer);
    DOT_TEST_CHECK(test, "Truncated left padding", pad_buffer.needed_size == 8 && str8_equal(pad_string, str8("    ")));

    i64 measured_size = fmt_measure("[{}]", fmt_str8(name));
    DOT_TEST_CHECK(test, "Measure", measured_size == name.size + 2);

    Arena *arena = arena_create();
    char long_text[3000];
    memset(long_text, 'z', sizeof(long_text));
    String8 long_string = str8_make(cast(u8*)long_text, sizeof(long_text));
    String8 formatted   = str8_fmt(arena, "[{}]", fmt_str8(long_string));
    DOT_TEST_CHECK(test, "Arena format past the stack buffer", formatted.size == 3002 && formatted.str[0] == '[' && formatted.str[3001] == ']' && formatted.str[3002] == 0);
    String8 short_formatted = str8_fmt(arena, "{} {}", fmt_int(1), fmt_str8(name));
    DOT_TEST_CHECK(test, "Arena format", str8_equal(short_formatted, str8("1 albedo.png")) && short_formatted.str[short_formatted.size] == 0);
    arena_destroy(arena);

    return(test);
}
