#ifndef RB_VK_H
#define RB_VK_H

#if DOT_OS_LINUX
#   define VK_USE_PLATFORM_WAYLAND_KHR
#   define VK_USE_PLATFORM_XLIB_KHR
#elif DOT_OS_WINDOWS
#   define VK_USE_PLATFORM_WIN32_KHR
#endif

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

////////////////////////////////////////////////////////////////
/// RB_VK_PROCEDURES

#if DOT_OS_WINDOWS
#   define RB_VK_LOADER_LIBRARY "vulkan-1.dll"
#elif DOT_OS_MAC
#   define RB_VK_LOADER_LIBRARY "libvulkan.1.dylib"
#else
#   define RB_VK_LOADER_LIBRARY "libvulkan.so.1"
#endif

// Loaded from the loader library before there is an instance
#define RB_VK_LoaderProcedureXList \
    X(vkCreateInstance) \
    X(vkEnumerateInstanceExtensionProperties) \
    X(vkEnumerateInstanceLayerProperties)

#define RB_VK_InstanceProcedureXList \
    X(vkCreateDebugUtilsMessengerEXT) \
    X(vkCreateDevice) \
    X(vkDestroyDebugUtilsMessengerEXT) \
    X(vkDestroyInstance) \
    X(vkDestroySurfaceKHR) \
    X(vkEnumerateDeviceExtensionProperties) \
    X(vkEnumeratePhysicalDevices) \
    X(vkGetPhysicalDeviceCalibrateableTimeDomainsKHR) \
    X(vkGetPhysicalDeviceFeatures) \
    X(vkGetPhysicalDeviceFormatProperties2) \
    X(vkGetPhysicalDeviceImageFormatProperties2) \
    X(vkGetPhysicalDeviceMemoryProperties2) \
    X(vkGetPhysicalDeviceProperties) \
    X(vkGetPhysicalDeviceProperties2) \
    X(vkGetPhysicalDeviceQueueFamilyProperties) \
    X(vkGetPhysicalDeviceSurfaceCapabilities2KHR) \
    X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) \
    X(vkGetPhysicalDeviceSurfaceFormats2KHR) \
    X(vkGetPhysicalDeviceSurfacePresentModesKHR) \
    X(vkGetPhysicalDeviceSurfaceSupportKHR)

#if defined(VK_USE_PLATFORM_WIN32_KHR)
#   define RB_VK_Win32ProcedureXList X(vkCreateWin32SurfaceKHR)
#else
#   define RB_VK_Win32ProcedureXList
#endif

#if defined(VK_USE_PLATFORM_XLIB_KHR)
#   define RB_VK_XlibProcedureXList X(vkCreateXlibSurfaceKHR)
#else
#   define RB_VK_XlibProcedureXList
#endif

#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
#   define RB_VK_WaylandProcedureXList X(vkCreateWaylandSurfaceKHR)
#else
#   define RB_VK_WaylandProcedureXList
#endif

// Loaded through vkGetDeviceProcAddr, so calls skip the loader's dispatch
#define RB_VK_DeviceProcedureXList \
    X(vkAcquireNextImageKHR) \
    X(vkAllocateCommandBuffers) \
    X(vkAllocateDescriptorSets) \
    X(vkAllocateMemory) \
    X(vkBeginCommandBuffer) \
    X(vkBindBufferMemory) \
    X(vkBindImageMemory) \
    X(vkCmdBeginDebugUtilsLabelEXT) \
    X(vkCmdBeginRendering) \
    X(vkCmdBindDescriptorSets2) \
    X(vkCmdBindIndexBuffer) \
    X(vkCmdBindIndexBuffer3KHR) \
    X(vkCmdBindPipeline) \
    X(vkCmdBindResourceHeapEXT) \
    X(vkCmdBindSamplerHeapEXT) \
    X(vkCmdCopyBuffer2) \
    X(vkCmdCopyBufferToImage2) \
    X(vkCmdCopyImageToBuffer2) \
    X(vkCmdCopyImageToMemoryKHR) \
    X(vkCmdCopyMemoryKHR) \
    X(vkCmdCopyMemoryToImageKHR) \
    X(vkCmdDispatch) \
    X(vkCmdDispatchIndirect) \
    X(vkCmdDispatchIndirect2KHR) \
    X(vkCmdDraw) \
    X(vkCmdDrawIndexed) \
    X(vkCmdDrawIndexedIndirect) \
    X(vkCmdDrawIndexedIndirect2KHR) \
    X(vkCmdDrawIndirect) \
    X(vkCmdDrawIndirect2KHR) \
    X(vkCmdDrawMeshTasksEXT) \
    X(vkCmdDrawMeshTasksIndirect2EXT) \
    X(vkCmdDrawMeshTasksIndirectEXT) \
    X(vkCmdEndDebugUtilsLabelEXT) \
    X(vkCmdEndRendering) \
    X(vkCmdPipelineBarrier2) \
    X(vkCmdPushConstants2) \
    X(vkCmdPushDataEXT) \
    X(vkCmdSetDepthCompareOp) \
    X(vkCmdSetDepthTestEnable) \
    X(vkCmdSetDepthWriteEnable) \
    X(vkCmdSetScissor) \
    X(vkCmdSetStencilCompareMask) \
    X(vkCmdSetStencilOp) \
    X(vkCmdSetStencilReference) \
    X(vkCmdSetStencilTestEnable) \
    X(vkCmdSetStencilWriteMask) \
    X(vkCmdSetViewport) \
    X(vkCmdWriteTimestamp2) \
    X(vkCreateBuffer) \
    X(vkCreateCommandPool) \
    X(vkCreateComputePipelines) \
    X(vkCreateDescriptorPool) \
    X(vkCreateDescriptorSetLayout) \
    X(vkCreateFence) \
    X(vkCreateGraphicsPipelines) \
    X(vkCreateImage) \
    X(vkCreateImageView) \
    X(vkCreatePipelineLayout) \
    X(vkCreateQueryPool) \
    X(vkCreateSampler) \
    X(vkCreateSemaphore) \
    X(vkCreateShaderModule) \
    X(vkCreateSwapchainKHR) \
    X(vkDestroyBuffer) \
    X(vkDestroyCommandPool) \
    X(vkDestroyDescriptorPool) \
    X(vkDestroyDescriptorSetLayout) \
    X(vkDestroyDevice) \
    X(vkDestroyFence) \
    X(vkDestroyImage) \
    X(vkDestroyImageView) \
    X(vkDestroyPipeline) \
    X(vkDestroyPipelineLayout) \
    X(vkDestroyQueryPool) \
    X(vkDestroySampler) \
    X(vkDestroySemaphore) \
    X(vkDestroyShaderModule) \
    X(vkDestroySwapchainKHR) \
    X(vkDeviceWaitIdle) \
    X(vkEndCommandBuffer) \
    X(vkFreeMemory) \
    X(vkGetBufferDeviceAddress) \
    X(vkGetCalibratedTimestampsKHR) \
    X(vkGetDeviceBufferMemoryRequirements) \
    X(vkGetDeviceImageMemoryRequirements) \
    X(vkGetDeviceQueue) \
    X(vkGetFenceStatus) \
    X(vkGetQueryPoolResults) \
    X(vkGetSemaphoreCounterValue) \
    X(vkGetSwapchainImagesKHR) \
    X(vkMapMemory) \
    X(vkQueuePresentKHR) \
    X(vkQueueSubmit2) \
    X(vkResetCommandPool) \
    X(vkResetFences) \
    X(vkResetQueryPool) \
    X(vkSetDebugUtilsObjectNameEXT) \
    X(vkUpdateDescriptorSets) \
    X(vkWaitForFences) \
    X(vkWaitSemaphores) \
    X(vkWriteResourceDescriptorsEXT) \
    X(vkWriteSamplerDescriptorsEXT)

// Every Vulkan function the backend calls, one table per device (RB_VK_BackendCtx.procedures) and
// every call goes through it
typedef struct RB_VK_Procedures
{
    void                      *loader_library;
    PFN_vkGetInstanceProcAddr  vkGetInstanceProcAddr;
    PFN_vkGetDeviceProcAddr    vkGetDeviceProcAddr;

#define X(name) PFN_##name name;
    RB_VK_LoaderProcedureXList
    RB_VK_InstanceProcedureXList
    RB_VK_Win32ProcedureXList
    RB_VK_XlibProcedureXList
    RB_VK_WaylandProcedureXList
    RB_VK_DeviceProcedureXList
#undef X
}RB_VK_Procedures;

////////////////////////////////////////////////////////////////
/// RB_VK_HANDLES

// Every object keeps the backend it was created from, so only creation takes the device
typedef struct RB_VK_BackendCtx RB_VK_BackendCtx;

typedef struct RB_VK_TextureHeap RB_VK_TextureHeap;
struct RB_VK_TextureHeap
{
    RB_VK_TextureHeap *next;
    RB_VK_BackendCtx  *backend;
    VkDeviceMemory     vk_memory;
};

typedef struct RB_VK_TimelineSemaphore RB_VK_TimelineSemaphore;
struct RB_VK_TimelineSemaphore
{
    RB_VK_TimelineSemaphore *next;
    RB_VK_BackendCtx        *backend;
    VkSemaphore              vk_semaphore;
};

////////////////////////////////////////////////////////////////
/// RB_VK_DEVICE

// Per-kind arrays are indexed by RB_QueueKind / RB_QUEUE_PER_KIND_MAX
typedef struct RB_VK_QueueFamilies
{
    u32   family_index[RB_QUEUE_KIND_COUNT];
    u32   available_count[RB_QUEUE_KIND_COUNT]; // 0 = the GPU has no family of this kind
    b8    has_timestamps[RB_QUEUE_KIND_COUNT];
    u32x3 copy_texture_granularity;
}RB_VK_QueueFamilies;

typedef struct RB_VK_Queue
{
    VkQueue vk_queue;
    u32     family_index;
    b8      has_timestamps;
}RB_VK_Queue;

typedef struct RB_VK_Device
{
    VkDevice         vk_device;
    VkPhysicalDevice vk_gpu;
    b8               is_integrated_gpu;

    VkPhysicalDeviceProperties *device_properties;

    // Indexed by RB_QueueKind + local index; only the first queue_counts[kind / RB_QUEUE_PER_KIND_MAX] of each block exist
    RB_VK_Queue queues[RB_QueueKind_Max];
    u32         queue_counts[RB_QUEUE_KIND_COUNT];
    u32x3       copy_texture_granularity;

    u32 used_queue_family_indices[RB_QUEUE_KIND_COUNT]; // distinct families with queues, for VK_SHARING_MODE_CONCURRENT
    u32 used_queue_family_count;

    // (jd) Resolved Settings
    f32 timestamp_period_ns;
    b8  has_mesh_shaders;
    b8  has_memory_budget;
    b8  has_device_address_commands; // (jd) 0 = resolve RB_GpuAddress -> VkBuffer + offset
    b8  has_descriptor_heap;
    b8  has_sampler_anisotropy;
    b8  has_texture_compression_bc;
    b8  has_swapchain_color_space; // VK_EXT_swapchain_colorspace (instance), needed for any color space but sRGB
    u32 timestamp_query_count;   // (jd0 0 = timestamps off
    b8  has_calibrated_timestamps;
    VkTimeDomainKHR host_time_domain;
    u32 texture_memory_type;
    u64 texture_heap_alignment;

    VkFormatFeatureFlags2 optimal_tiling_format_features[RB_FormatKind_Count];
}RB_VK_Device;

////////////////////////////////////////////////////////////////
/// RB_VK_MEMORY

typedef enum RB_VK_GpuHeapBackingKind
{
    RB_VK_GpuHeapBackingKind_Memory,
    RB_VK_GpuHeapBackingKind_DescriptorSet,
}RB_VK_GpuHeapBackingKind;

typedef struct RB_VK_GpuHeap RB_VK_GpuHeap;
struct RB_VK_GpuHeap{
    RB_VK_GpuHeap       *next;
    RB_VK_BackendCtx    *backend;

    i64                  size;
    RB_MemoryKind        memory_kind;

    RB_VK_GpuHeapBackingKind backing_kind;
    union
    {
        struct
        {
            VkDeviceMemory  vk_memory;
            i64             alloc_size;

            // (jd) Unused if GPU only memory
            void           *cpu_base;
            VkDeviceAddress gpu_base;
            VkBuffer        vk_buffer; // We need to keep this around to obtain VkDeviceAddress
        }memory;
        struct
        {
            VkDescriptorPool vk_pool;
            VkDescriptorSet  vk_set;
            VkSampler       *vk_samplers;
            VkImageView     *vk_image_views; // one per texture slot, replaced when the slot is rewritten
        }descriptor_set;
    };
};

// (jd) Live Heaps kept sorted by base address so we can resolve them when no device_address_commands
enum { RB_VK_GPU_HEAP_MAX = 256 };

typedef struct RB_VK_GpuHeapRange
{
    VkDeviceAddress base;
    RB_VK_GpuHeap  *heap;
}RB_VK_GpuHeapRange;

////////////////////////////////////////////////////////////////
/// RB_VK_DESCRIPTOR_SET

enum
{
    RB_VK_TEXTURE_DESCRIPTOR_MAX      = 1 << 20,
    RB_VK_SAMPLER_DESCRIPTOR_MAX      = 2048,
    RB_VK_BINDLESS_SET_COUNT          = 2,
};

typedef struct RB_VK_DescriptorSetLayout
{
    VkDescriptorSetLayout vk_texture_set_layout;
    VkDescriptorSetLayout vk_sampler_set_layout;
    VkPipelineLayout      vk_pipeline_layout;
    u32                   texture_max;
    u32                   sampler_max;
}RB_VK_DescriptorSetLayout;

////////////////////////////////////////////////////////////////
/// RB_VK_TEXTURE

// image_info.pNext points at format_list, which points at view_formats: fill in place, don't copy
typedef struct RB_VK_ImageCreateInfo
{
    VkImageCreateInfo           image_info;
    VkImageFormatListCreateInfo format_list;
    VkFormat                    view_formats[RB_FormatKind_Count];
}RB_VK_ImageCreateInfo;

typedef struct RB_VK_Texture RB_VK_Texture;
struct RB_VK_Texture
{
    RB_VK_Texture    *next;
    RB_VK_BackendCtx *backend;
    VkImage     vk_image;
    VkExtent3D  vk_extent3d;
    VkImageViewType vk_view_type;

    VkFormat           vk_format;
    VkImageAspectFlags vk_aspect;

    DOT_DebugName16(debug_name)
};

////////////////////////////////////////////////////////////////
/// RB_VK_PSO

typedef struct RB_VK_PSO RB_VK_PSO;
struct RB_VK_PSO
{
    RB_VK_PSO           *next;
    RB_VK_BackendCtx    *backend;
    VkPipeline           vk_pipeline;
    VkPipelineBindPoint  vk_bind_point;
};

////////////////////////////////////////////////////////////////
/// RB_VK_RENDER_PASS

typedef struct RB_VK_RenderView RB_VK_RenderView;
struct RB_VK_RenderView
{
    RB_VK_RenderView  *next; // free list; only meaningful once destroyed
    RB_VK_BackendCtx  *backend;
    VkImageView        vk_image_view;
    VkExtent2D         extent;
    b8                 is_swapchain_view;
};

////////////////////////////////////////////////////////////////
/// RB_VK_COMMANDS

typedef struct RB_VK_CommandAllocator RB_VK_CommandAllocator;

typedef struct RB_VK_CommandList RB_VK_CommandList;
struct RB_VK_CommandList
{
    RB_VK_CommandList      *next;
    RB_VK_CommandAllocator *allocator;
    VkCommandBuffer         vk_cmd;

    // Swapchain present transition, submitted after every list of
    // the submit; allocated on first need, kept across resets
    VkCommandBuffer epilogue_vk_cmd;
    b8              has_epilogue;

    VkQueryPool timestamp_pool;
    u64       **timestamp_dsts; // CPU destinations, filled by rb_cmd_allocator_read_timestamps
    u32         timestamp_count;

    b8 acquired_swapchain_image;
    b8 is_submitted;
};

struct RB_VK_CommandAllocator
{
    RB_VK_CommandAllocator   *next;
    RB_VK_BackendCtx    *backend;
    VkCommandPool        vk_pool;
    u32                  queue_family_index;
    b8                   has_timestamps;
    RB_VK_CommandList *first;
    RB_VK_CommandList *last;

    RB_VK_CommandList *next_free;
};

////////////////////////////////////////////////////////////////
/// RB_VK_SWAPCHAIN

typedef struct RB_VK_SwapchainDetails
{
    i32x2 requested_extent;
    VkFormat preferred_format;
    VkColorSpaceKHR preferred_color_space;
    VkPresentModeKHR preferred_present_mode;

    VkSurfaceFormatKHR            best_surface_format;
    VkPresentModeKHR              best_present_mode;
    VkExtent2D                    surface_extent;
    VkSurfaceTransformFlagBitsKHR current_transform;
    u32                           image_count;
}RB_VK_SwapchainDetails;

typedef struct RB_VK_SwapchainImage
{
    VkImage       vk_image;
    VkImageView   vk_image_view;
    b8            is_initialized; // presented at least once, so acquire transitions from PRESENT_SRC instead of UNDEFINED
}RB_VK_SwapchainImage;

enum { RB_VK_SWAPCHAIN_IMAGE_MAX = 8 };

typedef struct RB_VK_PresentContext
{
    VkSemaphore image_acquired_semaphore;
    VkSemaphore render_finished_semaphore;
    VkFence     present_fence;

    VkSwapchainKHR presented_swapchain; // swapchain the pending present_fence belongs to
    b8             is_present_pending;
}RB_VK_PresentContext;

// Replaced swapchain kept alive until its presents finished and the presentation retirement timeline
// reached retirement_value
typedef struct RB_VK_RetiredSwapchain
{
    VkSwapchainKHR swapchain;
    VkImageView    image_views[RB_VK_SWAPCHAIN_IMAGE_MAX];
    u32            image_view_count;

    u64 retirement_value;
    b8  are_presents_finished;
}RB_VK_RetiredSwapchain;

typedef struct RB_VK_Swapchain
{
    VkSwapchainKHR swapchain;
    VkExtent2D     extent;
    VkFormat        image_format;
    VkColorSpaceKHR color_space;

    u32 swapchain_image_count;
    RB_VK_SwapchainImage *swapchain_images;
    RB_VK_RenderView     *render_views;

    u32                   image_index;
    b8                    image_acquired;
    b8                    recreate_required;
    RB_VK_PresentContext *present_context;
    RB_VK_CommandList  *acquiring_cmd;
}RB_VK_Swapchain;

////////////////////////////////////////////////////////////////
/// RB_VK_CONTEXT

struct RB_VK_BackendCtx
{
    RB_VK_Procedures  procedures;

    Arena            *permanent_arena;
    Arena            *transient_arena;

    OS_NativeWindow  native_window;
    RB_DeviceDesc    desc;

    RB_VK_Device     device;
    VkFormat         depth_format;
    VkFormat         output_color_format;


    RB_VK_Swapchain swapchain;
    Arena           *swapchain_arena; // (jd) NOTE: Reset on recreation
    i32x2           swapchain_extent_requested;

    VkInstance      instance;
    VkSurfaceKHR    surface;

    u32                  present_context_count;
    u32                  next_present_context;
    RB_VK_PresentContext present_contexts[RB_VK_SWAPCHAIN_IMAGE_MAX];

    VkSemaphore            presentation_retirement_semaphore; // timeline signalled by every presenting submit
    u64                    presentation_retirement_value;     // last value signalled
    RB_VK_RetiredSwapchain retired_swapchains[RB_VK_SWAPCHAIN_IMAGE_MAX];

    union
    {
        VkPhysicalDeviceDescriptorHeapPropertiesEXT heap_properties;
        RB_VK_DescriptorSetLayout                   descriptor_set_layout;
    }bindless_info;
    RB_VK_GpuHeap *head;

    i64                 heap_range_count;
    RB_VK_GpuHeapRange *heap_ranges; // (jd) RB_VK_GPU_HEAP_MAX on permanent_arena, sorted by base address

    RB_VK_RenderView  *render_view_free;
    RB_VK_CommandAllocator *command_pool_free;
    Mutex              texture_mutex;
    RB_VK_Texture     *texture_free;
    RB_VK_PSO         *pso_free;
    RB_VK_TextureHeap       *texture_heap_free;
    RB_VK_TimelineSemaphore *timeline_free;

    // (jd) Debug
    VkDebugUtilsMessengerEXT debug_messenger;

    // (jd) Use later on once we have a TLSF?
    // NOTE: vk expects a malloc like allocator, which I don't intend on make or using for now
    // so our push arenas do not work for this :(
    VkAllocationCallbacks    vk_allocator;
};

////////////////////////////////////////////////////////////////
/// RB_VK_PROCEDURES

#define X(name, ret, params) internal ret rb_vk_##name params;
RB_ProcedureXList
#undef X

internal RB_Device rb_vk_device_create(OS_NativeWindow window, RB_DeviceDesc *desc);

#endif // !RB_VK_H
