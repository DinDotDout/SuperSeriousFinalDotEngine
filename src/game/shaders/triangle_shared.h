#ifndef TRIANGLE_SHARED_H
#define TRIANGLE_SHARED_H

Reflect(TriangleVertex, {
    f32x3 position;
    f32x3 color;
});

Reflect(TriangleRoot, {
    f32x4x4                   mvp;
    RB_GpuPtr(TriangleVertex) vertices;
});

#ifndef DOT_SHADER_CODE
typedef enum DOT_TrianglePSOKind
{
    DOT_TrianglePSOKind_Triangle,
    DOT_TrianglePSOKind_Cube,
    DOT_TrianglePSOKind_Count,
}DOT_TrianglePSOKind;

global read_only RN_PSOGraphicsDesc dot_triangle_pso_descs[DOT_TrianglePSOKind_Count] = {
    [DOT_TrianglePSOKind_Triangle] = {
        .vs_path       = ShaderPathGame("triangle.vert"),
        .fs_path       = ShaderPathGame("triangle.frag"),
        .topology      = RB_PrimitiveTopologyKind_TriangleList,
        .color_targets = { {.format = RN_FormatKind_OutputColor} },
        .depth_format  = RN_FormatKind_DepthStencil,
        .debug_name    = str8_lit("Triangle"),
    },
    [DOT_TrianglePSOKind_Cube] = {
        .vs_path                = ShaderPathGame("triangle.vert"),
        .fs_path                = ShaderPathGame("triangle.frag"),
        .topology               = RB_PrimitiveTopologyKind_TriangleList,
        .raster_state.cull_mode = RB_CullModeKind_Back,
        .color_targets          = { {.format = RN_FormatKind_OutputColor} },
        .depth_format           = RN_FormatKind_DepthStencil,
        .debug_name             = str8_lit("Cube"),
    },
};
#endif // !DOT_SHADER_CODE

#endif // !TRIANGLE_SHARED_H
