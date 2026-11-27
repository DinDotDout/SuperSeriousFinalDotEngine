#ifndef MODEL_SHARED_H
#define MODEL_SHARED_H

#include "game/shaders/sun_shared.h"

ReflectEnum(u32, DOT_PBRTextureKind, {
    DOT_PBRTextureKind_Diffuse,
    DOT_PBRTextureKind_Normal,
    DOT_PBRTextureKind_Roughness,
    DOT_PBRTextureKind_Occlusion,
    DOT_PBRTextureKind_Emissive,
    DOT_PBRTextureKind_Count,
});

ReflectEnum(u32, DOT_MaterialFeatureFlags, {
    DOT_MaterialFeatureBit_ColorTexture     = 1 << 0,
    DOT_MaterialFeatureBit_NormalTexture    = 1 << 1,
    DOT_MaterialFeatureBit_RoughnessTexture = 1 << 2,
    DOT_MaterialFeatureBit_OcclusionTexture = 1 << 3,
    DOT_MaterialFeatureBit_EmissiveTexture  = 1 << 4,
});

Reflect(DOT_MaterialGpu, {
    f32x4 base_color_factor;
    f32x3 emissive_factor;
    f32   metallic_factor;
    f32   roughness_factor;
    f32   occlusion_factor;
    u32   flags;
    RN_TextureSlot tex_slots[DOT_PBRTextureKind_Count];
    u32            sampler_slots[DOT_PBRTextureKind_Count];
});

Reflect(DOT_ShadowGpu, {
    f32x4x4        light_view_proj;
    RN_TextureSlot shadow_slot;
    u32     map_size;
    u32     enabled;
    f32     depth_bias;
    f32     normal_offset;
});

Reflect(DOT_ModelRoot, {
    f32x4x4       mvp;
    f32x4x4       world;
    RB_GpuPtr(f32x3)           position_addr;
    RB_GpuPtr(f32x3)           normal_addr;
    RB_GpuPtr(f32x2)           texcoord_addr;
    RB_GpuPtr(DOT_MaterialGpu) material_addr;
    RB_GpuPtr(DOT_SunLight)    sun_addr;
    RB_GpuPtr(DOT_ShadowGpu)   shadow_addr;
});

#ifndef DOT_SHADER
typedef enum DOT_ModelPipelineKind
{
    DOT_ModelPipelineKind_Lit,
    DOT_ModelPipelineKind_Shadow,
    DOT_ModelPipelineKind_Count,
}DOT_ModelPipelineKind;

global read_only RN_PipelineDesc dot_model_pipeline_descs[DOT_ModelPipelineKind_Count] = {
    [DOT_ModelPipelineKind_Lit] = {
        .vs_path       = str8_lit("model_bda.vert"),
        .fs_path       = str8_lit("model_bda.frag"),
        .pso_desc      = {
            .topology               = RB_PrimitiveTopologyKind_TriangleList,
            .raster_state.cull_mode = RB_CullModeKind_Back,
            .debug_name             = str8_lit("Model"),
        },
        .color_targets = { RN_TargetKind_Hdr },
        .depth_target  = RN_TargetKind_Depth,
    },
    [DOT_ModelPipelineKind_Shadow] = {
        .vs_path       = str8_lit("model_bda.vert"),
        .pso_desc      = {
            .topology               = RB_PrimitiveTopologyKind_TriangleList,
            .raster_state.cull_mode = RB_CullModeKind_None,
            .debug_name             = str8_lit("Sun shadow"),
        },
        .depth_target  = RN_TargetKind_Depth,
    },
};
#endif // !DOT_SHADER

#endif // !MODEL_SHARED_H
