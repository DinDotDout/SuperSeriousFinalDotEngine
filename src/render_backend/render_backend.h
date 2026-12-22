#ifndef RB_DEVICE_H
#define RB_DEVICE_H

////////////////////////////////////////////////////////////////
/// RB_HANDLES

// A handle is a pointer to a backend object with the backend's RB_BackendKind in its low bits.
// Backend objects are at least 8 byte aligned, rb_handle_tag asserts it
enum
{
    RB_HANDLE_TAG_BITS = 3,
    RB_HANDLE_TAG_MASK = (1 << RB_HANDLE_TAG_BITS) - 1,
};

#define RB_HANDLE_DEFINE(object) typedef struct{ u64 h; }object;
#define RB_HANDLE_PTR(handle)    ((handle).h & ~cast(u64)RB_HANDLE_TAG_MASK)
#define RB_HANDLE_VALID(handle)  (RB_HANDLE_PTR(handle) != 0)
#define RB_HANDLE_EQUALS(a, b)   ((a).h == (b).h)

RB_HANDLE_DEFINE(RB_Device);
RB_HANDLE_DEFINE(RB_Texture);
RB_HANDLE_DEFINE(RB_PSO);
RB_HANDLE_DEFINE(RB_CommandAllocator);
RB_HANDLE_DEFINE(RB_CommandList);
RB_HANDLE_DEFINE(RB_RenderView);
RB_HANDLE_DEFINE(RB_TimelineSemaphore);
RB_HANDLE_DEFINE(RB_GpuHeap);
RB_HANDLE_DEFINE(RB_TextureHeap);

////////////////////////////////////////////////////////////////
/// RB_MEMORY

typedef u64 RB_GpuAddress;

typedef struct RB_GpuRange
{
    RB_GpuAddress gpu;
    i64           size;
}RB_GpuRange;

// GPU heap base addresses, GPU and CPU, are aligned to this so 16-byte loads/stores never straddle
enum { RB_GPU_HEAP_ALIGN = 16 };

typedef enum RB_MemoryKind
{
    RB_MemoryKind_GpuOnly,
    RB_MemoryKind_CpuToGpu, // CPU writes, GPU reads it in place (per-frame roots); prefers VRAM through BAR
    RB_MemoryKind_Staging,  // CPU writes, GPU only copies from it into GpuOnly memory; system RAM
    RB_MemoryKind_Readback,
    RB_MemoryKind_TextureDescriptorHeap,
    RB_MemoryKind_SamplerDescriptorHeap,
}RB_MemoryKind;

typedef enum RB_TextureDescriptorKind
{
    RB_TextureDescriptorKind_Sampled,
    RB_TextureDescriptorKind_Storage,
}RB_TextureDescriptorKind;

typedef enum RB_TextureAspectKind
{
    RB_TextureAspectKind_Auto, // color, or depth before stencil
    RB_TextureAspectKind_Color,
    RB_TextureAspectKind_Depth,
    RB_TextureAspectKind_Stencil,
}RB_TextureAspectKind;

ReflectEnum(u32, RB_FormatKind,
{
    RB_FormatKind_None,

    RB_FormatKind_R8_Srgb,              // SRGB
    RB_FormatKind_Rg8_Srgb,
    RB_FormatKind_Rgba8_Srgb,
    RB_FormatKind_Bgra8_Srgb,

    RB_FormatKind_Rgba4_Unorm,          // Packed Unorm
    RB_FormatKind_R5g5b5a1_Unorm,
    RB_FormatKind_R5g6b5_Unorm,

    RB_FormatKind_R8_Unorm,             // Unorm
    RB_FormatKind_Rg8_Unorm,
    RB_FormatKind_Rgba8_Unorm,
    RB_FormatKind_Bgra8_Unorm,
    RB_FormatKind_R16_Unorm,
    RB_FormatKind_Rg16_Unorm,
    RB_FormatKind_Rgba16_Unorm,

    RB_FormatKind_R8_Uint,              // Uint
    RB_FormatKind_Rg8_Uint,
    RB_FormatKind_Rgba8_Uint,
    RB_FormatKind_Bgra8_Uint,
    RB_FormatKind_R16_Uint,
    RB_FormatKind_Rg16_Uint,
    RB_FormatKind_Rgba16_Uint,
    RB_FormatKind_R32_Uint,
    RB_FormatKind_Rg32_Uint,
    RB_FormatKind_Rgb32_Uint,
    RB_FormatKind_Rgba32_Uint,

    RB_FormatKind_R16_Float,             // Float
    RB_FormatKind_Rg16_Float,
    RB_FormatKind_Rgba16_Float,
    RB_FormatKind_R32_Float,
    RB_FormatKind_Rg32_Float,
    RB_FormatKind_Rgb32_Float,
    RB_FormatKind_Rgba32_Float,

    RB_FormatKind_Rgb10a2_Unorm,        // Special
    RB_FormatKind_Rg11b10_Float,        // Fast Hdr

    RB_FormatKind_D16_Unorm,            // Depth Stencil
    RB_FormatKind_D24_Unorm_S8_Uint,
    RB_FormatKind_D32_Float,
    RB_FormatKind_S8_Uint,
    RB_FormatKind_D32_Float_S8_Uint,

    RB_FormatKind_Eac_Rg,               // Compressed
    RB_FormatKind_Astc_4X4_Srgb,
    RB_FormatKind_Astc_4X4_Unorm,
    RB_FormatKind_Bc3_Srgb,
    RB_FormatKind_Bc3_Unorm,
    RB_FormatKind_Bc5_Rg,
    RB_FormatKind_Bc6h_UFloat,
    RB_FormatKind_Bc6h_SFloat,
    RB_FormatKind_Bc7_Srgb,
    RB_FormatKind_Bc7_Unorm,

    RB_FormatKind_Count,
});

////////////////////////////////////////////////////////////////
/// RB_TEXTURE

ReflectEnum(u32, RB_TextureDimensionKind,
{
    RB_TextureDimensionKind_2D,
    RB_TextureDimensionKind_1D,
    RB_TextureDimensionKind_3D,
    RB_TextureDimensionKind_Array2D,
    RB_TextureDimensionKind_Cube,
    RB_TextureDimensionKind_CubeArray,
});

typedef u8 RB_TextureFormatFlags;
enum
{
    RB_TextureFormatBit_None         = 0,
    RB_TextureFormatBit_Compressed   = DOT_BIT(0),
    RB_TextureFormatBit_Srgb         = DOT_BIT(1),
    RB_TextureFormatBit_Depth        = DOT_BIT(2),
    RB_TextureFormatBit_Stencil      = DOT_BIT(3),
};

typedef u8 RB_TextureUsageFlags;
enum
{
    RB_TextureUsageBit_Default       = 0,
    RB_TextureUsageBit_RenderTarget  = DOT_BIT(0),
    RB_TextureUsageBit_Compute       = DOT_BIT(1),
};

typedef struct RB_TextureFormatInfo
{
    u8 block_size;
    u8 channel_count;
    RB_TextureFormatFlags format_flags;
}RB_TextureFormatInfo;

typedef struct RB_TextureDesc
{
    RB_TextureDimensionKind dimension_kind;
    RB_FormatKind format_kind;
    RB_TextureUsageFlags texture_usage_flags;
    u16 width; // = 1;
    u16 height; // = 1;
    u16 depth; // = 1;
    u16 array_layers; // = 1;
    u8 mip_levels; // = 1; // 0 will auto generate
    b8 is_format_mutable; // descriptors may use any compatible format, at the cost of possibly losing compression
    String8 debug_name;
}RB_TextureDesc;

typedef struct RB_TextureCopyDesc
{
    u32 mip_level;
    u32 slice;
    i32x3 offset;
    i32x3 extent;
}RB_TextureCopyDesc;

typedef struct RB_RenderViewDesc
{
    u32 mip_level;
    u32 slice;
}RB_RenderViewDesc;

typedef struct RB_TextureDescriptorDesc
{
    RB_FormatKind        format_kind; // None keeps the texture's format
    RB_TextureAspectKind aspect_kind;
    u32 base_mip;
    u32 mip_count;   // 0 = every remaining mip
    u32 base_layer;
    u32 layer_count; // 0 = every remaining layer
}RB_TextureDescriptorDesc;

////////////////////////////////////////////////////////////////
/// RB_SAMPLER

typedef enum RB_CompareOpKind
{
    RB_CompareOpKind_Always,
    RB_CompareOpKind_Never,
    RB_CompareOpKind_Less,
    RB_CompareOpKind_Equal,
    RB_CompareOpKind_LessOrEqual,
    RB_CompareOpKind_Greater,
    RB_CompareOpKind_NotEqual,
    RB_CompareOpKind_GreaterOrEqual,
}RB_CompareOpKind;

ReflectEnum(u32, RB_SamplerFilterKind,
{
    RB_SamplerFilterKind_Nearest,
    RB_SamplerFilterKind_Linear,
    RB_SamplerFilterKind_Cubic,
});

ReflectEnum(u32, RB_SamplerMipmapFilterKind,
{
    RB_SamplerMipmapFilterKind_Nearest,
    RB_SamplerMipmapFilterKind_Linear,
});

ReflectEnum(u32, RB_SamplerAddressModeKind,
{
    RB_SamplerAddressModeKind_Repeat,
    RB_SamplerAddressModeKind_MirroredRepeat,
    RB_SamplerAddressModeKind_ClampToEdge,
    RB_SamplerAddressModeKind_ClampToBorder,
    RB_SamplerAddressModeKind_MirrorClampToEdge,
});

typedef struct RB_SamplerDesc
{
    RB_SamplerFilterKind       min_filter;
    RB_SamplerFilterKind       mag_filter;
    RB_SamplerMipmapFilterKind mipmap_filter;

    RB_SamplerAddressModeKind  address_mode_u;
    RB_SamplerAddressModeKind  address_mode_v;
    RB_SamplerAddressModeKind  address_mode_w;
    f32                        max_anisotropy;

    b8               is_compare_enabled; // samples return the compare_op result against the reference value instead of texels
    RB_CompareOpKind compare_op;

    String8 debug_name;
}RB_SamplerDesc;

////////////////////////////////////////////////////////////////
/// RB_PIPELINE

enum
{
    RB_IMAGE_OUTPUTS_MAX = 8, // Maximum number of images/render_targets/fbo attachments usable.
    RB_DEBUG_LABEL_SIZE  = 64,
};

typedef enum RB_ShaderStageKind
{
    RB_ShaderStageKind_None ,
    RB_ShaderStageKind_Vertex,
    RB_ShaderStageKind_Fragment,
    RB_ShaderStageKind_Compute,
    RB_ShaderStageKind_RayGen,
    RB_ShaderStageKind_RayHitAny,
    RB_ShaderStageKind_RayHitClosest,
    RB_ShaderStageKind_RayHitMiss,
    RB_ShaderStageKind_RayHitIntersection,
    RB_ShaderStageKind_Callable,

    RB_ShaderStageKind_Mesh,
    RB_ShaderStageKind_Task,

    RB_ShaderStageKind_TesselationControl,
    RB_ShaderStageKind_TesselationEvaluation,
    RB_ShaderStageKind_Geometry,
    RB_ShaderStageKind_Count,
}RB_ShaderStageKind;

typedef enum RB_FrontFaceSortModeKind
{
    RB_FrontFaceSortModeKind_CounterClockwise,
    RB_FrontFaceSortModeKind_Clockwise,
}RB_FrontFaceSortModeKind;

typedef u8 RB_CullModeKind;
enum{
    RB_CullModeKind_None,
    RB_CullModeKind_Front,
    RB_CullModeKind_Back,
    RB_CullModeKind_FrontAndBack,
};

typedef enum RB_FillModeKind
{
    RB_FillModeKind_Solid,
    RB_FillModeKind_Wireframe,
    RB_FillModeKind_Point,

    RB_FillModeKind_Count,
}RB_FillModeKind;

typedef enum RB_PrimitiveTopologyKind
{
    RB_PrimitiveTopologyKind_TriangleList,
    RB_PrimitiveTopologyKind_TriangleStrip,
    RB_PrimitiveTopologyKind_LineList,
    RB_PrimitiveTopologyKind_PointList,
}RB_PrimitiveTopologyKind;

typedef struct RB_RasterState
{
    RB_CullModeKind cull_mode;

    f32 depth_bias_constant;
    f32 depth_bias_clamp;
    f32 depth_bias_slope;

    RB_FillModeKind fill_mode;
}RB_RasterState;

typedef enum RB_StencilOpKind
{
    RB_StencilOpKind_Keep,
    RB_StencilOpKind_Zero,
    RB_StencilOpKind_Replace,
    RB_StencilOpKind_IncrementAndClamp,
    RB_StencilOpKind_DecrementAndClamp,
    RB_StencilOpKind_Invert,
    RB_StencilOpKind_IncrementAndWrap,
    RB_StencilOpKind_DecrementAndWrap,
}RB_StencilOpKind;

typedef struct RB_StencilState
{
    RB_StencilOpKind fail;
    RB_StencilOpKind pass;
    RB_StencilOpKind depth_fail;

    RB_CompareOpKind compare_op;

    u32 compare_mask;
    u32 write_mask;
    u32 reference_mask;
}RB_StencilState;

typedef struct RB_DepthStencilState
{
    RB_StencilState front;
    RB_StencilState back;
    RB_CompareOpKind   depth_comparison;
    union{
        struct {
            b8 depth_enable         : 1;
            b8 depth_write_enable   : 1;
            b8 stencil_enable       : 1;
        };
        u8 depth_stencil_bits;
    };
}RB_DepthStencilState;

typedef enum RB_BlendFactorKind
{
    RB_BlendFactorKind_Zero,
    RB_BlendFactorKind_One,
    RB_BlendFactorKind_SrcColor,
    RB_BlendFactorKind_OneMinusSrcColor,
    RB_BlendFactorKind_DstColor,
    RB_BlendFactorKind_OneMinusDstColor,
    RB_BlendFactorKind_SrcAlpha,
    RB_BlendFactorKind_OneMinusSrcAlpha,
    RB_BlendFactorKind_DstAlpha,
    RB_BlendFactorKind_OneMinusDstAlpha,
    RB_BlendFactorKind_ConstantColor,
    RB_BlendFactorKind_OneMinusConstantColor,
    RB_BlendFactorKind_ConstantAlpha,
    RB_BlendFactorKind_OneMinusConstantAlpha,
    RB_BlendFactorKind_SrcAlphaSaturate,
    RB_BlendFactorKind_Src1Color,
    RB_BlendFactorKind_OneMinusSrc1Color,
    RB_BlendFactorKind_Src1Alpha,
    RB_BlendFactorKind_OneMinusSrc1Alpha,
}RB_BlendFactorKind;

typedef enum RB_BlendOpKind
{
    RB_BlendOpKind_Add,
    RB_BlendOpKind_Subtract,
    RB_BlendOpKind_ReverseSubtract,
    RB_BlendOpKind_Min,
    RB_BlendOpKind_Max,
}RB_BlendOpKind;

typedef u8 RB_ColorWriteFlags;
enum
{
    RB_ColorWriteBit_Red   = DOT_BIT(0),
    RB_ColorWriteBit_Green = DOT_BIT(1),
    RB_ColorWriteBit_Blue  = DOT_BIT(2),
    RB_ColorWriteBit_Alpha = DOT_BIT(3),
    RB_ColorWriteBit_All = RB_ColorWriteBit_Red
        | RB_ColorWriteBit_Green
        | RB_ColorWriteBit_Blue
        | RB_ColorWriteBit_Alpha
};

typedef struct RB_BlendState
{
    RB_BlendFactorKind src_color;
    RB_BlendFactorKind dst_color;
    RB_BlendOpKind     blend_op;

    RB_BlendFactorKind src_alpha;
    RB_BlendFactorKind dst_alpha;
    RB_BlendOpKind     alpha_blend_op;

    RB_ColorWriteFlags color_write_mask;
    b8 blend_enabled    : 1;
    b8 separate_blend   : 1;
}RB_BlendState;

typedef struct RB_ColorTargetDesc
{
    RB_FormatKind format;
    RB_BlendState blend;
}RB_ColorTargetDesc;

// Code is SPIR-V on Vulkan; empty code omits an optional stage
typedef struct RB_ShaderStage
{
    String8 code;
    String8 entry_point;      // Empty is main
    u32x3   threadgroup_size; // Compute, task and mesh; must match the compiled numthreads
}RB_ShaderStage;

typedef struct RB_PSOGraphicsDesc
{
    RB_ShaderStage vertex;
    RB_ShaderStage fragment; // Empty for depth-only rasterization

    RB_PrimitiveTopologyKind topology;
    RB_RasterState       raster_state;

    RB_ColorTargetDesc   color_targets[RB_IMAGE_OUTPUTS_MAX];

    RB_FormatKind depth_format;   // Invalid = no depth attachment
    RB_FormatKind stencil_format; // Invalid = no stencil attachment
    String8 debug_name;
}RB_PSOGraphicsDesc;

typedef struct RB_PSOMeshDesc
{
    RB_ShaderStage task;     // Empty launches mesh workgroups directly
    RB_ShaderStage mesh;
    RB_ShaderStage fragment; // Empty for depth-only rasterization

    RB_RasterState       raster_state;

    RB_ColorTargetDesc   color_targets[RB_IMAGE_OUTPUTS_MAX];

    RB_FormatKind depth_format;   // Invalid = no depth attachment
    RB_FormatKind stencil_format; // Invalid = no stencil attachment
    String8 debug_name;
}RB_PSOMeshDesc;

typedef struct RB_PSOComputeDesc
{
    RB_ShaderStage compute;
    String8 debug_name;
}RB_PSOComputeDesc;

////////////////////////////////////////////////////////////////
/// RB_RENDER_PASS

typedef enum RB_LoadOpKind
{
    RB_LoadOpKind_Load,
    RB_LoadOpKind_Clear,
    RB_LoadOpKind_DontCare,
}RB_LoadOpKind;

typedef enum RB_StoreOpKind
{
    RB_StoreOpKind_Store,
    RB_StoreOpKind_DontCare,
}RB_StoreOpKind;

typedef struct RB_ColorAttachment
{
    RB_RenderView  view;
    RB_LoadOpKind  load_op;
    RB_StoreOpKind store_op;
    f32x4           clear_color;
}RB_ColorAttachment;

typedef struct RB_DepthAttachment
{
    RB_RenderView  view;
    RB_LoadOpKind  load_op;
    RB_StoreOpKind store_op;
    f32            clear_value;
}RB_DepthAttachment;

typedef struct RB_StencilAttachment
{
    RB_RenderView  view;
    RB_LoadOpKind  load_op;
    RB_StoreOpKind store_op;
    u32            clear_value;
}RB_StencilAttachment;

typedef struct RB_RenderingDesc
{
    i32x2 extent;
    RB_ColorAttachment   color_attachments[RB_IMAGE_OUTPUTS_MAX];
    RB_DepthAttachment   depth_attachment;
    RB_StencilAttachment stencil_attachment;
}RB_RenderingDesc;

typedef u32 RB_RenderingFlags;
enum
{
    RB_RenderingBit_None       = 0,
    RB_RenderingBit_Suspending = DOT_BIT(0),
    RB_RenderingBit_Resuming   = DOT_BIT(1),
};

typedef struct RB_Extent2D16
{
    i16 x, y;
    u16 w,h;
}RB_Extent2D16;

typedef struct RB_Viewport
{
    RB_Extent2D16 viewport_rect;
    f32 min_depth;
    f32 max_depth;
}RB_Viewport;

////////////////////////////////////////////////////////////////
/// RB_DRAW

typedef enum RB_IndexKind
{
    RB_IndexKind_U16,
    RB_IndexKind_U32,
}RB_IndexKind;

typedef struct RB_DrawIndirectArgs
{
    u32 vertex_count;
    u32 instance_count;
    u32 first_vertex;
    u32 first_instance;
}RB_DrawIndirectArgs;

typedef struct RB_DrawIndexedIndirectArgs
{
    u32 index_count;
    u32 instance_count;
    u32 first_index;
    i32 vertex_offset;
    u32 first_instance;
}RB_DrawIndexedIndirectArgs;

typedef struct RB_DispatchIndirectArgs
{
    u32 x, y, z;
}RB_DispatchIndirectArgs;
typedef RB_DispatchIndirectArgs RB_DrawMeshletsIndirectArgs;

////////////////////////////////////////////////////////////////
/// RB_BARRIER

typedef u32 RB_StageFlags;
enum
{
    RB_StageBit_None              = 0,
    RB_StageBit_Indirect          = DOT_BIT(0),
    RB_StageBit_IndexInput        = DOT_BIT(1),
    RB_StageBit_Vertex            = DOT_BIT(2),
    RB_StageBit_Task              = DOT_BIT(3),
    RB_StageBit_Mesh              = DOT_BIT(4),
    RB_StageBit_DepthStencilTests = DOT_BIT(5),
    RB_StageBit_Fragment          = DOT_BIT(6),
    RB_StageBit_ColorOutput       = DOT_BIT(7),
    RB_StageBit_Compute           = DOT_BIT(8),
    RB_StageBit_Transfer          = DOT_BIT(9),
    RB_StageBit_Host              = DOT_BIT(10),
    RB_StageBit_AllCommands       = DOT_BIT(11),
};

typedef u32 RB_AccessFlags;
enum
{
    RB_AccessBit_None              = 0,
    RB_AccessBit_TransferRead      = DOT_BIT(0),
    RB_AccessBit_TransferWrite     = DOT_BIT(1),
    RB_AccessBit_ShaderRead        = DOT_BIT(2),
    RB_AccessBit_ShaderWrite       = DOT_BIT(3),
    RB_AccessBit_ColorRead         = DOT_BIT(4),
    RB_AccessBit_ColorWrite        = DOT_BIT(5),
    RB_AccessBit_DepthStencilRead  = DOT_BIT(6),
    RB_AccessBit_DepthStencilWrite = DOT_BIT(7),
    RB_AccessBit_IndirectRead      = DOT_BIT(8),
    RB_AccessBit_IndexRead         = DOT_BIT(9),
    RB_AccessBit_HostRead          = DOT_BIT(10),
};

////////////////////////////////////////////////////////////////
/// RB_SUBMISSION

enum { RB_QUEUE_PER_KIND_MAX = 8, RB_QUEUE_KIND_COUNT = 3 };

// A queue is a kind plus a local index: RB_QueueKind_Compute + 1 is the second compute queue.
// Each kind owns a block of RB_QUEUE_PER_KIND_MAX indices; kind / RB_QUEUE_PER_KIND_MAX is its block.
// General queues do graphics, compute and copies, and general queue 0 presents
typedef enum RB_QueueKind
{
    RB_QueueKind_General = 0,                         // graphics + compute
    RB_QueueKind_Compute = RB_QUEUE_PER_KIND_MAX * 1,     // compute without graphics
    RB_QueueKind_Copy    = RB_QUEUE_PER_KIND_MAX * 2, // transfer only
    RB_QueueKind_Max     = RB_QUEUE_PER_KIND_MAX * RB_QUEUE_KIND_COUNT,
}RB_QueueKind;

typedef struct RB_TimelinePoint
{
    RB_TimelineSemaphore semaphore;
    u64 value;
}RB_TimelinePoint;

#ifndef RB_TIMESTAMP_CALIBRATION_SAMPLES
#   define RB_TIMESTAMP_CALIBRATION_SAMPLES 8
#endif

typedef struct RB_TimestampCalibration
{
    u64 gpu_ticks;
    u64 cpu_ns;
    b8  valid;
}RB_TimestampCalibration;

typedef struct RB_SubmitDesc
{
    RB_CommandList *command_buffers;
    u32 command_buffer_count;

    RB_TimelinePoint *waits; // GPU waits before any command buffer runs, covering all stages; any queue's timeline
    u32 wait_count;

    u32 queue; // RB_QueueKind + local index, zero is general queue 0; any queue of the allocators' family

    RB_TimelinePoint completion;
}RB_SubmitDesc;

////////////////////////////////////////////////////////////////
/// RB_SWAPCHAIN

ReflectEnum(u32, RB_PresentModeKind, 
{
    RB_PresentModeKind_Immediate,
    RB_PresentModeKind_Fifo,
    RB_PresentModeKind_FifoRelaxed,
    RB_PresentModeKind_Mailbox,
});

ReflectEnum(u32, RB_ColorSpaceKind,
{
    RB_ColorSpaceKind_Srgb,
    RB_ColorSpaceKind_ExtendedSrgbLinear, // scRGB, needs a float swapchain format for HDR
});

// RB_HANDLE_VALID(swapchain) false if minimized - nothing to render this tick
typedef struct RB_SwapchainFrame
{
    RB_RenderView view;
    i32x2 extent;
}RB_SwapchainFrame;

////////////////////////////////////////////////////////////////
/// RB_DEVICE

typedef enum RB_BackendKind
{
    RB_BackendKind_Null, // Headless
    RB_BackendKind_Vk,
    RB_BackendKind_Dx12,
    RB_BackendKind_Count,
    RB_BackendKind_Default = RB_BackendKind_Vk,
}RB_BackendKind;

StaticAssert(RB_BackendKind_Count <= (1 << RB_HANDLE_TAG_BITS), "Every RB_BackendKind has to fit in a handle's tag bits");
StaticAssert(RB_BACKEND_KIND_VK   == RB_BackendKind_Vk,   "RB_BACKEND_KIND_VK must match RB_BackendKind_Vk");
StaticAssert(RB_BACKEND_KIND_DX12 == RB_BackendKind_Dx12, "RB_BACKEND_KIND_DX12 must match RB_BackendKind_Dx12");

// (jd) VK only fallback for devices that cannot use descriptor heap. Renderdoc cannot deal with
// descriptor heap either so we use this to debug on linux
typedef struct RB_BindlessLayout
{
    u32 texture_set;
    u32 texture_binding;
    u32 sampler_set;
    u32 sampler_binding;
}RB_BindlessLayout;

typedef struct RB_DebugMessage RB_DebugMessage;
typedef void RB_DebugMessageProc(RB_DebugMessage *msg, void *user_data);

typedef struct RB_DeviceDesc
{
    u64                permanent_memory_size;

    u32                timestamp_query_max; // Per command buffer; 0 disables rb_cmd_write_timestamp
    u32                frame_overlap;
    u32                general_queue_count; // Requested counts, capped to what the GPU offers; general is at least 1
    u32                compute_queue_count;
    u32                copy_queue_count;
    RB_FormatKind      swapchain_format;
    RB_ColorSpaceKind  swapchain_color_space;
    RB_FormatKind      depth_format;
    RB_FormatKind      output_color_format; // falls back to Rgba16_Float, which every device supports
    RB_PresentModeKind present_mode;
    RB_BindlessLayout  bindless_layout;

    RB_DebugMessageProc *debug_message_proc; // NULL uses rb_debug_message_default
    void                *debug_message_user_data;
}RB_DeviceDesc;

typedef struct RB_DeviceInfo
{
    RB_Device handle;
    RB_BackendKind kind;
    String8 name;
    b8 is_integrated_gpu;
    u32 vendor_id;
    u32 driver_version;
    u32 api_version;
    // u64 total_vram_bytes; // sum of device-local memory heaps; 0 on backends that don't track it

    u64 texture_heap_alignment;
    u64 texture_descriptor_size;
    u64 sampler_descriptor_size;
    RB_FormatKind     swapchain_format;
    RB_ColorSpaceKind swapchain_color_space;
    RB_FormatKind     depth_format;
    RB_FormatKind     output_color_format;
    f32 timestamp_period_ns;

    b8  has_mesh_shaders;
    b8  has_descriptor_heap;
    b8  has_texture_compression_bc;

    u32   general_queue_count;
    u32   compute_queue_count;
    u32   copy_queue_count;
    u32x3 copy_texture_granularity; // Copy-queue texture copies align to these texel blocks, except at mip edges; zero = whole mips only

    b8 has_general_queue_timestamps;
    b8 has_compute_queue_timestamps;
    b8 has_copy_queue_timestamps;
}RB_DeviceInfo;

////////////////////////////////////////////////////////////////
/// RB_DEBUG_MESSAGE

typedef enum RB_DebugSeverity
{
    RB_DebugSeverity_Info,
    RB_DebugSeverity_Warning,
    RB_DebugSeverity_Error,
    RB_DebugSeverity_Count,
}RB_DebugSeverity;

typedef u32 RB_DebugCategoryFlags;
enum
{
    RB_DebugCategoryBit_General     = 1 << 0,
    RB_DebugCategoryBit_Validation  = 1 << 1,
    RB_DebugCategoryBit_Performance = 1 << 2,
};

struct RB_DebugMessage
{
    RB_BackendKind        backend_kind;
    RB_DebugSeverity      severity;
    RB_DebugCategoryFlags categories;
    i64                   id;
    String8               id_name;
    String8               text;
    void                 *native;
};

////////////////////////////////////////////////////////////////
/// RB_PROCEDURES

#define RB_ProcedureXList \
X(  device_destroy,                   void,                   (RB_Device device))\
X(  device_info,                      RB_DeviceInfo,          (RB_Device device))\
X(  debug_message_proc_set,           void,                   (RB_Device device, RB_DebugMessageProc *fn, void *user_data))\
X(  wait_idle,                        void,                   (RB_Device device))\
X(  timestamp_calibrate,              RB_TimestampCalibration,(RB_Device device))\
\
X(  swapchain_extent_get,             i32x2,                  (RB_Device device))\
X(  swapchain_extent_set,             void,                   (RB_Device device, i32x2 extent))\
X(  swapchain_present_mode_set,       void,                   (RB_Device device, RB_PresentModeKind present_mode))\
\
X(  timeline_create,                  RB_TimelineSemaphore,   (RB_Device device, u64 initial_value))\
X(  timeline_destroy,                 void,                   (RB_TimelineSemaphore sema))\
X(  timeline_completed_value,         u64,                    (RB_TimelineSemaphore sema))\
X(  timeline_wait,                    void,                   (RB_TimelinePoint point))\
\
X(  gpu_heap_create,                  RB_GpuHeap,             (RB_Device device, RB_MemoryKind kind, i64 bytes))\
X(  gpu_heap_destroy,                 void,                   (RB_GpuHeap heap))\
X(  gpu_heap_address,                 RB_GpuAddress,          (RB_GpuHeap heap))\
X(  gpu_heap_cpu_address,             void*,                  (RB_GpuHeap heap))\
X(  gpu_heap_write,                   void,                   (RB_GpuHeap heap, i64 offset, void *data, i64 size))\
\
X(  texture_descriptor_write,         void,                   (RB_GpuHeap heap, u32 index, RB_Texture texture, RB_TextureDescriptorKind kind, RB_TextureDescriptorDesc *desc))\
X(  sampler_descriptor_write,         void,                   (RB_GpuHeap heap, u32 index, RB_SamplerDesc *desc))\
\
X(  texture_heap_create,              RB_TextureHeap,         (RB_Device device, i64 bytes))\
X(  texture_heap_destroy,             void,                   (RB_TextureHeap heap))\
X(  texture_format_supported,         b32,                    (RB_Device device, RB_FormatKind format_kind, RB_TextureUsageFlags usage))\
X(  texture_size_align,               SizeAlign,              (RB_Device device, RB_TextureDesc *desc))\
X(  texture_create,                   RB_Texture,             (RB_TextureDesc *desc, RB_TextureHeap heap, i64 offset))\
X(  texture_destroy,                  void,                   (RB_Texture texture_handle))\
X(  render_view_create,               RB_RenderView,          (RB_Texture texture, RB_RenderViewDesc desc))\
X(  render_view_destroy,              void,                   (RB_RenderView view))\
\
X(  pso_graphics_create,              RB_PSO,                 (RB_Device device, RB_PSOGraphicsDesc *desc))\
X(  pso_mesh_create,                  RB_PSO,                 (RB_Device device, RB_PSOMeshDesc *desc))\
X(  pso_compute_create,               RB_PSO,                 (RB_Device device, RB_PSOComputeDesc *desc))\
X(  pso_destroy,                      void,                   (RB_PSO pso))\
\
X(  cmd_allocator_create,              RB_CommandAllocator,   (RB_Device device, u32 queue))\
X(  cmd_allocator_destroy,             void,                  (RB_CommandAllocator pool))\
X(  cmd_allocator_reset,               void,                  (RB_CommandAllocator pool))\
X(  cmd_allocator_read_timestamps,     void,                  (RB_CommandAllocator pool))\
X(  cmd_list_begin,                    RB_CommandList,        (RB_CommandAllocator pool))\
X(  cmd_list_end,                      void,                  (RB_CommandList cmd))\
\
X(  cmd_list_swapchain_frame_acquire,      RB_SwapchainFrame, (RB_CommandList cmd))\
X(  cmd_list_texture_initialize,           void,              (RB_CommandList cmd, RB_Texture *textures, u32 texture_count))\
X(  cmd_list_descriptor_heaps_set,         void,              (RB_CommandList cmd, RB_GpuHeap texture_heap, RB_GpuHeap sampler_heap))\
X(  cmd_list_pso_bind,                     void,              (RB_CommandList cmd, RB_PSO pso))\
\
X(  cmd_list_barrier,                      void,              (RB_CommandList cmd, RB_StageFlags before_stage, RB_AccessFlags before_access, RB_StageFlags after_stage, RB_AccessFlags after_access))\
X(  cmd_list_copy_memory,                  void,              (RB_CommandList cmd, RB_GpuRange src, RB_GpuRange dst))\
X(  cmd_list_copy_memory_to_texture,       void,              (RB_CommandList cmd, RB_GpuRange src, RB_Texture dst, RB_TextureCopyDesc copy))\
X(  cmd_list_copy_texture_to_memory,       void,              (RB_CommandList cmd, RB_Texture src, RB_GpuRange dst, RB_TextureCopyDesc copy))\
\
X(  cmd_list_write_timestamp,              void,              (RB_CommandList cmd, u64 *dst, RB_StageFlags stage))\
X(  cmd_list_debug_label_begin,            void,              (RB_CommandList cmd, String8 name))\
X(  cmd_list_debug_label_end,              void,              (RB_CommandList cmd))\
\
X(  cmd_list_render_pass_begin,            void,              (RB_CommandList cmd, RB_RenderingDesc *desc, RB_RenderingFlags flags))\
X(  cmd_list_render_pass_end,              void,              (RB_CommandList cmd))\
X(  cmd_list_set_viewport,                 void,              (RB_CommandList cmd, RB_Viewport viewport))\
X(  cmd_list_set_scissor,                  void,              (RB_CommandList cmd, RB_Extent2D16 scissor))\
X(  cmd_list_set_depth_stencil_state,      void,              (RB_CommandList cmd, RB_DepthStencilState *state))\
\
X(  cmd_list_draw,                         void,              (RB_CommandList cmd, RB_GpuAddress root, u32 vertex_count, u32 instance_count, u32 first_vertex, u32 first_instance))\
X(  cmd_list_draw_indexed,                 void,              (RB_CommandList cmd, RB_GpuAddress root, RB_GpuRange indices, RB_IndexKind index_kind, u32 index_count, u32 instance_count, u32 first_index, i32 vertex_offset, u32 first_instance))\
X(  cmd_list_draw_indirect,                void,              (RB_CommandList cmd, RB_GpuAddress root, RB_GpuRange args, u32 draw_count, u32 stride))\
X(  cmd_list_draw_indexed_indirect,        void,              (RB_CommandList cmd, RB_GpuAddress root, RB_GpuRange indices, RB_IndexKind index_kind, RB_GpuRange args, u32 draw_count, u32 stride))\
X(  cmd_list_draw_meshlets,                void,              (RB_CommandList cmd, RB_GpuAddress root, u32 group_x, u32 group_y, u32 group_z))\
X(  cmd_list_draw_meshlets_indirect,       void,              (RB_CommandList cmd, RB_GpuAddress root, RB_GpuRange args, u32 draw_count, u32 stride))\
\
X(  cmd_list_dispatch,                     void,              (RB_CommandList cmd, RB_GpuAddress root, u32 group_x, u32 group_y, u32 group_z))\
X(  cmd_list_dispatch_indirect,            void,              (RB_CommandList cmd, RB_GpuAddress root, RB_GpuRange args))\
\
X(  submit,                                void,              (RB_Device device, RB_SubmitDesc *desc))\
X(  submit_and_present,                    void,              (RB_Device device, RB_SubmitDesc *desc))\

// One read_only table per compiled backend, indexed by the RB_BackendKind in each handle
typedef struct RB_Procedures
{
#define X(name, ret, params) ret (*name) params;
    RB_ProcedureXList
#undef X
}RB_Procedures;

// rb_<name> look up the table from the kind of their first handle and forward the call
#define X(name, ret, params) internal ret rb_##name params;
RB_ProcedureXList
#undef X

// Creates a device of kind, every handle it hands out dispatches to that backend. The backend
// allocates its own memory and rb_device_destroy frees it. Asserts if kind's backend isn't
// compiled in (RB_BACKEND_*)
internal RB_Device rb_device_create(RB_BackendKind kind, OS_NativeWindow window, const RB_DeviceDesc *desc);

internal RB_TextureFormatInfo   rb_texture_format_info_from_format(RB_FormatKind fmt);
internal RB_FormatKind          rb_texture_format_from_info(RB_TextureFormatInfo info);
internal b32                    rb_texture_format_view_compatible(RB_FormatKind texture_format, RB_FormatKind view_format);

internal void rb_debug_message_default(RB_DebugMessage *msg, void *user_data);

#endif // !RB_DEVICE_H
