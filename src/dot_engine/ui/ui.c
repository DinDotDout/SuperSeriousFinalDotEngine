#include "renderer/shaders/ui_shared.h"

////////////////////////////////////////////////////////////////
/// DOT_UI_CONSTANTS

enum
{
    DOT_UI_ROW_HEIGHT          = 22,
    DOT_UI_VIEW_BUCKETS_MAX    = 64,
    DOT_UI_VERTEX_BUFFER_SIZE  = 512 * 1024,
    DOT_UI_ELEMENT_BUFFER_SIZE = 128 * 1024,
    DOT_UI_DOUBLE_CLICK_MIN_MS = 20,
    DOT_UI_DOUBLE_CLICK_MAX_MS = 400,
};

////////////////////////////////////////////////////////////////
/// DOT_UI_TYPES

typedef struct DOT_UICtx DOT_UICtx;

// A custom inspector widget for one reflected type, registered with ReflectUIView
typedef void DOT_UIViewFn(DOT_UICtx *ctx, char *label, RFL_Any v);

typedef struct alignas(16) DOT_UIView
{
    RFL_Type       *type;
    DOT_UIViewFn   *fn;
    SourceLocation  location;
}DOT_UIView;

LINKER_SECTION_DECLARE(DOT_UIView);

#define ReflectUIView(T, view_fn) \
    LINKER_SECTION_ITEM(DOT_UIView) dot_ui_g_view_##T = { \
        .type = rfl_type_def(T), \
        .fn   = (view_fn), \
        .location = SourceLocationLit(), \
    }

typedef struct DOT_UIVertex
{
    f32 position[2];
    f32 uv[2];
    u8  col[4];
}DOT_UIVertex;

struct DOT_UICtx
{
    struct nk_context nk;
    HashMap(String8, DOT_UIView*) views;

    f64            last_left_click_ms;
    b8             double_clicked_this_frame;
    struct nk_vec2 double_click_pos;

    i32x2 window_size;

    struct nk_font_atlas        font_atlas;
    struct nk_buffer            cmds;
    struct nk_draw_null_texture tex_null;
    RN_Texture                  font_texture;
    RN_SamplerSlot              sampler_slot;
    RN_PSO                      pso;
    // nk_convert output, copied into the frame heap afterwards
    u8 vertex_buf[DOT_UI_VERTEX_BUFFER_SIZE];
    u8 index_buf[DOT_UI_ELEMENT_BUFFER_SIZE];

    struct nk_colorf demo_bg;
    int              demo_option;
    int              demo_property;
};

internal DOT_UICtx *dot_ui_ctx(DOT_UI *ui);

////////////////////////////////////////////////////////////////
/// DOT_UI_VIEWS

internal void dot_ui_view_color(DOT_UICtx *ctx, char *label, RFL_Any v);
internal void dot_ui_view_hidden(DOT_UICtx *ctx, char *label, RFL_Any v);
internal void dot_ui_view_texture_slot(DOT_UICtx *ctx, char *label, RFL_Any v);
ReflectUIView(f32rgb,         dot_ui_view_color);
ReflectUIView(f32rgba,        dot_ui_view_color);
ReflectUIView(RB_GpuAddress,  dot_ui_view_hidden);
ReflectUIView(RB_GpuPtr,      dot_ui_view_hidden);
ReflectUIView(RN_TextureSlot, dot_ui_view_texture_slot);

internal void dot_ui_view_any(DOT_UICtx *ctx, char *label, RFL_Any v);
internal void dot_ui_view_inspect(DOT_UICtx *ctx, RFL_Any v);

internal void
dot_ui_views_init(DOT_UICtx *ctx, Arena *arena)
{
    hm_init(arena, &ctx->views, DOT_UI_VIEW_BUCKETS_MAX, hm_hasheq_string8);
    for EACH_LINKER_SECTION_ITEM(DOT_UIView, view){
        DOT_UIView **view_slot = hm_get_or_create(arena, &ctx->views, view->type->name);
        b32 same_view = *view_slot && source_location_equal((*view_slot)->location, view->location);
        if(same_view){
            continue;
        }
        if(*view_slot){
            SourceLocation existing = (*view_slot)->location;
            FatalErrorAt(view->location, "ReflectUIView {}: already has a view at {}:{}", fmt_str8(view->type->name), fmt_str8(existing.file), fmt_uint(existing.line));
        }
        *view_slot = view;
    }
}

internal void
dot_ui_view_int(DOT_UICtx *ctx, char *label, RFL_Any v)
{
    Scratch s = scratch_begin(0,0);
    b32 is_signed = v.type->kind == RFL_TypeKind_Int;
    i64 value = rfl_int_read(v.data, v.type->size, is_signed);
    if(v.type->size > 4){
        nk_label(&ctx->nk, str8_fmt(s.arena, "{}: 0x{x}", fmt_cstr(label), fmt_int(value)).cstr, NK_TEXT_LEFT);
    }else{
        i64 max = is_signed ? (1ll << (v.type->size * 8 - 1)) - 1 : (1ll << (v.type->size * 8)) - 1;
        i64 min = is_signed ? -max - 1 : 0;
        max = DOT_MIN(max, cast(i64)INT32_MAX);
        int edited = cast(int)DOT_CLAMP(value, min, max);
        nk_property_int(&ctx->nk, str8_fmt(s.arena, "#{}", fmt_cstr(label)).cstr, cast(int)min, &edited, cast(int)max, 1, 1.0f);
        if(edited != value){
            rfl_int_write(v.data, v.type->size, edited);
        }
    }
    scratch_end(s);
}

internal void
dot_ui_view_float(DOT_UICtx *ctx, char *label, RFL_Any v)
{
    Scratch s = scratch_begin(0,0);
    char *name = str8_fmt(s.arena, "#{}", fmt_cstr(label)).cstr;
    if(v.type->size == sizeof(f64)){
        f64 *value = cast(f64*)v.data;
        f64 step = *value == 0.0 ? 0.1 : DOT_MAX(fabs(*value) * 0.1, 1e-6);
        nk_property_double(&ctx->nk, name, -DBL_MAX, value, DBL_MAX, step, cast(f32)(step * 0.05));
    }else{
        f32 *value = cast(f32*)v.data;
        f32 step = *value == 0.0f ? 0.1f : DOT_MAX(fabsf(*value) * 0.1f, 1e-6f);
        nk_property_float(&ctx->nk, name, -FLT_MAX, value, FLT_MAX, step, step * 0.05f);
    }
    scratch_end(s);
}

internal void
dot_ui_view_bool(DOT_UICtx *ctx, char *label, RFL_Any v)
{
    nk_bool value = rfl_int_read(v.data, v.type->size, false) != 0;
    nk_layout_row_dynamic(&ctx->nk, DOT_UI_ROW_HEIGHT, 1);
    if(nk_checkbox_label(&ctx->nk, label, &value)){
        rfl_int_write(v.data, v.type->size, value ? 1 : 0);
    }
}

internal void
dot_ui_view_enum(DOT_UICtx *ctx, char *label, RFL_Any v)
{
    Scratch s = scratch_begin(0,0);
    i64 value = rfl_int_read(v.data, v.type->size, v.type->base->kind == RFL_TypeKind_Int);
    int selected = -1;
    const char **items = push_array(s.arena, const char*, v.type->value_count);
    for(u32 i = 0; i < v.type->value_count; ++i){
        items[i] = str8_fmt(s.arena, "{}", fmt_str8(v.type->values[i].name)).cstr;
        if(selected < 0 && v.type->values[i].value == value){
            selected = cast(int)i;
        }
    }
    if(selected < 0){
        nk_layout_row_dynamic(&ctx->nk, DOT_UI_ROW_HEIGHT, 1);
        dot_ui_view_int(ctx, label, v);
    }else{
        nk_layout_row_dynamic(&ctx->nk, DOT_UI_ROW_HEIGHT, 2);
        nk_label(&ctx->nk, label, NK_TEXT_LEFT);
        int picked = nk_combo(&ctx->nk, items, cast(int)v.type->value_count, selected, DOT_UI_ROW_HEIGHT, nk_vec2(220, 200));
        if(picked != selected){
            rfl_int_write(v.data, v.type->size, v.type->values[picked].value);
        }
    }
    scratch_end(s);
}

internal void
dot_ui_view_color(DOT_UICtx *ctx, char *label, RFL_Any v)
{
    f32 *c = cast(f32*)v.data;
    b32 has_alpha = v.type->size == 4 * sizeof(f32);
    struct nk_colorf color = {.r = c[0], .g = c[1], .b = c[2], .a = has_alpha ? c[3] : 1.0f};
    nk_layout_row_dynamic(&ctx->nk, DOT_UI_ROW_HEIGHT, 2);
    nk_label(&ctx->nk, label, NK_TEXT_LEFT);
    if(nk_combo_begin_color(&ctx->nk, nk_rgb_cf(color), nk_vec2(220, 300))){
        nk_layout_row_dynamic(&ctx->nk, 160, 1);
        color = nk_color_picker(&ctx->nk, color, has_alpha ? NK_RGBA : NK_RGB);
        nk_combo_end(&ctx->nk);
        c[0] = color.r;
        c[1] = color.g;
        c[2] = color.b;
        if(has_alpha){
            c[3] = color.a;
        }
    }
}

internal void
dot_ui_view_hidden(DOT_UICtx *ctx, char *label, RFL_Any v)
{
    DOT_UNUSED(ctx, label, v);
}

internal void
dot_ui_view_texture_slot(DOT_UICtx *ctx, char *label, RFL_Any v)
{
    Scratch s = scratch_begin(0,0);
    RN_TextureSlot slot = *cast(RN_TextureSlot*)v.data;
    nk_layout_row_dynamic(&ctx->nk, DOT_UI_ROW_HEIGHT, 2);
    nk_label(&ctx->nk, label, NK_TEXT_LEFT);
    nk_label(&ctx->nk, str8_fmt(s.arena, "texture {}", fmt_uint(slot)).cstr, NK_TEXT_LEFT);
    scratch_end(s);
}

internal b32
dot_ui_type_is_scalar(DOT_UICtx *ctx, RFL_Type *type)
{
    b32 has_view = hm_get(&ctx->views, type->name) != 0;
    return !has_view && (type->kind == RFL_TypeKind_Int || type->kind == RFL_TypeKind_Uint || type->kind == RFL_TypeKind_Float);
}

internal b32
dot_ui_struct_is_compact(DOT_UICtx *ctx, RFL_Type *type)
{
    if(type->field_count == 0 || type->field_count > 4){
        return false;
    }
    for(u32 i = 0; i < type->field_count; ++i){
        RFL_Field *field = &type->fields[i];
        if(field->pointer_depth || field->array_count != 1 || !dot_ui_type_is_scalar(ctx, field->type)){
            return false;
        }
    }
    return true;
}

internal void
dot_ui_view_scalar(DOT_UICtx *ctx, char *label, RFL_Any v)
{
    if(v.type->kind == RFL_TypeKind_Float){
        dot_ui_view_float(ctx, label, v);
    }else{
        dot_ui_view_int(ctx, label, v);
    }
}

internal void
dot_ui_view_struct(DOT_UICtx *ctx, char *label, RFL_Any v)
{
    if(dot_ui_struct_is_compact(ctx, v.type)){
        nk_layout_row_dynamic(&ctx->nk, DOT_UI_ROW_HEIGHT, 1);
        nk_label(&ctx->nk, label, NK_TEXT_LEFT);
        nk_layout_row_dynamic(&ctx->nk, DOT_UI_ROW_HEIGHT, cast(int)v.type->field_count);
        for(u32 i = 0; i < v.type->field_count; ++i){
            Scratch s = scratch_begin(0,0);
            dot_ui_view_scalar(ctx, str8_fmt(s.arena, "{}", fmt_str8(v.type->fields[i].name)).cstr, rfl_any_field(v, &v.type->fields[i], 0));
            scratch_end(s);
        }
    }else if(nk_tree_push_hashed(&ctx->nk, NK_TREE_NODE, label, NK_MINIMIZED, cast(char*)&v.data, sizeof(v.data), cast(int)cast(uptr)v.type)){
        dot_ui_view_inspect(ctx, v);
        nk_tree_pop(&ctx->nk);
    }
}

internal char *
dot_ui_label_from_string8(Arena *arena, String8 name)
{
    char *label = str8_fmt(arena, "{}", fmt_str8(name)).cstr;
    for(i64 i = 0; i < name.size; ++i){
        if(label[i] == '_'){
            label[i] = ' ';
        }
    }
    return(label);
}

internal void
dot_ui_view_field(DOT_UICtx *ctx, RFL_Any parent, RFL_Field *field)
{
    if(rfl_tag_find(field->tags, field->tag_count, str8("skip"))){
        return;
    }
    Scratch s = scratch_begin(0,0);
    char *label = dot_ui_label_from_string8(s.arena, field->name);
    if(field->pointer_depth){
        void *ptr = *cast(void**)(cast(u8*)parent.data + field->offset);
        nk_layout_row_dynamic(&ctx->nk, DOT_UI_ROW_HEIGHT, 1);
        nk_label(&ctx->nk, str8_fmt(s.arena, "{}: {}* {}", fmt_cstr(label), fmt_str8(field->type_name), fmt_ptr(ptr)).cstr, NK_TEXT_LEFT);
    }else if(field->array_count > 1){
        char *title = str8_fmt(s.arena, "{}[{}]", fmt_cstr(label), fmt_uint(field->array_count)).cstr;
        void *hash = cast(u8*)parent.data + field->offset;
        if(nk_tree_push_hashed(&ctx->nk, NK_TREE_NODE, title, NK_MINIMIZED, cast(char*)&hash, sizeof(hash), cast(int)cast(uptr)field)){
            for(u32 i = 0; i < field->array_count; ++i){
                dot_ui_view_any(ctx, str8_fmt(s.arena, "[{}]", fmt_uint(i)).cstr, rfl_any_field(parent, field, i));
            }
            nk_tree_pop(&ctx->nk);
        }
    }else{
        dot_ui_view_any(ctx, label, rfl_any_field(parent, field, 0));
    }
    scratch_end(s);
}

internal void
dot_ui_view_inspect(DOT_UICtx *ctx, RFL_Any v)
{
    if(v.type->kind != RFL_TypeKind_Struct){
        Scratch s = scratch_begin(0,0);
        dot_ui_view_any(ctx, str8_fmt(s.arena, "{}", fmt_str8(v.type->name)).cstr, v);
        scratch_end(s);
        return;
    }
    for(u32 i = 0; i < v.type->field_count; ++i){
        dot_ui_view_field(ctx, v, &v.type->fields[i]);
    }
}

internal void
dot_ui_view_any(DOT_UICtx *ctx, char *label, RFL_Any v)
{
    DOT_UIView **view = hm_get(&ctx->views, v.type->name);
    if(view){
        (*view)->fn(ctx, label, v);
        return;
    }
    switch(v.type->kind){
    case RFL_TypeKind_Int:
    case RFL_TypeKind_Uint:
    case RFL_TypeKind_Float:
        nk_layout_row_dynamic(&ctx->nk, DOT_UI_ROW_HEIGHT, 1);
        dot_ui_view_scalar(ctx, label, v);
        break;
    case RFL_TypeKind_Bool:   dot_ui_view_bool(ctx, label, v);   break;
    case RFL_TypeKind_Enum:   dot_ui_view_enum(ctx, label, v);   break;
    case RFL_TypeKind_Struct: dot_ui_view_struct(ctx, label, v); break;
    default: break;
    }
}

////////////////////////////////////////////////////////////////
/// DOT_UI_INPUT

internal void
dot_ui_clipboard_paste(nk_handle usr, struct nk_text_edit *edit)
{
    DOT_UNUSED(usr);
    String8 text = dot_window_get_clipboard();
    if(text.size){
        nk_textedit_paste(edit, text.cstr, cast(int)text.size);
    }
}

internal void
dot_ui_clipboard_copy(nk_handle usr, const char *text, int len)
{
    DOT_UNUSED(usr);
    if(!len) return;
    String8 res = str8_make(cast(u8*)text, cast(u64)len);
    dot_window_set_clipboard(res);
}

////////////////////////////////////////////////////////////////
/// DOT_UI_RENDER

internal void
dot_ui_render_init(DOT_UICtx *ctx, RN_RenderCtx *renderer)
{
    nk_buffer_init_default(&ctx->cmds);

    const void *atlas_data;
    int atlas_w, atlas_h;
    nk_font_atlas_init_default(&ctx->font_atlas);
    nk_font_atlas_begin(&ctx->font_atlas);
    struct nk_font *font = nk_font_atlas_add_default(&ctx->font_atlas, 14.0f, NULL);
    atlas_data = nk_font_atlas_bake(&ctx->font_atlas, &atlas_w, &atlas_h, NK_FONT_ATLAS_RGBA32);

    RB_TextureDesc atlas_desc = {0};
    atlas_desc.dimension_kind = RB_TextureDimensionKind_2D;
    atlas_desc.format_kind    = RB_FormatKind_Rgba8_Unorm;
    atlas_desc.width          = cast(u16)atlas_w;
    atlas_desc.height         = cast(u16)atlas_h;
    atlas_desc.depth          = 1;
    atlas_desc.array_layers   = 1;
    atlas_desc.mip_levels     = 1;
    atlas_desc.debug_name     = str8("Nuklear font");

    ctx->font_texture = rn_texture_create(renderer, &atlas_desc, cast(void*)atlas_data);

    RB_SamplerDesc sampler_desc = {0};
    sampler_desc.min_filter     = RB_SamplerFilterKind_Linear;
    sampler_desc.mag_filter     = RB_SamplerFilterKind_Linear;
    sampler_desc.address_mode_u = RB_SamplerAddressModeKind_ClampToEdge;
    sampler_desc.address_mode_v = RB_SamplerAddressModeKind_ClampToEdge;
    sampler_desc.address_mode_w = RB_SamplerAddressModeKind_ClampToEdge;
    ctx->sampler_slot = rn_sampler_slot_get_or_create(renderer, &sampler_desc);

    RN_PSOGraphicsDesc pso = {
        .vs_path                = ShaderPathEngine("nk_ui.vert"),
        .fs_path                = ShaderPathEngine("nk_ui.frag"),
        .topology               = RB_PrimitiveTopologyKind_TriangleList,
        .raster_state.cull_mode = RB_CullModeKind_None,
        .color_targets          = { {
            .format = RN_FormatKind_SwapchainColor,
            .blend  = {
                .blend_enabled = true,
                .src_color     = RB_BlendFactorKind_SrcAlpha,
                .dst_color     = RB_BlendFactorKind_OneMinusSrcAlpha,
                .blend_op      = RB_BlendOpKind_Add,
            },
        } },
    };
    ctx->pso = rn_pso_graphics_create(renderer, &pso);

    nk_font_atlas_end(&ctx->font_atlas, nk_handle_id(cast(int)ctx->font_texture.slot), &ctx->tex_null);
    nk_style_set_font(&ctx->nk, &font->handle);
}

internal void
dot_ui_setup(RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module)
{
    RN_RenderGraphPass *pass = rn_render_graph_pass_add(graph, str8("UI"), RN_RenderGraphPassKind_Raster, dot_ui_record, module);
    rn_render_graph_pass_use(pass, blackboard->swapchain, RN_RenderGraphUseKind_ColorTarget);
}

internal void
dot_ui_record(RN_FrameRecordCtx *record, RN_RenderGraph *graph, RN_RenderGraphBlackboard *blackboard, void *module)
{
    RB_CommandList cmd = record->cmd;
    DOT_UICtx       *ctx = dot_ui_ctx(module);

    struct nk_buffer vbuf, ebuf;
    {
        static const struct nk_draw_vertex_layout_element vertex_layout[] = {
            { NK_VERTEX_POSITION, NK_FORMAT_FLOAT,    NK_OFFSETOF(DOT_UIVertex, position) },
            { NK_VERTEX_TEXCOORD, NK_FORMAT_FLOAT,    NK_OFFSETOF(DOT_UIVertex, uv) },
            { NK_VERTEX_COLOR,    NK_FORMAT_R8G8B8A8, NK_OFFSETOF(DOT_UIVertex, col) },
            { NK_VERTEX_LAYOUT_END }
        };

        struct nk_convert_config config = {
            .vertex_layout        = vertex_layout,
            .vertex_size          = sizeof(DOT_UIVertex),
            .vertex_alignment     = NK_ALIGNOF(DOT_UIVertex),
            .tex_null             = ctx->tex_null,
            .circle_segment_count = 22,
            .curve_segment_count  = 22,
            .arc_segment_count    = 22,
            .global_alpha         = 1.0f,
            .shape_AA             = NK_ANTI_ALIASING_ON,
            .line_AA              = NK_ANTI_ALIASING_ON,
        };

        nk_buffer_init_fixed(&vbuf, ctx->vertex_buf, DOT_UI_VERTEX_BUFFER_SIZE);
        nk_buffer_init_fixed(&ebuf, ctx->index_buf,  DOT_UI_ELEMENT_BUFFER_SIZE);
        nk_convert(&ctx->nk, &ctx->cmds, &vbuf, &ebuf, &config);
    }
    if(vbuf.allocated == 0 || ebuf.allocated == 0){
        return;
    }
    RB_GpuRange vertices = rn_frame_push_data(record, ctx->vertex_buf, cast(i64)vbuf.allocated);
    RB_GpuRange indices  = rn_frame_push_data(record, ctx->index_buf,  cast(i64)ebuf.allocated);

    i32x2 extent  = blackboard->extent;
    u32 ui_width  = cast(u32)DOT_MAX(ctx->window_size.x, 1);
    u32 ui_height = cast(u32)DOT_MAX(ctx->window_size.y, 1);
    // Nuklear works in window units; the framebuffer may be larger on scaled outputs.
    f32 fb_scale_x = cast(f32)extent.x / cast(f32)ui_width;
    f32 fb_scale_y = cast(f32)extent.y / cast(f32)ui_height;

    RB_RenderingDesc desc = {0};
    desc.extent = extent;
    desc.color_attachments[0].view     = rn_render_graph_render_view(graph, blackboard->swapchain);
    desc.color_attachments[0].load_op  = RB_LoadOpKind_Load;
    desc.color_attachments[0].store_op = RB_StoreOpKind_Store;
    rb_cmd_list_render_pass_begin(cmd, &desc, RB_RenderingBit_None);
    rn_bind_pso(cmd, ctx->pso);

    UI_RenderRoot root = {0};
    root.scale        = (f32x2){ .x = 2.0f / cast(f32)ui_width, .y = 2.0f / cast(f32)ui_height };
    root.translate    = (f32x2){ .x = -1.0f, .y = -1.0f };
    root.vertices     = vertices.gpu;
    root.sampler_slot = ctx->sampler_slot;

    u32 first_index = 0;
    const struct nk_draw_command *draw_cmd;
    nk_draw_foreach(draw_cmd, &ctx->nk, &ctx->cmds){
        if(!draw_cmd->elem_count){ continue; }

        f32 x0 = DOT_CLAMP(draw_cmd->clip_rect.x * fb_scale_x, 0.0f, cast(f32)extent.x);
        f32 y0 = DOT_CLAMP(draw_cmd->clip_rect.y * fb_scale_y, 0.0f, cast(f32)extent.y);
        f32 x1 = DOT_CLAMP((draw_cmd->clip_rect.x + draw_cmd->clip_rect.w) * fb_scale_x, 0.0f, cast(f32)extent.x);
        f32 y1 = DOT_CLAMP((draw_cmd->clip_rect.y + draw_cmd->clip_rect.h) * fb_scale_y, 0.0f, cast(f32)extent.y);
        b32 scissor_has_area = x1 > x0 && y1 > y0;
        if(scissor_has_area){
            rb_cmd_list_set_scissor(cmd, (RB_Extent2D16){ .x = cast(i16)x0, .y = cast(i16)y0, .w = cast(u16)(x1 - x0), .h = cast(u16)(y1 - y0) });
            root.texture_slot = cast(RN_TextureSlot)draw_cmd->texture.id;
            RB_GpuRange root_range = rn_frame_push(record, root);
            rb_cmd_list_draw_indexed(cmd, root_range.gpu, indices, RB_IndexKind_U16, draw_cmd->elem_count, 1, first_index, 0, 0);
        }
        first_index += draw_cmd->elem_count;
    }

    rb_cmd_list_render_pass_end(cmd);
}

////////////////////////////////////////////////////////////////
/// DOT_UI_FUNCTIONS

internal DOT_UICtx*
dot_ui_ctx(DOT_UI *ui)
{
    return(cast(DOT_UICtx*)ui->backend);
}

internal void
dot_ui_init(DOT_UI *ui, Arena *arena, RN_RenderCtx *renderer)
{
    DOT_UICtx *ctx = push_struct(arena, DOT_UICtx);
    ui->backend = ctx;

    nk_init_default(&ctx->nk, NULL);
    ctx->nk.clip.copy     = dot_ui_clipboard_copy;
    ctx->nk.clip.paste    = dot_ui_clipboard_paste;
    ctx->nk.clip.userdata = nk_handle_ptr(0);

    dot_ui_views_init(ctx, arena);
    dot_ui_render_init(ctx, renderer);

    ctx->demo_bg       = (struct nk_colorf){ .r = 0.10f, .g = 0.18f, .b = 0.24f, .a = 1.0f };
    ctx->demo_property = 20;
}

internal void
dot_ui_shutdown(DOT_UI *ui, RN_RenderCtx *renderer)
{
    DOT_UICtx *ctx = dot_ui_ctx(ui);
    rn_pso_destroy(renderer, ctx->pso);
    rn_texture_destroy(renderer, ctx->font_texture);
    nk_font_atlas_clear(&ctx->font_atlas);
    nk_buffer_free(&ctx->cmds);
    nk_free(&ctx->nk);
}

internal void
dot_ui_register(RN_PassList *passes, DOT_UI *ui)
{
    RN_Pass pass = {
        .name   = str8_lit("UI"),
        .stage  = RN_PassStageKind_UI,
        .setup  = dot_ui_setup,
        .module = ui,
    };
    rn_pass_register(passes, &pass);
}

internal void
dot_ui_frame_begin(DOT_UI *ui, DOT_Input *input, i32x2 window_size)
{
    DOT_UICtx *ctx = dot_ui_ctx(ui);
    ctx->window_size = window_size;
    struct nk_context *nk = &ctx->nk;
    b8 *keys = input->key_down;

    nk_input_begin(nk);

    for(u32 i = 0; i < input->text_len; ++i){
        nk_input_unicode(nk, input->text[i]);
    }

    nk_input_key(nk, NK_KEY_DEL,         keys[DOT_KeyKind_Delete]);
    nk_input_key(nk, NK_KEY_ENTER,       keys[DOT_KeyKind_Return]);
    nk_input_key(nk, NK_KEY_TAB,         keys[DOT_KeyKind_Tab]);
    nk_input_key(nk, NK_KEY_BACKSPACE,   keys[DOT_KeyKind_Backspace]);
    nk_input_key(nk, NK_KEY_UP,          keys[DOT_KeyKind_Up]);
    nk_input_key(nk, NK_KEY_DOWN,        keys[DOT_KeyKind_Down]);
    nk_input_key(nk, NK_KEY_LEFT,        keys[DOT_KeyKind_Left]);
    nk_input_key(nk, NK_KEY_RIGHT,       keys[DOT_KeyKind_Right]);
    nk_input_key(nk, NK_KEY_SHIFT,       keys[DOT_KeyKind_ShiftL] || keys[DOT_KeyKind_ShiftR]);
    nk_input_key(nk, NK_KEY_SCROLL_UP,   0);
    nk_input_key(nk, NK_KEY_SCROLL_DOWN, 0);

    b32 ctrl = keys[DOT_KeyKind_ControlL] || keys[DOT_KeyKind_ControlR];
    nk_input_key(nk, NK_KEY_COPY,            ctrl && keys[DOT_KeyKind_C]);
    nk_input_key(nk, NK_KEY_PASTE,           ctrl && keys[DOT_KeyKind_V]);
    nk_input_key(nk, NK_KEY_CUT,             ctrl && keys[DOT_KeyKind_X]);
    nk_input_key(nk, NK_KEY_TEXT_UNDO,       ctrl && keys[DOT_KeyKind_Z]);
    nk_input_key(nk, NK_KEY_TEXT_REDO,       ctrl && keys[DOT_KeyKind_Y]);
    nk_input_key(nk, NK_KEY_TEXT_SELECT_ALL, ctrl && keys[DOT_KeyKind_A]);
    nk_input_key(nk, NK_KEY_TEXT_WORD_LEFT,  ctrl && keys[DOT_KeyKind_Left]);
    nk_input_key(nk, NK_KEY_TEXT_WORD_RIGHT, ctrl && keys[DOT_KeyKind_Right]);
    nk_input_key(nk, NK_KEY_TEXT_LINE_START, keys[DOT_KeyKind_Home]);
    nk_input_key(nk, NK_KEY_TEXT_LINE_END,   keys[DOT_KeyKind_End]);

    i32 mx = input->mouse_pos.x;
    i32 my = input->mouse_pos.y;
    nk_input_motion(nk, mx, my);

    if(input->mouse_pressed[DOT_MouseButtonKind_Left]){
        u64 now_ns          = os_time_ns();
        f64 now_ms          = cast(f64)now_ns / cast(f64)MS_TO_NS(1);
        f64 since_last_ms   = now_ms - ctx->last_left_click_ms;
        b32 is_double_click = since_last_ms > cast(f64)DOT_UI_DOUBLE_CLICK_MIN_MS && since_last_ms < cast(f64)DOT_UI_DOUBLE_CLICK_MAX_MS;
        if(is_double_click){
            ctx->double_clicked_this_frame = nk_true;
            ctx->double_click_pos = nk_vec2((f32)mx, (f32)my);
        }
        ctx->last_left_click_ms = now_ms;
    }else{
        ctx->double_clicked_this_frame = nk_false;
    }

    nk_input_button(nk, NK_BUTTON_DOUBLE, (int)ctx->double_click_pos.x, (int)ctx->double_click_pos.y, cast(nk_bool)ctx->double_clicked_this_frame);
    nk_input_button(nk, NK_BUTTON_LEFT,   mx, my, input->mouse_down[DOT_MouseButtonKind_Left]);
    nk_input_button(nk, NK_BUTTON_MIDDLE, mx, my, input->mouse_down[DOT_MouseButtonKind_Middle]);
    nk_input_button(nk, NK_BUTTON_RIGHT,  mx, my, input->mouse_down[DOT_MouseButtonKind_Right]);

    nk_input_scroll(nk, nk_vec2(input->scroll.x, input->scroll.y));

    nk_input_end(nk);
}

internal void
dot_ui_frame_end(DOT_UI *ui)
{
    DOT_UICtx *ctx = dot_ui_ctx(ui);
    nk_buffer_clear(&ctx->cmds);
    nk_clear(&ctx->nk);
}

void
dot_ui_stats(DOT_UI *ui, i32x2 window_size, f64 fps, f64 frame_ms)
{
    struct nk_context *nk = &dot_ui_ctx(ui)->nk;
    f32 width  = 150.0f;
    f32 height = 34.0f;
    struct nk_rect rect = nk_rect(cast(f32)window_size.x - width - 10.0f, 10.0f, width, height);
    if(nk_begin(nk, "FPS", rect, NK_WINDOW_NO_INPUT | NK_WINDOW_NO_SCROLLBAR)){
        nk_window_set_position(nk, "FPS", nk_vec2(rect.x, rect.y));
        char text[64];
        snprintf(text, sizeof(text), "%.0f fps  %.2f ms", fps, frame_ms);
        nk_layout_row_dynamic(nk, 20, 1);
        nk_label(nk, text, NK_TEXT_RIGHT);
    }
    nk_end(nk);
}

void
dot_ui_demo(DOT_UI *ui)
{
    DOT_UICtx *ctx = dot_ui_ctx(ui);
    struct nk_context *nk = &ctx->nk;
    enum { EASY, HARD };
    if(nk_begin(nk, "Demo", nk_rect(50, 50, 230, 250),
            NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE |
            NK_WINDOW_MINIMIZABLE | NK_WINDOW_TITLE)){
        nk_layout_row_static(nk, 30, 80, 1);
        if(nk_button_label(nk, "button")){
            fprintf(stdout, "button pressed\n");
        }

        nk_layout_row_dynamic(nk, 30, 2);
        if(nk_option_label(nk, "easy", ctx->demo_option == EASY)){ ctx->demo_option = EASY; }
        if(nk_option_label(nk, "hard", ctx->demo_option == HARD)){ ctx->demo_option = HARD; }

        nk_layout_row_dynamic(nk, 25, 1);
        nk_property_int(nk, "Compression:", 0, &ctx->demo_property, 100, 10, 1);

        nk_layout_row_dynamic(nk, 20, 1);
        nk_label(nk, "background:", NK_TEXT_LEFT);
        nk_layout_row_dynamic(nk, 25, 1);
        struct nk_colorf *bg = &ctx->demo_bg;
        if(nk_combo_begin_color(nk, nk_rgb_cf(*bg), nk_vec2(nk_widget_width(nk), 400))){
            nk_layout_row_dynamic(nk, 120, 1);
            *bg = nk_color_picker(nk, *bg, NK_RGBA);
            nk_layout_row_dynamic(nk, 25, 1);
            bg->r = nk_propertyf(nk, "#R:", 0, bg->r, 1.0f, 0.01f, 0.005f);
            bg->g = nk_propertyf(nk, "#G:", 0, bg->g, 1.0f, 0.01f, 0.005f);
            bg->b = nk_propertyf(nk, "#B:", 0, bg->b, 1.0f, 0.01f, 0.005f);
            bg->a = nk_propertyf(nk, "#A:", 0, bg->a, 1.0f, 0.01f, 0.005f);
            nk_combo_end(nk);
        }
    }
    nk_end(nk);
}

void
dot_ui_settings(DOT_UI *ui)
{
    DOT_UICtx *ctx = dot_ui_ctx(ui);
    struct nk_context *nk = &ctx->nk;
    Scratch s = scratch_begin(0,0);
    HashMapIter it = {0};
    int scope_id = 0;
    for(DOT_SettingScope *scope = hm_iter_next(&g_settings->setting_scopes, &it); scope; scope = hm_iter_next(&g_settings->setting_scopes, &it)){
        char *scope_label = dot_ui_label_from_string8(s.arena, scope->scope_name);
        if(nk_tree_push_id(nk, NK_TREE_NODE, scope_label, NK_MINIMIZED, scope_id++)){
            for(DOT_Setting *setting = scope->first_setting; setting; setting = setting->next){
                RFL_Any value = rfl_any_from_type(setting->type_def, setting->data);
                char *name = dot_ui_label_from_string8(s.arena, setting->setting_name);
                if(setting->boot_only){
                    nk_layout_row_dynamic(nk, DOT_UI_ROW_HEIGHT, 2);
                    nk_label(nk, name, NK_TEXT_LEFT);
                    nk_label_colored(nk, str8_fmt(s.arena, "{}", fmt_str8(rfl_string8_from_any(s.arena, value))).cstr, NK_TEXT_LEFT, nk_rgb(140, 140, 140));
                }else{
                    dot_ui_view_any(ctx, name, value);
                }
            }
            nk_tree_pop(nk);
        }
    }
    scratch_end(s);
}

b32
dot_ui_push_window(DOT_UI *ui, String8 title, f32 x, f32 y, f32 width, f32 height)
{
    struct nk_context *nk = &dot_ui_ctx(ui)->nk;
    Scratch s = scratch_begin(0,0);
    nk_flags flags = NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE | NK_WINDOW_MINIMIZABLE | NK_WINDOW_TITLE;
    b32 open = nk_begin(nk, str8_fmt(s.arena, "{}", fmt_str8(title)).cstr, nk_rect(x, y, width, height), flags) != 0;
    scratch_end(s);
    if(!open){
        nk_end(nk);
    }
    return(open);
}

void
dot_ui_pop_window(DOT_UI *ui)
{
    nk_end(&dot_ui_ctx(ui)->nk);
}

void
dot_ui_value(DOT_UI *ui, String8 label, RFL_Any value)
{
    Scratch s = scratch_begin(0,0);
    dot_ui_view_any(dot_ui_ctx(ui), dot_ui_label_from_string8(s.arena, label), value);
    scratch_end(s);
}

// The label is the tree's hash, so each scope title keeps its own open state
b32
dot_ui_push_scope(DOT_UI *ui, String8 label, b32 open)
{
    struct nk_context *nk = &dot_ui_ctx(ui)->nk;
    Scratch s = scratch_begin(0,0);
    enum nk_collapse_states state = open ? NK_MAXIMIZED : NK_MINIMIZED;
    b32 result = nk_tree_push_hashed(nk, NK_TREE_TAB, str8_fmt(s.arena, "{}", fmt_str8(label)).cstr, state, label.cstr, cast(int)label.size, 0) != 0;
    scratch_end(s);
    return(result);
}

void
dot_ui_pop_scope(DOT_UI *ui)
{
    nk_tree_pop(&dot_ui_ctx(ui)->nk);
}

void
dot_ui_inspect(DOT_UI *ui, RFL_Any value)
{
    dot_ui_view_inspect(dot_ui_ctx(ui), value);
}
