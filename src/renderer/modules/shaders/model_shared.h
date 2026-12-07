#ifndef MODEL_SHARED_H
#define MODEL_SHARED_H

#include "renderer/modules/shaders/sun_shared.h"

ReflectEnum(u32, RN_PBRTextureKind, {
    RN_PBRTextureKind_Diffuse,
    RN_PBRTextureKind_Normal,
    RN_PBRTextureKind_Roughness,
    RN_PBRTextureKind_Occlusion,
    RN_PBRTextureKind_Emissive,
    RN_PBRTextureKind_Count,
});

ReflectEnum(u32, RN_MaterialFeatureFlags, {
    RN_MaterialFeatureBit_ColorTexture     = 1 << 0,
    RN_MaterialFeatureBit_NormalTexture    = 1 << 1,
    RN_MaterialFeatureBit_RoughnessTexture = 1 << 2,
    RN_MaterialFeatureBit_OcclusionTexture = 1 << 3,
    RN_MaterialFeatureBit_EmissiveTexture  = 1 << 4,
});

Reflect(RN_MaterialData, {
    f32x4                   base_color_factor;
    f32x3                   emissive_factor;
    f32                     metallic_factor;
    f32                     roughness_factor;
    f32                     occlusion_factor;
    RN_MaterialFeatureFlags feature_flags;
    RN_TextureSlot          texture_slots[RN_PBRTextureKind_Count];
    RN_SamplerSlot          sampler_slots[RN_PBRTextureKind_Count];
});

Reflect(RN_ShadowMapSampling, {
    f32x4x4        light_clip_from_world;
    RN_TextureSlot shadow_slot;
    u32     map_size;
    u32     enabled;
    f32     depth_bias;
    f32     normal_offset;
});

Reflect(RN_ModelRoot, {
    f32x4x4       clip_from_model;
    f32x4x4       world_from_model;
    RB_GpuPtr(f32x3)           positions;
    RB_GpuPtr(f32x3)           normals;
    RB_GpuPtr(f32x2)           texcoords;
    RB_GpuPtr(RN_MaterialData) material;

    RB_GpuPtr(RN_SunLight)          sun_data;
    RB_GpuPtr(RN_ShadowMapSampling) shadow_map_sampling;
});

#endif // !MODEL_SHARED_H
