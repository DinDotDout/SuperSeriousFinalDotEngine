#ifndef MIP_DOWNSAMPLE_SHARED_H
#define MIP_DOWNSAMPLE_SHARED_H

#define RN_MIP_DOWNSAMPLE_GROUP_DIM 8

ReflectEnum(u32, RN_MipDownsampleKind,
{
    RN_MipDownsampleKind_Unorm,
    RN_MipDownsampleKind_Srgb,
    RN_MipDownsampleKind_Normal,
});

Reflect(RN_MipDownsampleRoot,
{
    RB_GpuPtr(u32)       src;
    RB_GpuPtr(u32)       dst;
    u32                  src_width;
    u32                  src_height;
    u32                  dst_width;
    u32                  dst_height;
    RN_MipDownsampleKind kind;
});

#endif // !MIP_DOWNSAMPLE_SHARED_H
