#ifndef TRIANGLE_SHARED_H
#define TRIANGLE_SHARED_H

Reflect(TriangleVertex, {
    f32x3 position;
    f32x3 color;
});

Reflect(TriangleRoot, {
    f32x4x4                   mvp;
    RB_GpuPtr(TriangleVertex) vertex_addr;
});

#ifndef DOT_SHADER
typedef enum DOT_TrianglePipelineKind
{
    DOT_TrianglePipelineKind_Triangle,
    DOT_TrianglePipelineKind_Cube,
    DOT_TrianglePipelineKind_Count,
}DOT_TrianglePipelineKind;

global read_only RN_PipelineDesc dot_triangle_pipeline_descs[DOT_TrianglePipelineKind_Count] = {
    [DOT_TrianglePipelineKind_Triangle] = {
        .vs_path       = str8_lit("triangle.vert"),
        .fs_path       = str8_lit("triangle.frag"),
        .pso_desc      = {
            .topology   = RB_PrimitiveTopologyKind_TriangleList,
            .debug_name = str8_lit("Triangle"),
        },
        .color_targets = { RN_TargetKind_Hdr },
        .depth_target  = RN_TargetKind_Depth,
    },
    [DOT_TrianglePipelineKind_Cube] = {
        .vs_path       = str8_lit("triangle.vert"),
        .fs_path       = str8_lit("triangle.frag"),
        .pso_desc      = {
            .topology               = RB_PrimitiveTopologyKind_TriangleList,
            .raster_state.cull_mode = RB_CullModeKind_Back,
            .debug_name             = str8_lit("Cube"),
        },
        .color_targets = { RN_TargetKind_Hdr },
        .depth_target  = RN_TargetKind_Depth,
    },
};
#endif // !DOT_SHADER

#endif // !TRIANGLE_SHARED_H
