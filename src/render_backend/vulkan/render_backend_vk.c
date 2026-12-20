////////////////////////////////////////////////////////////////
/// RB_VK_CONFIG

#if DOT_ENABLED(DOT_DEBUG)
#   define RB_VK_VALIDATION_LAYERS_ENABLE 1
#   define RB_VK_DEBUG_UTILS_ENABLE 1
#else
#   define RB_VK_VALIDATION_LAYERS_ENABLE 0
#   define RB_VK_DEBUG_UTILS_ENABLE 0
#endif

typedef enum RB_VK_InstanceExtensionKind
{
    RB_VK_InstanceExtensionKind_GetSurfaceCapabilities2,
    RB_VK_InstanceExtensionKind_Surface,
    RB_VK_InstanceExtensionKind_SurfaceMaintenance1,
    RB_VK_InstanceExtensionKind_DebugUtils,
    RB_VK_InstanceExtensionKind_SwapchainColorSpace,
    RB_VK_InstanceExtensionKind_Count,
}RB_VK_InstanceExtensionKind;

typedef struct RB_VK_InstanceExtension
{
    String8 name; // empty = not requested in this build
    b8 optional;
}RB_VK_InstanceExtension;

typedef struct RB_VK_InstanceExtensionSupport
{
    b8 is_enabled[RB_VK_InstanceExtensionKind_Count];
    b8 has_all_required; // optional ones may still be missing
}RB_VK_InstanceExtensionSupport;

typedef enum RB_VK_DeviceFeatureKind
{
    RB_VK_DeviceFeatureKind_Vulkan12,
    RB_VK_DeviceFeatureKind_Vulkan13,
    RB_VK_DeviceFeatureKind_Vulkan14,
    RB_VK_DeviceFeatureKind_Swapchain,
    RB_VK_DeviceFeatureKind_SwapchainMaintenance1,
    RB_VK_DeviceFeatureKind_DeviceAddressCommands,
    RB_VK_DeviceFeatureKind_DescriptorHeap,
    RB_VK_DeviceFeatureKind_ShaderUntypedPointers,
    RB_VK_DeviceFeatureKind_MutableDescriptorType,
    RB_VK_DeviceFeatureKind_DescriptorBuffer,
    RB_VK_DeviceFeatureKind_ShaderDrawParameters,
    RB_VK_DeviceFeatureKind_ExtendedDynamicState,
    RB_VK_DeviceFeatureKind_MeshShader,
    RB_VK_DeviceFeatureKind_UnifiedImageLayouts,
    RB_VK_DeviceFeatureKind_MemoryBudget,
    RB_VK_DeviceFeatureKind_CalibratedTimestamps,
    RB_VK_DeviceFeatureKind_Count,
}RB_VK_DeviceFeatureKind;

typedef struct RB_VK_DeviceFeature
{
    String8 extension;
    void *features;
    b8 optional;
}RB_VK_DeviceFeature;

typedef struct RB_VK_DeviceFeatureSupport
{
    b8 is_enabled[RB_VK_DeviceFeatureKind_Count];
    b8 has_all_required; // optional ones may still be missing
}RB_VK_DeviceFeatureSupport;

typedef struct RB_VK_VulkanConfig
{
    struct
    {
        RB_VK_InstanceExtension extensions[RB_VK_InstanceExtensionKind_Count];
        String8 application_name;
        u32 application_version;
        String8 engine_name;
        u32 engine_version;
        u32 api_version;
    }instance;

    struct
    {
        VkPhysicalDeviceFeatures core_features;
        RB_VK_DeviceFeature features[RB_VK_DeviceFeatureKind_Count];
    }device;

    u32 validation_layer_count;
    String8 *validation_layers;
}RB_VK_VulkanConfig;

typedef Slice(VkCommandBufferSubmitInfo)RB_VK_CommandListSubmitInfos;

////////////////////////////////////////////////////////////////
/// RB_VK_MEMORY

enum
{
    RB_VK_MEMORY_TYPE_ALWAYS_FORBIDDEN = VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT
        | VK_MEMORY_PROPERTY_PROTECTED_BIT
        | VK_MEMORY_PROPERTY_DEVICE_COHERENT_BIT_AMD
        | VK_MEMORY_PROPERTY_DEVICE_UNCACHED_BIT_AMD,
};

typedef struct RB_VK_GpuMemoryProperties
{
    VkMemoryPropertyFlags required;
    VkMemoryPropertyFlags preferred;
    VkMemoryPropertyFlags forbidden;
    VkBufferUsageFlags usage;
}RB_VK_GpuMemoryProperties;

typedef struct RB_VK_DescriptorHeapLayout
{
    u64 descriptor_size;
    u64 reserved_alignment;
    u64 reserved_size;
    u64 heap_alignment;
}RB_VK_DescriptorHeapLayout;

////////////////////////////////////////////////////////////////
/// RB_VK_TEXTURE

internal b32  rb_vk_image_create_info_supported(RB_VK_BackendCtx *backend, VkImageCreateInfo *info);
internal void rb_vk_texture_memory_select(RB_VK_BackendCtx *backend);

////////////////////////////////////////////////////////////////
/// RB_VK_GPU_ADDRESS

// (jd) Fallback path for GPUs without VK_KHR_device_address_commands.
internal VkBuffer rb_vk_buffer_from_gpu_address(RB_VK_BackendCtx *backend, RB_GpuAddress address, VkDeviceSize *out_offset);

////////////////////////////////////////////////////////////////
/// RB_VK_GLOBALS

global read_only VkDescriptorType rb_vk_g_texture_descriptor_types[] = {
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
};

global read_only VkMutableDescriptorTypeListEXT rb_vk_g_texture_descriptor_type_list = {
    .descriptorTypeCount = CountOfArray(rb_vk_g_texture_descriptor_types),
    .pDescriptorTypes    = rb_vk_g_texture_descriptor_types,
};

global read_only String8 rb_vk_g_validation_layers[] = {
    str8_lit("VK_LAYER_KHRONOS_validation"),
};

read_only global RB_VK_VulkanConfig rb_vk_g_config = {
    .instance = {
        .application_name    = str8_lit("dot_engine"),
        .application_version = VK_MAKE_VERSION(1,0,0),
        .engine_name         = str8_lit("dot_engine"),
        .engine_version      = VK_MAKE_VERSION(1,0,0),
        .api_version         = VK_API_VERSION_1_4,

        .extensions = {
            [RB_VK_InstanceExtensionKind_GetSurfaceCapabilities2] = { .name = str8_lit(VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME) },
            [RB_VK_InstanceExtensionKind_Surface]                 = { .name = str8_lit(VK_KHR_SURFACE_EXTENSION_NAME) },
            [RB_VK_InstanceExtensionKind_SurfaceMaintenance1]     = { .name = str8_lit(VK_KHR_SURFACE_MAINTENANCE_1_EXTENSION_NAME) },
#if RB_VK_DEBUG_UTILS_ENABLE
            [RB_VK_InstanceExtensionKind_DebugUtils]              = { .name = str8_lit(VK_EXT_DEBUG_UTILS_EXTENSION_NAME) },
#endif
            [RB_VK_InstanceExtensionKind_SwapchainColorSpace]     = { .name = str8_lit(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME), .optional = true },
        },
    },
    .validation_layer_count = DOT_ENABLED(RB_VK_VALIDATION_LAYERS_ENABLE) ? CountOfArray(rb_vk_g_validation_layers) : 0,
    .validation_layers      = rb_vk_g_validation_layers,
    .device = {
        .core_features = {
            .shaderInt64 = VK_TRUE,
        },
        .features = {
            [RB_VK_DeviceFeatureKind_Vulkan12] = {
                .features = &(VkPhysicalDeviceVulkan12Features){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
                    .bufferDeviceAddress = VK_TRUE,
                    .descriptorIndexing = VK_TRUE,
                    .descriptorBindingPartiallyBound = VK_TRUE,
                    .descriptorBindingVariableDescriptorCount = VK_TRUE,
                    .runtimeDescriptorArray = VK_TRUE,
                    .shaderSampledImageArrayNonUniformIndexing = VK_TRUE,
                    .shaderStorageBufferArrayNonUniformIndexing = VK_TRUE,
                    .timelineSemaphore = VK_TRUE,
                    .hostQueryReset = VK_TRUE,
                    .scalarBlockLayout = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_Vulkan13] = {
                .features = &(VkPhysicalDeviceVulkan13Features){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
                    .synchronization2        = VK_TRUE,
                    .dynamicRendering        = VK_TRUE,
                    .shaderIntegerDotProduct = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_Vulkan14] = {
                .features = &(VkPhysicalDeviceVulkan14Features){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES,
                    .maintenance5 = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_Swapchain] = {
                .extension = str8_lit(VK_KHR_SWAPCHAIN_EXTENSION_NAME),
            },
            [RB_VK_DeviceFeatureKind_SwapchainMaintenance1] = {
                .extension = str8_lit(VK_KHR_SWAPCHAIN_MAINTENANCE_1_EXTENSION_NAME),
                .features = &(VkPhysicalDeviceSwapchainMaintenance1FeaturesKHR){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SWAPCHAIN_MAINTENANCE_1_FEATURES_KHR,
                    .swapchainMaintenance1 = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_DeviceAddressCommands] = {
                .extension = str8_lit(VK_KHR_DEVICE_ADDRESS_COMMANDS_EXTENSION_NAME),
                .optional = true,
                .features = &(VkPhysicalDeviceDeviceAddressCommandsFeaturesKHR){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEVICE_ADDRESS_COMMANDS_FEATURES_KHR,
                    .deviceAddressCommands = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_DescriptorHeap] = {
                .extension = str8_lit(VK_EXT_DESCRIPTOR_HEAP_EXTENSION_NAME),
                .optional = true,
                .features = &(VkPhysicalDeviceDescriptorHeapFeaturesEXT){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_HEAP_FEATURES_EXT,
                    .descriptorHeap = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_ShaderUntypedPointers] = {
                .extension = str8_lit(VK_KHR_SHADER_UNTYPED_POINTERS_EXTENSION_NAME),
                .optional = true,
                .features = &(VkPhysicalDeviceShaderUntypedPointersFeaturesKHR){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_UNTYPED_POINTERS_FEATURES_KHR,
                    .shaderUntypedPointers = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_MutableDescriptorType] = {
                .extension = str8_lit(VK_EXT_MUTABLE_DESCRIPTOR_TYPE_EXTENSION_NAME),
                .optional = true,
                .features = &(VkPhysicalDeviceMutableDescriptorTypeFeaturesEXT){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MUTABLE_DESCRIPTOR_TYPE_FEATURES_EXT,
                    .mutableDescriptorType = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_DescriptorBuffer] = {
                .extension = str8_lit(VK_EXT_DESCRIPTOR_BUFFER_EXTENSION_NAME),
                .optional = true,
                .features = &(VkPhysicalDeviceDescriptorBufferFeaturesEXT){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_FEATURES_EXT,
                    .descriptorBuffer = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_ShaderDrawParameters] = {
                .extension = str8_lit(VK_KHR_SHADER_DRAW_PARAMETERS_EXTENSION_NAME),
            },
            [RB_VK_DeviceFeatureKind_ExtendedDynamicState] = {
                .extension = str8_lit(VK_EXT_EXTENDED_DYNAMIC_STATE_EXTENSION_NAME),
                .features = &(VkPhysicalDeviceExtendedDynamicStateFeaturesEXT){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT,
                    .extendedDynamicState = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_MeshShader] = {
                .extension = str8_lit(VK_EXT_MESH_SHADER_EXTENSION_NAME),
                .optional = true,
                .features = &(VkPhysicalDeviceMeshShaderFeaturesEXT){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT,
                    .taskShader = VK_TRUE,
                    .meshShader = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_UnifiedImageLayouts] = {
                .extension = str8_lit(VK_KHR_UNIFIED_IMAGE_LAYOUTS_EXTENSION_NAME),
                .optional = true,
                .features = &(VkPhysicalDeviceUnifiedImageLayoutsFeaturesKHR){
                    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_UNIFIED_IMAGE_LAYOUTS_FEATURES_KHR,
                    .unifiedImageLayouts = VK_TRUE,
                },
            },
            [RB_VK_DeviceFeatureKind_MemoryBudget] = {
                .extension = str8_lit(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME),
                .optional = true,
            },
            [RB_VK_DeviceFeatureKind_CalibratedTimestamps] = {
                .extension = str8_lit(VK_KHR_CALIBRATED_TIMESTAMPS_EXTENSION_NAME),
                .optional = true,
            },
        },
    },
};

////////////////////////////////////////////////////////////////
/// RB_VK_CHECK

#ifdef NDEBUG
#   define RB_VK_CHECK(x) (void)(x)
#else
#   define RB_VK_CHECK(x) \
        do{ \
            VkResult err = x; \
            if(err < 0){ FatalError("Detected Vulkan error: {}", fmt_str8(rb_vk_string8_from_vk_result(err))); } \
        }while (0)
#endif

internal inline String8
rb_vk_string8_from_vk_result(VkResult input_value)
{
    switch(input_value){
    case VK_SUCCESS                                             : return str8("VK_SUCCESS");
    case VK_NOT_READY                                           : return str8("VK_NOT_READY");
    case VK_TIMEOUT                                             : return str8("VK_TIMEOUT");
    case VK_EVENT_SET                                           : return str8("VK_EVENT_SET");
    case VK_EVENT_RESET                                         : return str8("VK_EVENT_RESET");
    case VK_INCOMPLETE                                          : return str8("VK_INCOMPLETE");
    case VK_ERROR_OUT_OF_HOST_MEMORY                            : return str8("VK_ERROR_OUT_OF_HOST_MEMORY");
    case VK_ERROR_OUT_OF_DEVICE_MEMORY                          : return str8("VK_ERROR_OUT_OF_DEVICE_MEMORY");
    case VK_ERROR_INITIALIZATION_FAILED                         : return str8("VK_ERROR_INITIALIZATION_FAILED");
    case VK_ERROR_DEVICE_LOST                                   : return str8("VK_ERROR_DEVICE_LOST");
    case VK_ERROR_MEMORY_MAP_FAILED                             : return str8("VK_ERROR_MEMORY_MAP_FAILED");
    case VK_ERROR_LAYER_NOT_PRESENT                             : return str8("VK_ERROR_LAYER_NOT_PRESENT");
    case VK_ERROR_EXTENSION_NOT_PRESENT                         : return str8("VK_ERROR_EXTENSION_NOT_PRESENT");
    case VK_ERROR_FEATURE_NOT_PRESENT                           : return str8("VK_ERROR_FEATURE_NOT_PRESENT");
    case VK_ERROR_INCOMPATIBLE_DRIVER                           : return str8("VK_ERROR_INCOMPATIBLE_DRIVER");
    case VK_ERROR_TOO_MANY_OBJECTS                              : return str8("VK_ERROR_TOO_MANY_OBJECTS");
    case VK_ERROR_FORMAT_NOT_SUPPORTED                          : return str8("VK_ERROR_FORMAT_NOT_SUPPORTED");
    case VK_ERROR_FRAGMENTED_POOL                               : return str8("VK_ERROR_FRAGMENTED_POOL");
    case VK_ERROR_UNKNOWN                                       : return str8("VK_ERROR_UNKNOWN");
    case VK_ERROR_VALIDATION_FAILED                             : return str8("VK_ERROR_VALIDATION_FAILED");
    case VK_ERROR_OUT_OF_POOL_MEMORY                            : return str8("VK_ERROR_OUT_OF_POOL_MEMORY");
    case VK_ERROR_INVALID_EXTERNAL_HANDLE                       : return str8("VK_ERROR_INVALID_EXTERNAL_HANDLE");
    case VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS                : return str8("VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS");
    case VK_ERROR_FRAGMENTATION                                 : return str8("VK_ERROR_FRAGMENTATION");
    case VK_PIPELINE_COMPILE_REQUIRED                           : return str8("VK_PIPELINE_COMPILE_REQUIRED");
    case VK_ERROR_NOT_PERMITTED                                 : return str8("VK_ERROR_NOT_PERMITTED");
    case VK_ERROR_SURFACE_LOST_KHR                              : return str8("VK_ERROR_SURFACE_LOST_KHR");
    case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR                      : return str8("VK_ERROR_NATIVE_WINDOW_IN_USE_KHR");
    case VK_SUBOPTIMAL_KHR                                      : return str8("VK_SUBOPTIMAL_KHR");
    case VK_ERROR_OUT_OF_DATE_KHR                               : return str8("VK_ERROR_OUT_OF_DATE_KHR");
    case VK_ERROR_INCOMPATIBLE_DISPLAY_KHR                      : return str8("VK_ERROR_INCOMPATIBLE_DISPLAY_KHR");
    case VK_ERROR_INVALID_SHADER_NV                             : return str8("VK_ERROR_INVALID_SHADER_NV");
    case VK_ERROR_IMAGE_USAGE_NOT_SUPPORTED_KHR                 : return str8("VK_ERROR_IMAGE_USAGE_NOT_SUPPORTED_KHR");
    case VK_ERROR_VIDEO_PICTURE_LAYOUT_NOT_SUPPORTED_KHR        : return str8("VK_ERROR_VIDEO_PICTURE_LAYOUT_NOT_SUPPORTED_KHR");
    case VK_ERROR_VIDEO_PROFILE_OPERATION_NOT_SUPPORTED_KHR     : return str8("VK_ERROR_VIDEO_PROFILE_OPERATION_NOT_SUPPORTED_KHR");
    case VK_ERROR_VIDEO_PROFILE_FORMAT_NOT_SUPPORTED_KHR        : return str8("VK_ERROR_VIDEO_PROFILE_FORMAT_NOT_SUPPORTED_KHR");
    case VK_ERROR_VIDEO_PROFILE_CODEC_NOT_SUPPORTED_KHR         : return str8("VK_ERROR_VIDEO_PROFILE_CODEC_NOT_SUPPORTED_KHR");
    case VK_ERROR_VIDEO_STD_VERSION_NOT_SUPPORTED_KHR           : return str8("VK_ERROR_VIDEO_STD_VERSION_NOT_SUPPORTED_KHR");
    case VK_ERROR_INVALID_DRM_FORMAT_MODIFIER_PLANE_LAYOUT_EXT  : return str8("VK_ERROR_INVALID_DRM_FORMAT_MODIFIER_PLANE_LAYOUT_EXT");
    case VK_ERROR_PRESENT_TIMING_QUEUE_FULL_EXT                 : return str8("VK_ERROR_PRESENT_TIMING_QUEUE_FULL_EXT");
    case VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT           : return str8("VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT");
    case VK_THREAD_IDLE_KHR                                     : return str8("VK_THREAD_IDLE_KHR");
    case VK_THREAD_DONE_KHR                                     : return str8("VK_THREAD_DONE_KHR");
    case VK_OPERATION_DEFERRED_KHR                              : return str8("VK_OPERATION_DEFERRED_KHR");
    case VK_OPERATION_NOT_DEFERRED_KHR                          : return str8("VK_OPERATION_NOT_DEFERRED_KHR");
    case VK_ERROR_INVALID_VIDEO_STD_PARAMETERS_KHR              : return str8("VK_ERROR_INVALID_VIDEO_STD_PARAMETERS_KHR");
    case VK_ERROR_COMPRESSION_EXHAUSTED_EXT                     : return str8("VK_ERROR_COMPRESSION_EXHAUSTED_EXT");
    case VK_INCOMPATIBLE_SHADER_BINARY_EXT                      : return str8("VK_INCOMPATIBLE_SHADER_BINARY_EXT");
    case VK_PIPELINE_BINARY_MISSING_KHR                         : return str8("VK_PIPELINE_BINARY_MISSING_KHR");
    case VK_ERROR_NOT_ENOUGH_SPACE_KHR                          : return str8("VK_ERROR_NOT_ENOUGH_SPACE_KHR");
    case VK_RESULT_MAX_ENUM                                     :
    default                                                     : return str8("Unhandled VkResult");
    }
}

////////////////////////////////////////////////////////////////
/// Instance / device selection

internal b32
rb_vk_all_layers(RB_VK_Procedures *vk, const RB_VK_VulkanConfig *vk_config)
{
    Scratch s = scratch_begin(0,0);
    u32 available_layer_count = 0;
    vk->vkEnumerateInstanceLayerProperties(&available_layer_count, NULL);
    VkLayerProperties *available_layers = push_array(s.arena, VkLayerProperties, available_layer_count);
    vk->vkEnumerateInstanceLayerProperties(&available_layer_count, available_layers);
    b32 all_found = true;
    for(u64 i = 0; i < vk_config->validation_layer_count; ++i){
        b32 found = false;
        const String8 layer_name = vk_config->validation_layers[i];
        for(u64 j = 0; j < available_layer_count; ++j){
            if(str8_equal(layer_name, str8_from_cstring(available_layers[j].layerName))){
                u32 layer_spec = available_layers[j].specVersion;
                b32 valid_spec = !(layer_spec < VK_HEADER_VERSION_COMPLETE);
                if(valid_spec){
                    found = true;
                    log_info("Found Layer {}", fmt_str8(layer_name));
                    break;
                }else{
                    log_warning("Layer {} targets Vulkan {}.{}.{} but our headers are {}.{}.{}; " "it cannot forward the extensions we use",
                        fmt_str8(layer_name),
                        fmt_uint(VK_API_VERSION_MAJOR(layer_spec)),
                        fmt_uint(VK_API_VERSION_MINOR(layer_spec)),
                        fmt_uint(VK_API_VERSION_PATCH(layer_spec)),
                        fmt_uint(VK_API_VERSION_MAJOR(VK_HEADER_VERSION_COMPLETE)),
                        fmt_uint(VK_API_VERSION_MINOR(VK_HEADER_VERSION_COMPLETE)),
                        fmt_uint(VK_API_VERSION_PATCH(VK_HEADER_VERSION_COMPLETE)));
                }
            }
        }
        if(!found){
            all_found = false;
            log_warning("Requested layer {} not found", fmt_str8(layer_name));
        }
    }
    scratch_end(s);
    return all_found;
}

internal RB_VK_InstanceExtensionSupport
rb_vk_instance_all_required_extensions(RB_VK_Procedures *vk, const RB_VK_VulkanConfig *vk_config)
{
    RB_VK_InstanceExtensionSupport support = { .has_all_required = true };
    Scratch s = scratch_begin(0,0);
    u32 extension_count;
    vk->vkEnumerateInstanceExtensionProperties(NULL, &extension_count, NULL);
    VkExtensionProperties *available_extensions = push_array(s.arena, VkExtensionProperties, extension_count);
    vk->vkEnumerateInstanceExtensionProperties(NULL, &extension_count, available_extensions);

    for(u64 i = 0; i < RB_VK_InstanceExtensionKind_Count; ++i){
        const RB_VK_InstanceExtension *extension = &vk_config->instance.extensions[i];
        b32 is_requested = extension->name.size > 0;
        b32 found = false;
        for(u64 j = 0; is_requested && !found && j < extension_count; ++j){
            found = str8_equal(extension->name, str8_from_cstring(available_extensions[j].extensionName));
        }
        support.is_enabled[i] = cast(b8) found;
        if(found){
            log_info("Found instance extension \"{}\"", fmt_str8(extension->name));
        }else if(is_requested && extension->optional){
            log_info("Optional instance extension \"{}\" not found", fmt_str8(extension->name));
        }else if(is_requested){
            support.has_all_required = false;
            log_warning("Required instance extension \"{}\" not found", fmt_str8(extension->name));
        }
    }
    scratch_end(s);
    return(support);
}

internal RB_VK_DeviceFeatureSupport
rb_vk_physical_device_all_required_extensions(RB_VK_Procedures *vk, const RB_VK_VulkanConfig *vk_config, VkPhysicalDevice device)
{
    RB_VK_DeviceFeatureSupport support = { .has_all_required = true };
    Scratch s = scratch_begin(0,0);
    u32 extension_count;
    vk->vkEnumerateDeviceExtensionProperties(device, NULL, &extension_count, NULL);
    VkExtensionProperties *available_extensions = push_array(s.arena, VkExtensionProperties, extension_count);
    vk->vkEnumerateDeviceExtensionProperties(device, NULL, &extension_count, available_extensions);

    for(u64 i = 0; i < RB_VK_DeviceFeatureKind_Count; ++i){
        const RB_VK_DeviceFeature *feature = &vk_config->device.features[i];
        b32 found = feature->extension.size == 0;
        for(u64 j = 0; !found && j < extension_count; ++j){
            found = str8_equal(feature->extension, str8_from_cstring(available_extensions[j].extensionName));
        }
        support.is_enabled[i] = cast(b8) found;
        if(!found && feature->optional){
            log_info("    Optional extension {} not found", fmt_str8(feature->extension));
        }else if(!found){
            support.has_all_required = false;
            log_info("    Required extension {} not found", fmt_str8(feature->extension));
        }
    }
    scratch_end(s);
    return(support);
}

internal b32
rb_vk_physical_device_swapchain_support(
    RB_VK_BackendCtx *backend,
    VkPhysicalDevice gpu,
    RB_VK_SwapchainDetails *details)
{
    RB_VK_Procedures *vk      = &backend->procedures;
    VkSurfaceKHR      surface = backend->surface;
    Scratch s = scratch_begin(0,0);

    typedef struct SwapchainSupportDetails
    {
        VkSurfaceCapabilities2KHR surface_capabilities;

        u32 format_count;
        VkSurfaceFormat2KHR* surface_formats;

        u32 present_modes_count;
        VkPresentModeKHR* present_modes;
    }SwapchainSupportDetails;

    SwapchainSupportDetails swapchain_support_details = {
        .surface_capabilities.sType = VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_2_KHR,
    };

    VkPhysicalDeviceSurfaceInfo2KHR surface_info = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SURFACE_INFO_2_KHR,
        .surface = surface
    };

    vk->vkGetPhysicalDeviceSurfaceCapabilities2KHR(gpu, &surface_info, &swapchain_support_details.surface_capabilities);

    RB_VK_CHECK(vk->vkGetPhysicalDeviceSurfaceFormats2KHR(gpu, &surface_info, &swapchain_support_details.format_count, NULL));

    swapchain_support_details.surface_formats = push_array(s.arena, VkSurfaceFormat2KHR, swapchain_support_details.format_count);
    for(u32 it = 0; it < swapchain_support_details.format_count; ++it){
        swapchain_support_details.surface_formats[it] = (VkSurfaceFormat2KHR){
            .sType = VK_STRUCTURE_TYPE_SURFACE_FORMAT_2_KHR,
        };
    }
    vk->vkGetPhysicalDeviceSurfaceFormats2KHR(gpu, &surface_info, &swapchain_support_details.format_count, swapchain_support_details.surface_formats);

    // --- Query Present Modes ---
    vk->vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &swapchain_support_details.present_modes_count, NULL);
    swapchain_support_details.present_modes = push_array(s.arena, VkPresentModeKHR, swapchain_support_details.present_modes_count);
    vk->vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &swapchain_support_details.present_modes_count, swapchain_support_details.present_modes);

    b32 has_support = swapchain_support_details.format_count > 0 && swapchain_support_details.present_modes_count > 0;
    if(has_support && details != NULL){
        VkSurfaceCapabilitiesKHR surface_capabilities = swapchain_support_details.surface_capabilities.surfaceCapabilities;
        VkExtent2D surface_extent = surface_capabilities.currentExtent;
        if(surface_extent.width == U32_MAX){ // Should we just do this outside this func?
            surface_extent.width = DOT_CLAMP(cast(u32)details->requested_extent.x, surface_capabilities.minImageExtent.width, surface_capabilities.maxImageExtent.width);
            surface_extent.height = DOT_CLAMP(cast(u32)details->requested_extent.y, surface_capabilities.minImageExtent.height, surface_capabilities.maxImageExtent.height);
        }

        VkSurfaceFormat2KHR desired_format      = swapchain_support_details.surface_formats[0]; // Keep this one if none found
        VkSurfaceFormat2KHR *surface_formats    = swapchain_support_details.surface_formats;

        for(u32 i = 0; i < swapchain_support_details.format_count; ++i){
            VkSurfaceFormat2KHR desiredVk_format = surface_formats[i];
            if (desiredVk_format.surfaceFormat.format == details->preferred_format &&
                desiredVk_format.surfaceFormat.colorSpace == details->preferred_color_space){
                desired_format = desiredVk_format;
                break;
            }
        }

        VkPresentModeKHR best_present_mode = VK_PRESENT_MODE_FIFO_KHR; // Keep this one if none found for now
        VkPresentModeKHR* present_modes = swapchain_support_details.present_modes;
        for(u32 i = 0; i < swapchain_support_details.present_modes_count; ++i){
            if (present_modes[i] == details->preferred_present_mode){
                best_present_mode = present_modes[i];
                break;
            }
        }
        details->best_present_mode   = best_present_mode;
        details->best_surface_format = desired_format.surfaceFormat;
        details->surface_extent      = surface_extent;
        details->image_count         = surface_capabilities.minImageCount+1;
        if(surface_capabilities.maxImageCount > 0 && details->image_count > surface_capabilities.maxImageCount){
            details->image_count = surface_capabilities.maxImageCount;
        }
        details->current_transform   = surface_capabilities.currentTransform;
    }
    scratch_end(s);
    return has_support;
}

internal RB_VK_QueueFamilies
rb_vk_queue_families_select(RB_VK_BackendCtx *backend, VkPhysicalDevice gpu)
{
    RB_VK_Procedures *vk = &backend->procedures;
    Scratch s = scratch_begin(0,0);
    RB_VK_QueueFamilies families = {0};

    u32 family_count = 0;
    vk->vkGetPhysicalDeviceQueueFamilyProperties(gpu, &family_count, NULL);
    VkQueueFamilyProperties *family_properties = push_array(s.arena, VkQueueFamilyProperties, family_count);
    vk->vkGetPhysicalDeviceQueueFamilyProperties(gpu, &family_count, family_properties);

    VkQueueFlags copy_only_allowed = VK_QUEUE_TRANSFER_BIT | VK_QUEUE_SPARSE_BINDING_BIT | VK_QUEUE_PROTECTED_BIT;
    for(u32 family = 0; family < family_count; ++family){
        VkQueueFamilyProperties *properties = &family_properties[family];
        VkQueueFlags flags = properties->queueFlags;
        b32 has_graphics = DOT_BITS_MATCH(flags, VK_QUEUE_GRAPHICS_BIT);
        b32 has_compute  = DOT_BITS_MATCH(flags, VK_QUEUE_COMPUTE_BIT);
        b32 has_transfer = DOT_BITS_MATCH(flags, VK_QUEUE_TRANSFER_BIT);
        b32 is_copy_only = has_transfer && (flags & ~copy_only_allowed) == 0;

        RB_QueueKind kind = RB_QueueKind_Max;
        if(has_graphics && has_compute){
            VkBool32 present_support = VK_FALSE;
            vk->vkGetPhysicalDeviceSurfaceSupportKHR(gpu, family, backend->surface, &present_support);
            if(present_support){
                kind = RB_QueueKind_General;
            }
        }else if(has_compute && !has_graphics){
            kind = RB_QueueKind_Compute;
        }else if(is_copy_only){
            kind = RB_QueueKind_Copy;
        }

        u32 block = cast(u32)(kind / RB_QUEUE_PER_KIND_MAX);
        b32 is_first_of_kind = kind != RB_QueueKind_Max && families.available_count[block] == 0 && properties->queueCount > 0;
        if(!is_first_of_kind){
            continue;
        }
        families.family_index[block]    = family;
        families.available_count[block] = properties->queueCount;
        families.has_timestamps[block]  = cast(b8)(properties->timestampValidBits > 0);
        if(kind == RB_QueueKind_Copy){
            VkExtent3D granularity = properties->minImageTransferGranularity;
            families.copy_texture_granularity = (u32x3){ granularity.width, granularity.height, granularity.depth };
        }
    }
    scratch_end(s);
    return(families);
}

internal RB_VK_Queue *
rb_vk_queue_from_index(RB_VK_Device *device, u32 queue)
{
    u32 kind        = queue / RB_QUEUE_PER_KIND_MAX;
    u32 local_index = queue % RB_QUEUE_PER_KIND_MAX;
    b32 is_created  = queue < RB_QueueKind_Max && local_index < device->queue_counts[kind];
    Assert(is_created, "Queue {} (kind block {}, local index {}) wasn't created; see RB_DeviceInfo queue counts", fmt_uint(queue), fmt_uint(kind), fmt_uint(local_index));
    return(&device->queues[queue]);
}

internal VkSharingMode
rb_vk_sharing_mode(const RB_VK_Device *device)
{
    VkSharingMode mode = device->used_queue_family_count > 1 ? VK_SHARING_MODE_CONCURRENT : VK_SHARING_MODE_EXCLUSIVE;
    return(mode);
}

internal RB_VK_Device
rb_vk_pick_best_device(RB_VK_BackendCtx *backend, const RB_VK_VulkanConfig *vk_config)
{
    RB_VK_Procedures *vk       = &backend->procedures;
    VkInstance        instance = backend->instance;
    Scratch s = scratch_begin(0,0);
    u32 device_count = 0;
    vk->vkEnumeratePhysicalDevices(instance, &device_count, NULL);
    if(device_count == 0){
        FatalError("No Vulkan-capable GPUs found");
    }

    VkPhysicalDevice* devices = push_array(s.arena, VkPhysicalDevice, device_count);
    vk->vkEnumeratePhysicalDevices(instance, &device_count, devices);
    log_info("device count {}", fmt_uint(device_count));

    RB_VK_Device best_device = {0};
    VkPhysicalDeviceProperties best_properties = {0};
    i32 best_score = -1;

    for(u32 i = 0; i < device_count; i++){
        b32 is_integrated_gpu = true;
        VkPhysicalDevice dev = devices[i];
        VkPhysicalDeviceProperties device_properties;
        vk->vkGetPhysicalDeviceProperties(dev, &device_properties);
        log_info("Checking device {}/{} \"{}\"", fmt_uint(i + 1), fmt_uint(device_count), fmt_cstr(device_properties.deviceName));
        // We to first ensure we have what we want before even rating the device
        RB_VK_DeviceFeatureSupport feature_support = rb_vk_physical_device_all_required_extensions(vk, vk_config, dev);
        if(!feature_support.has_all_required){
            log_info("  Skipping device \"{}\": missing required extensions", fmt_cstr(device_properties.deviceName));
            continue;
        }
        b32 has_descriptor_heap      = feature_support.is_enabled[RB_VK_DeviceFeatureKind_DescriptorHeap] && feature_support.is_enabled[RB_VK_DeviceFeatureKind_ShaderUntypedPointers];
        b32 has_descriptor_buffer    = feature_support.is_enabled[RB_VK_DeviceFeatureKind_DescriptorBuffer] && feature_support.is_enabled[RB_VK_DeviceFeatureKind_MutableDescriptorType];
        b32 has_bindless_path        = has_descriptor_heap || has_descriptor_buffer;
        if(!has_bindless_path){
            log_info("  Skipping device \"{}\": needs descriptor heaps, or descriptor buffers with mutable descriptor types, for bindless", fmt_cstr(device_properties.deviceName));
            continue;
        }
        if(!rb_vk_physical_device_swapchain_support(backend, dev, NULL)){
            log_info("  Skipping device \"{}\": no swapchain support", fmt_cstr(device_properties.deviceName));
            continue;
        }

        VkPhysicalDeviceFeatures device_features;
        vk->vkGetPhysicalDeviceFeatures(dev, &device_features);

        RB_VK_QueueFamilies queue_families = rb_vk_queue_families_select(backend, dev);
        b32 has_general_family = queue_families.available_count[RB_QueueKind_General / RB_QUEUE_PER_KIND_MAX] > 0;
        if(!has_general_family){
            log_info("  Skipping device \"{}\": no queue family with graphics, compute and present", fmt_cstr(device_properties.deviceName));
            continue;
        }

        i32 score = -1;
        if(device_properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU){
            score += 2000;
            is_integrated_gpu = false;
        }

        log_info("  Device \"{}\" suitable; queues general: {}, compute: {}, copy: {}; score: {}", fmt_cstr(device_properties.deviceName),
                 fmt_uint(queue_families.available_count[RB_QueueKind_General / RB_QUEUE_PER_KIND_MAX]),
                 fmt_uint(queue_families.available_count[RB_QueueKind_Compute / RB_QUEUE_PER_KIND_MAX]),
                 fmt_uint(queue_families.available_count[RB_QueueKind_Copy    / RB_QUEUE_PER_KIND_MAX]),
                 fmt_int(score));
        if(score > best_score){
            best_properties = device_properties;
            best_device.is_integrated_gpu = cast(b8)is_integrated_gpu;
            best_device.vk_gpu = dev;
            best_score = score;
        }
    }

    if(best_score < 0){
        FatalError("No suitable GPU found");
    }

    log_info("Selected device \"{}\"; score: {}", fmt_cstr(best_properties.deviceName), fmt_int(best_score));

    scratch_end(s);
    return best_device;
}

////////////////////////////////////////////////////////////////
/// VK to RB

internal RB_FormatKind
rb_vk_format_kind_from_vk_format(VkFormat texture_format)
{
    partial_switch_begin(texture_format){
    default: FatalError("Format not implemented");
    case VK_FORMAT_UNDEFINED: return RB_FormatKind_None;
    // 8‑bit formats
    case VK_FORMAT_R8_UNORM             : return RB_FormatKind_R8_Unorm;
    case VK_FORMAT_R8_UINT              : return RB_FormatKind_R8_Uint;
    case VK_FORMAT_R8_SRGB              : return RB_FormatKind_R8_Srgb;

    case VK_FORMAT_R8G8_UNORM           : return RB_FormatKind_Rg8_Unorm;
    case VK_FORMAT_R8G8_UINT            : return RB_FormatKind_Rg8_Uint;
    case VK_FORMAT_R8G8_SRGB            : return RB_FormatKind_Rg8_Srgb      ;
    // case VK_FORMAT_R8G8B8_UNORM         : return RB_FormatKind_RGB8_Unorm;
    // case VK_FORMAT_R8G8B8_SRGB          : return RB_FormatKind_RGB8_Srgb;
    case VK_FORMAT_R8G8B8A8_UNORM       : return RB_FormatKind_Rgba8_Unorm;
    case VK_FORMAT_R8G8B8A8_UINT        : return RB_FormatKind_Rgba8_Uint;
    case VK_FORMAT_R8G8B8A8_SRGB        : return RB_FormatKind_Rgba8_Srgb;
    case VK_FORMAT_B8G8R8A8_UNORM       : return RB_FormatKind_Bgra8_Unorm;
    case VK_FORMAT_B8G8R8A8_UINT        : return RB_FormatKind_Bgra8_Uint;
    case VK_FORMAT_B8G8R8A8_SRGB        : return RB_FormatKind_Bgra8_Srgb;
    case VK_FORMAT_R4G4B4A4_UNORM_PACK16: return RB_FormatKind_Rgba4_Unorm;

    case VK_FORMAT_R5G5B5A1_UNORM_PACK16: return RB_FormatKind_R5g5b5a1_Unorm;
    case VK_FORMAT_R5G6B5_UNORM_PACK16  : return RB_FormatKind_R5g6b5_Unorm ;
    case VK_FORMAT_A2B10G10R10_UNORM_PACK32: return RB_FormatKind_Rgb10a2_Unorm;
    // 16 / 32-bit integer and normalized formats
    case VK_FORMAT_R16_UNORM            : return RB_FormatKind_R16_Unorm;
    case VK_FORMAT_R16_UINT             : return RB_FormatKind_R16_Uint;
    case VK_FORMAT_R16G16_UNORM         : return RB_FormatKind_Rg16_Unorm;
    case VK_FORMAT_R16G16_UINT          : return RB_FormatKind_Rg16_Uint;
    case VK_FORMAT_R16G16B16A16_UNORM   : return RB_FormatKind_Rgba16_Unorm;
    case VK_FORMAT_R16G16B16A16_UINT    : return RB_FormatKind_Rgba16_Uint;
    case VK_FORMAT_R32_UINT             : return RB_FormatKind_R32_Uint;
    case VK_FORMAT_R32G32_UINT          : return RB_FormatKind_Rg32_Uint;
    case VK_FORMAT_R32G32B32_UINT       : return RB_FormatKind_Rgb32_Uint;
    case VK_FORMAT_R32G32B32A32_UINT    : return RB_FormatKind_Rgba32_Uint;
    // HDR / Float formats
    case VK_FORMAT_R16_SFLOAT           : return RB_FormatKind_R16_Float;
    case VK_FORMAT_R16G16_SFLOAT        : return RB_FormatKind_Rg16_Float;
    case VK_FORMAT_R16G16B16A16_SFLOAT  : return RB_FormatKind_Rgba16_Float;
    case VK_FORMAT_R32_SFLOAT           : return RB_FormatKind_R32_Float;
    case VK_FORMAT_R32G32_SFLOAT        : return RB_FormatKind_Rg32_Float;
    case VK_FORMAT_R32G32B32_SFLOAT     : return RB_FormatKind_Rgb32_Float;
    case VK_FORMAT_R32G32B32A32_SFLOAT  : return RB_FormatKind_Rgba32_Float;
    case VK_FORMAT_B10G11R11_UFLOAT_PACK32: return RB_FormatKind_Rg11b10_Float;
    // Depth / Stencil formats
    case VK_FORMAT_D16_UNORM            : return RB_FormatKind_D16_Unorm;
    case VK_FORMAT_D24_UNORM_S8_UINT    : return RB_FormatKind_D24_Unorm_S8_Uint;
    case VK_FORMAT_D32_SFLOAT           : return RB_FormatKind_D32_Float;
    case VK_FORMAT_D32_SFLOAT_S8_UINT   : return RB_FormatKind_D32_Float_S8_Uint;
    case VK_FORMAT_S8_UINT              : return RB_FormatKind_S8_Uint;
    // Block‑compressed formats
    // case VK_FORMAT_BC1_RGBA_UNORM_BLOCK : return RB_FormatKind_BC1;
    // case VK_FORMAT_BC1_RGBA_SRGB_BLOCK  : return RB_FormatKind_BC1_SRGB;
    case VK_FORMAT_EAC_R11G11_UNORM_BLOCK   : return RB_FormatKind_Eac_Rg;
    case VK_FORMAT_ASTC_4x4_SRGB_BLOCK      : return RB_FormatKind_Astc_4X4_Srgb;
    case VK_FORMAT_ASTC_4x4_UNORM_BLOCK     : return RB_FormatKind_Astc_4X4_Unorm;

    case VK_FORMAT_BC3_UNORM_BLOCK          : return RB_FormatKind_Bc3_Unorm;
    case VK_FORMAT_BC3_SRGB_BLOCK           : return RB_FormatKind_Bc3_Srgb;
    case VK_FORMAT_BC5_UNORM_BLOCK          : return RB_FormatKind_Bc5_Rg;
    case VK_FORMAT_BC6H_UFLOAT_BLOCK        : return RB_FormatKind_Bc6h_UFloat;
    case VK_FORMAT_BC6H_SFLOAT_BLOCK        : return RB_FormatKind_Bc6h_SFloat;
    case VK_FORMAT_BC7_UNORM_BLOCK          : return RB_FormatKind_Bc7_Unorm;
    case VK_FORMAT_BC7_SRGB_BLOCK           : return RB_FormatKind_Bc7_Srgb;
    // ETC2 formats
    // case VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK      : return RB_FormatKind_ETC2_RGB8;
    // case VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK    : return RB_FormatKind_ETC2_RGBA8;
    }partial_switch_end;
}

////////////////////////////////////////////////////////////////
/// RB to VK

internal VkFilter
rb_vk_filter_from_sampler_filter_kind(RB_SamplerFilterKind sampler_filter)
{
    switch(sampler_filter){
    default: FatalError("undefined sampler filter {}", fmt_uint(sampler_filter));
    case RB_SamplerFilterKind_Nearest: return VK_FILTER_NEAREST;
    case RB_SamplerFilterKind_Linear:  return VK_FILTER_LINEAR;
    case RB_SamplerFilterKind_Cubic:   return VK_FILTER_CUBIC_IMG;
    }
}

internal VkBlendOp
rb_vk_blend_op_from_blend_op_kind(RB_BlendOpKind blend_op)
{
    switch(blend_op){
        default: FatalError("undefined op {}", fmt_int(blend_op));
        case RB_BlendOpKind_Add:             return VK_BLEND_OP_ADD;
        case RB_BlendOpKind_Subtract:        return VK_BLEND_OP_SUBTRACT;
        case RB_BlendOpKind_ReverseSubtract: return VK_BLEND_OP_REVERSE_SUBTRACT;
        case RB_BlendOpKind_Min:             return VK_BLEND_OP_MIN;
        case RB_BlendOpKind_Max:             return VK_BLEND_OP_MAX;
    }
}

internal VkBlendFactor
rb_vk_blend_factor_from_blend_factor_kind(RB_BlendFactorKind blend_factor)
{
    switch(blend_factor){
    default: FatalError("undefined blend factor {}", fmt_int(blend_factor));
    case RB_BlendFactorKind_Zero:                  return VK_BLEND_FACTOR_ZERO;
    case RB_BlendFactorKind_One:                   return VK_BLEND_FACTOR_ONE;
    case RB_BlendFactorKind_SrcColor:              return VK_BLEND_FACTOR_SRC_COLOR;
    case RB_BlendFactorKind_OneMinusSrcColor:      return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
    case RB_BlendFactorKind_DstColor:              return VK_BLEND_FACTOR_DST_COLOR;
    case RB_BlendFactorKind_OneMinusDstColor:      return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
    case RB_BlendFactorKind_SrcAlpha:              return VK_BLEND_FACTOR_SRC_ALPHA;
    case RB_BlendFactorKind_OneMinusSrcAlpha:      return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case RB_BlendFactorKind_DstAlpha:              return VK_BLEND_FACTOR_DST_ALPHA;
    case RB_BlendFactorKind_OneMinusDstAlpha:      return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
    case RB_BlendFactorKind_ConstantColor:         return VK_BLEND_FACTOR_CONSTANT_COLOR;
    case RB_BlendFactorKind_OneMinusConstantColor: return VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR;
    case RB_BlendFactorKind_ConstantAlpha:         return VK_BLEND_FACTOR_CONSTANT_ALPHA;
    case RB_BlendFactorKind_OneMinusConstantAlpha: return VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA;
    case RB_BlendFactorKind_SrcAlphaSaturate:      return VK_BLEND_FACTOR_SRC_ALPHA_SATURATE;
    case RB_BlendFactorKind_Src1Color:             return VK_BLEND_FACTOR_SRC1_COLOR;
    case RB_BlendFactorKind_OneMinusSrc1Color:     return VK_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR;
    case RB_BlendFactorKind_Src1Alpha:             return VK_BLEND_FACTOR_SRC1_ALPHA;
    case RB_BlendFactorKind_OneMinusSrc1Alpha:     return VK_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA;

    }
}

internal VkSamplerMipmapMode
rb_vk_sampler_mipmap_mode_from_sampler_mipmap_filter_kind(RB_SamplerMipmapFilterKind sample_mipmap_mode)
{
    switch(sample_mipmap_mode){
    default: FatalError("undefined mip map mode {}", fmt_uint(sample_mipmap_mode));
    case RB_SamplerMipmapFilterKind_Nearest: return VK_SAMPLER_MIPMAP_MODE_NEAREST;
    case RB_SamplerMipmapFilterKind_Linear:  return VK_SAMPLER_MIPMAP_MODE_LINEAR;
    }
}

internal VkSamplerAddressMode
rb_vk_sampler_address_mode_from_sampler_address_mode_kind(RB_SamplerAddressModeKind address_mode)
{
    switch(address_mode){
    default: FatalError("undefined address mode {}", fmt_uint(address_mode));
    case RB_SamplerAddressModeKind_Repeat:              return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    case RB_SamplerAddressModeKind_MirroredRepeat:      return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    case RB_SamplerAddressModeKind_ClampToEdge:         return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    case RB_SamplerAddressModeKind_ClampToBorder:       return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    case RB_SamplerAddressModeKind_MirrorClampToEdge:   return VK_SAMPLER_ADDRESS_MODE_MIRROR_CLAMP_TO_EDGE;
    }
}

internal VkPresentModeKHR
rb_vk_present_mode_from_present_mode_kind(RB_PresentModeKind present_mode)
{
    switch(present_mode){
    case RB_PresentModeKind_Immediate:      return VK_PRESENT_MODE_IMMEDIATE_KHR;
    case RB_PresentModeKind_Mailbox:        return VK_PRESENT_MODE_MAILBOX_KHR;
    case RB_PresentModeKind_Fifo:           return VK_PRESENT_MODE_FIFO_KHR;
    case RB_PresentModeKind_FifoRelaxed:    return VK_PRESENT_MODE_FIFO_RELAXED_KHR;
    // case RB_PresentModeKind_FIFO_Count:
    default: log_warning("Unsupported requested present mode {}, defaulting to "
                  "VK_PRESENT_MODE_FIFO_KHR", fmt_uint(present_mode));
        return VK_PRESENT_MODE_FIFO_KHR;
    }
}

internal VkColorSpaceKHR
rb_vk_color_space_from_color_space_kind(RB_ColorSpaceKind color_space)
{
    VkColorSpaceKHR result = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    if(color_space == RB_ColorSpaceKind_ExtendedSrgbLinear){
        result = VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT;
    }
    return(result);
}

internal RB_ColorSpaceKind
rb_vk_color_space_kind_from_color_space(VkColorSpaceKHR color_space)
{
    RB_ColorSpaceKind result = RB_ColorSpaceKind_Srgb;
    if(color_space == VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT){
        result = RB_ColorSpaceKind_ExtendedSrgbLinear;
    }
    return(result);
}

internal VkImageType
rb_vk_image_type_from_texture_dimension_kind(RB_TextureDimensionKind texture_dimension)
{
    switch(texture_dimension){
    case RB_TextureDimensionKind_1D         : return VK_IMAGE_TYPE_1D;
    case RB_TextureDimensionKind_2D         : return VK_IMAGE_TYPE_2D;
    case RB_TextureDimensionKind_3D         : return VK_IMAGE_TYPE_3D;
    case RB_TextureDimensionKind_Array2D    : return VK_IMAGE_TYPE_2D;
    case RB_TextureDimensionKind_Cube       : return VK_IMAGE_TYPE_2D;
    case RB_TextureDimensionKind_CubeArray  : return VK_IMAGE_TYPE_2D;
    }
    FatalError("Invalid texture dimension");
}

internal VkImageViewType
rb_vk_image_view_type_from_texture_dimension_kind(RB_TextureDimensionKind texture_dimension)
{
    switch(texture_dimension){
    case RB_TextureDimensionKind_1D         : return VK_IMAGE_VIEW_TYPE_1D;
    case RB_TextureDimensionKind_2D         : return VK_IMAGE_VIEW_TYPE_2D;
    case RB_TextureDimensionKind_3D         : return VK_IMAGE_VIEW_TYPE_3D;
    case RB_TextureDimensionKind_Array2D    : return VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    case RB_TextureDimensionKind_Cube       : return VK_IMAGE_VIEW_TYPE_CUBE;
    case RB_TextureDimensionKind_CubeArray  : return VK_IMAGE_VIEW_TYPE_CUBE_ARRAY;
    }
    FatalError("Invalid texture dimension kind");
}

internal VkFormat
rb_vk_format_from_format_kind(RB_FormatKind texture_format)
{
    switch(texture_format){
    case RB_FormatKind_None          : return VK_FORMAT_UNDEFINED;
    // 8‑bit formats
    case RB_FormatKind_R8_Unorm      : return VK_FORMAT_R8_UNORM;
    case RB_FormatKind_R8_Uint       : return VK_FORMAT_R8_UINT;
    case RB_FormatKind_R8_Srgb       : return VK_FORMAT_R8_SRGB;
    case RB_FormatKind_Rg8_Unorm     : return VK_FORMAT_R8G8_UNORM;
    case RB_FormatKind_Rg8_Srgb      : return VK_FORMAT_R8G8_SRGB;
    case RB_FormatKind_Rgba4_Unorm   : return VK_FORMAT_R4G4B4A4_UNORM_PACK16;

    case RB_FormatKind_R5g5b5a1_Unorm: return VK_FORMAT_R5G5B5A1_UNORM_PACK16;
    case RB_FormatKind_R5g6b5_Unorm : return VK_FORMAT_R5G6B5_UNORM_PACK16;

    case RB_FormatKind_Rgba8_Unorm   : return VK_FORMAT_R8G8B8A8_UNORM;
    case RB_FormatKind_Rgba8_Srgb    : return VK_FORMAT_R8G8B8A8_SRGB;
    case RB_FormatKind_Bgra8_Unorm   : return VK_FORMAT_B8G8R8A8_UNORM;
    case RB_FormatKind_Bgra8_Srgb    : return VK_FORMAT_B8G8R8A8_SRGB;
    // UINT formats
    case RB_FormatKind_Rg8_Uint      : return VK_FORMAT_R8G8_UINT;
    case RB_FormatKind_Rgba8_Uint    : return VK_FORMAT_R8G8B8A8_UINT;
    case RB_FormatKind_Bgra8_Uint    : return VK_FORMAT_B8G8R8A8_UINT;
    case RB_FormatKind_R16_Uint      : return VK_FORMAT_R16_UINT;
    case RB_FormatKind_Rg16_Uint     : return VK_FORMAT_R16G16_UINT;
    case RB_FormatKind_Rgba16_Uint   : return VK_FORMAT_R16G16B16A16_UINT;
    case RB_FormatKind_R32_Uint      : return VK_FORMAT_R32_UINT;
    case RB_FormatKind_Rg32_Uint     : return VK_FORMAT_R32G32_UINT;
    case RB_FormatKind_Rgb32_Uint    : return VK_FORMAT_R32G32B32_UINT;
    case RB_FormatKind_Rgba32_Uint   : return VK_FORMAT_R32G32B32A32_UINT;
    // 16-bit UNORM formats
    case RB_FormatKind_R16_Unorm     : return VK_FORMAT_R16_UNORM;
    case RB_FormatKind_Rg16_Unorm    : return VK_FORMAT_R16G16_UNORM;
    case RB_FormatKind_Rgba16_Unorm  : return VK_FORMAT_R16G16B16A16_UNORM;
    // HDR / Float formats
    case RB_FormatKind_R16_Float     : return VK_FORMAT_R16_SFLOAT;
    case RB_FormatKind_Rg16_Float    : return VK_FORMAT_R16G16_SFLOAT;
    case RB_FormatKind_Rgba16_Float  : return VK_FORMAT_R16G16B16A16_SFLOAT;
    case RB_FormatKind_R32_Float     : return VK_FORMAT_R32_SFLOAT;
    case RB_FormatKind_Rg32_Float    : return VK_FORMAT_R32G32_SFLOAT;
    case RB_FormatKind_Rgb32_Float   : return VK_FORMAT_R32G32B32_SFLOAT;
    case RB_FormatKind_Rgba32_Float  : return VK_FORMAT_R32G32B32A32_SFLOAT;
    // Special / packed formats
    case RB_FormatKind_Rgb10a2_Unorm : return VK_FORMAT_A2B10G10R10_UNORM_PACK32;
    case RB_FormatKind_Rg11b10_Float : return VK_FORMAT_B10G11R11_UFLOAT_PACK32;
    // Depth / Stencil formats
    case RB_FormatKind_D16_Unorm         : return VK_FORMAT_D16_UNORM;
    case RB_FormatKind_D24_Unorm_S8_Uint : return VK_FORMAT_D24_UNORM_S8_UINT;
    case RB_FormatKind_D32_Float         : return VK_FORMAT_D32_SFLOAT;
    case RB_FormatKind_S8_Uint           : return VK_FORMAT_S8_UINT;
    case RB_FormatKind_D32_Float_S8_Uint : return VK_FORMAT_D32_SFLOAT_S8_UINT;
    // Block‑compressed formats
    case RB_FormatKind_Eac_Rg         : return VK_FORMAT_EAC_R11G11_UNORM_BLOCK;
    case RB_FormatKind_Astc_4X4_Srgb  : return VK_FORMAT_ASTC_4x4_SRGB_BLOCK;
    case RB_FormatKind_Astc_4X4_Unorm : return VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
    case RB_FormatKind_Bc3_Unorm      : return VK_FORMAT_BC3_UNORM_BLOCK;
    case RB_FormatKind_Bc3_Srgb       : return VK_FORMAT_BC3_SRGB_BLOCK;
    case RB_FormatKind_Bc5_Rg         : return VK_FORMAT_BC5_UNORM_BLOCK;
    case RB_FormatKind_Bc6h_UFloat    : return VK_FORMAT_BC6H_UFLOAT_BLOCK;
    case RB_FormatKind_Bc6h_SFloat    : return VK_FORMAT_BC6H_SFLOAT_BLOCK;
    case RB_FormatKind_Bc7_Unorm      : return VK_FORMAT_BC7_UNORM_BLOCK;
    case RB_FormatKind_Bc7_Srgb       : return VK_FORMAT_BC7_SRGB_BLOCK;
    }
    FatalError("Invalid rn texture format kind");
}

internal VkCullModeFlags
rb_vk_cull_mode_flags_from_cull_mode_kind(RB_CullModeKind kind)
{
    switch(kind){
    case RB_CullModeKind_None:   return VK_CULL_MODE_NONE;
    case RB_CullModeKind_Front:  return VK_CULL_MODE_FRONT_BIT;
    case RB_CullModeKind_Back:   return VK_CULL_MODE_BACK_BIT;
    case RB_CullModeKind_FrontAndBack: return VK_CULL_MODE_FRONT_AND_BACK;
    }
    log_warning("Invalid cull mode kind {}, returning VK_CULL_MODE_NONE", fmt_uint(kind));
    return VK_CULL_MODE_NONE;
}

internal VkCompareOp
rb_vk_compare_op_from_compare_op_kind(RB_CompareOpKind kind)
{
    switch(kind){
    case RB_CompareOpKind_Always:         return VK_COMPARE_OP_ALWAYS;
    case RB_CompareOpKind_Never:          return VK_COMPARE_OP_NEVER;
    case RB_CompareOpKind_Less:           return VK_COMPARE_OP_LESS;
    case RB_CompareOpKind_Equal:          return VK_COMPARE_OP_EQUAL;
    case RB_CompareOpKind_LessOrEqual:    return VK_COMPARE_OP_LESS_OR_EQUAL;
    case RB_CompareOpKind_Greater:        return VK_COMPARE_OP_GREATER;
    case RB_CompareOpKind_NotEqual:       return VK_COMPARE_OP_NOT_EQUAL;
    case RB_CompareOpKind_GreaterOrEqual: return VK_COMPARE_OP_GREATER_OR_EQUAL;
    }
    log_warning("Invalid compare op {} , returning VK_COMPARE_OP_ALWAYS", fmt_int(kind));
    return VK_COMPARE_OP_ALWAYS;
}

internal VkStencilOp
rb_vk_stencil_op_from_stencil_op_kind(RB_StencilOpKind kind)
{
    switch(kind){
    case RB_StencilOpKind_Keep:              return VK_STENCIL_OP_KEEP;
    case RB_StencilOpKind_Zero:              return VK_STENCIL_OP_ZERO;
    case RB_StencilOpKind_Replace:           return VK_STENCIL_OP_REPLACE;
    case RB_StencilOpKind_IncrementAndClamp: return VK_STENCIL_OP_INCREMENT_AND_CLAMP;
    case RB_StencilOpKind_DecrementAndClamp: return VK_STENCIL_OP_DECREMENT_AND_CLAMP;
    case RB_StencilOpKind_Invert:            return VK_STENCIL_OP_INVERT;
    case RB_StencilOpKind_IncrementAndWrap:  return VK_STENCIL_OP_INCREMENT_AND_WRAP;
    case RB_StencilOpKind_DecrementAndWrap:  return VK_STENCIL_OP_DECREMENT_AND_WRAP;
    }
    log_warning("Invalid stencil op {}, returning VK_STENCIL_OP_KEEP", fmt_int(kind));
    return VK_STENCIL_OP_KEEP;
}

////////////////////////////////////////////////////////////////
/// Vk misc helpers

internal void
rb_vk_image_transition(
    RB_VK_Procedures *vk,
    VkCommandBuffer cmd,
    VkImage image,
    VkImageAspectFlags aspect_mask,
    VkImageLayout current_layout,
    VkImageLayout new_layout)
{
    VkDependencyInfo dep_info = {
        .sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &(VkImageMemoryBarrier2){
            .sType            = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask     = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .srcAccessMask    = VK_ACCESS_2_MEMORY_WRITE_BIT,
            .dstStageMask     = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .dstAccessMask    = VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT,
            .oldLayout        = current_layout,
            .newLayout        = new_layout,
            .image            = image,
            .subresourceRange = (VkImageSubresourceRange){
                .aspectMask = aspect_mask,
                .baseMipLevel = 0,
                .levelCount = VK_REMAINING_MIP_LEVELS, // 1 ?
                .baseArrayLayer = 0,
                .layerCount = VK_REMAINING_ARRAY_LAYERS, // 1 ?
            }
        } ,
    };
    vk->vkCmdPipelineBarrier2(cmd, &dep_info);
}


internal inline VKAPI_ATTR u32 VKAPI_CALL
rb_vk_debug_callback(
    VkDebugUtilsMessageSeverityFlagBitsEXT message_severity,
    VkDebugUtilsMessageTypeFlagsEXT message_type,
    const VkDebugUtilsMessengerCallbackDataEXT* callback_data,
    void* user_data)
{
    RB_VK_BackendCtx *backend = cast(RB_VK_BackendCtx*) user_data;
    RB_DebugMessage msg = {
        .backend_kind = RB_BackendKind_Vk,
        .severity    = RB_DebugSeverity_Info,
        .id          = callback_data->messageIdNumber,
        .native      = cast(void*)callback_data,
    };
    if(message_severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT){           msg.severity = RB_DebugSeverity_Error;
    }else if(message_severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT){   msg.severity = RB_DebugSeverity_Warning; }

    if(message_type & VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT){     msg.categories |= RB_DebugCategoryBit_General; }
    if(message_type & VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT){  msg.categories |= RB_DebugCategoryBit_Validation; }
    if(message_type & VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT){ msg.categories |= RB_DebugCategoryBit_Performance; }

    if(callback_data->pMessageIdName){  msg.id_name = str8_from_cstring(cast(char*)callback_data->pMessageIdName); }
    if(callback_data->pMessage){        msg.text = str8_from_cstring(cast(char*)callback_data->pMessage); }
    backend->desc.debug_message_proc(&msg, backend->desc.debug_message_user_data);
    return VK_FALSE;
}

internal inline VKAPI_ATTR void VKAPI_CALL
rb_vk_resource_set_name(RB_VK_BackendCtx *backend, VkObjectType type, u64 handle, String8 name)
{
    if(!DOT_ENABLED(RB_VK_DEBUG_UTILS_ENABLE)){ return; }

    RB_VK_Procedures *vk = &backend->procedures;
    Scratch s = scratch_begin(0,0);
    String8 tmp = str8_copy(s.arena, name);

    VkDebugUtilsObjectNameInfoEXT debug_utils_info = {0};
    debug_utils_info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
    debug_utils_info.objectType = type;
    debug_utils_info.objectHandle = handle;
    debug_utils_info.pObjectName = tmp.cstr;

    vk->vkSetDebugUtilsObjectNameEXT(backend->device.vk_device, &debug_utils_info);
    scratch_end(s);
}

internal VkImageAspectFlags
rb_vk_aspect_from_format(RB_FormatKind format)
{
    const RB_TextureFormatInfo format_info = rb_texture_format_info_from_format(format);
    VkImageAspectFlags aspect = 0;
    aspect |= DOT_BITS_MATCH(format_info.format_flags, RB_TextureFormatBit_Depth)   ? VK_IMAGE_ASPECT_DEPTH_BIT : 0;
    aspect |= DOT_BITS_MATCH(format_info.format_flags, RB_TextureFormatBit_Stencil) ? VK_IMAGE_ASPECT_STENCIL_BIT : 0;
    return(aspect ? aspect : VK_IMAGE_ASPECT_COLOR_BIT);
}

internal VkImageUsageFlags
rb_vk_image_usage_from_texture_usage(RB_FormatKind format, RB_TextureUsageFlags usage)
{
    VkImageUsageFlags image_usage = VK_IMAGE_USAGE_SAMPLED_BIT;
    image_usage |= DOT_BITS_MATCH(usage, RB_TextureUsageBit_Compute) ? VK_IMAGE_USAGE_STORAGE_BIT : 0;
    if(rb_vk_aspect_from_format(format) != VK_IMAGE_ASPECT_COLOR_BIT){
        image_usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    }else{
        image_usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        image_usage |= DOT_BITS_MATCH(usage, RB_TextureUsageBit_RenderTarget) ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : 0;
    }
    return(image_usage);
}

internal VkFormatFeatureFlags2
rb_vk_format_features_from_image_usage(VkImageUsageFlags image_usage)
{
    VkFormatFeatureFlags2 features = 0;
    features |= DOT_BITS_MATCH(image_usage, VK_IMAGE_USAGE_SAMPLED_BIT)                  ? VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT : 0;
    features |= DOT_BITS_MATCH(image_usage, VK_IMAGE_USAGE_STORAGE_BIT)                  ? VK_FORMAT_FEATURE_2_STORAGE_IMAGE_BIT | VK_FORMAT_FEATURE_2_STORAGE_READ_WITHOUT_FORMAT_BIT | VK_FORMAT_FEATURE_2_STORAGE_WRITE_WITHOUT_FORMAT_BIT : 0;
    features |= DOT_BITS_MATCH(image_usage, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)         ? VK_FORMAT_FEATURE_2_COLOR_ATTACHMENT_BIT : 0;
    features |= DOT_BITS_MATCH(image_usage, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) ? VK_FORMAT_FEATURE_2_DEPTH_STENCIL_ATTACHMENT_BIT : 0;
    features |= DOT_BITS_MATCH(image_usage, VK_IMAGE_USAGE_TRANSFER_SRC_BIT)             ? VK_FORMAT_FEATURE_2_TRANSFER_SRC_BIT : 0;
    features |= DOT_BITS_MATCH(image_usage, VK_IMAGE_USAGE_TRANSFER_DST_BIT)             ? VK_FORMAT_FEATURE_2_TRANSFER_DST_BIT : 0;
    return(features);
}

internal b32
rb_vk_texture_format_supported(RB_Device device_h, RB_FormatKind format_kind, RB_TextureUsageFlags usage)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device_h);
    VkImageUsageFlags     image_usage       = rb_vk_image_usage_from_texture_usage(format_kind, usage);
    VkFormatFeatureFlags2 required_features = rb_vk_format_features_from_image_usage(image_usage);
    VkFormatFeatureFlags2 features          = backend->device.optimal_tiling_format_features[format_kind];
    b32 is_supported = DOT_BITS_MATCH(features, required_features);
    return(is_supported);
}

internal void
rb_vk_image_create_info_from_texture_desc(RB_VK_BackendCtx *backend, RB_TextureDesc *desc, RB_VK_ImageCreateInfo *create_info)
{
    MemoryZeroStruct(create_info);
    b32 is_cube = desc->dimension_kind == RB_TextureDimensionKind_Cube || desc->dimension_kind == RB_TextureDimensionKind_CubeArray;

    VkImageCreateInfo *info = &create_info->image_info;
    info->sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info->flags         = is_cube ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
    info->imageType     = rb_vk_image_type_from_texture_dimension_kind(desc->dimension_kind);
    info->format        = rb_vk_format_from_format_kind(desc->format_kind);
    info->extent        = (VkExtent3D){desc->width, desc->height, desc->depth};
    info->mipLevels     = desc->mip_levels;
    info->arrayLayers   = desc->array_layers;
    info->samples       = VK_SAMPLE_COUNT_1_BIT;
    info->tiling        = VK_IMAGE_TILING_OPTIMAL;
    info->usage         = rb_vk_image_usage_from_texture_usage(desc->format_kind, desc->texture_usage_flags);
    info->sharingMode   = rb_vk_sharing_mode(&backend->device);
    info->queueFamilyIndexCount = backend->device.used_queue_family_count;
    info->pQueueFamilyIndices   = backend->device.used_queue_family_indices;
    info->initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VkFormatFeatureFlags2 sampled_features = VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT;
    VkFormatFeatureFlags2 storage_features = rb_vk_format_features_from_image_usage(VK_IMAGE_USAGE_STORAGE_BIT);
    b32 has_storage_usage = DOT_BITS_MATCH(info->usage, VK_IMAGE_USAGE_STORAGE_BIT);
    u32 view_format_count = 0;
    create_info->view_formats[view_format_count++] = info->format;
    if(desc->is_format_mutable){
        for EACH_NON_ZERO_ENUM_VAL(RB_FormatKind, view_format){
            b32 is_other_compatible_format = view_format != desc->format_kind && rb_texture_format_view_compatible(desc->format_kind, view_format);
            if(!is_other_compatible_format){
                continue;
            }
            VkFormatFeatureFlags2 view_features = backend->device.optimal_tiling_format_features[view_format];
            b32 is_sampleable = DOT_BITS_MATCH(view_features, sampled_features);
            b32 is_storable   = has_storage_usage && DOT_BITS_MATCH(view_features, storage_features);
            if(!is_sampleable && !is_storable){
                continue;
            }
            create_info->view_formats[view_format_count++] = rb_vk_format_from_format_kind(view_format);
        }
    }

    if(view_format_count > 1){
        create_info->format_list.sType           = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO;
        create_info->format_list.viewFormatCount = view_format_count;
        create_info->format_list.pViewFormats    = create_info->view_formats;
        info->flags |= VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
        info->pNext  = &create_info->format_list;
    }
}

internal RB_Texture
rb_vk_texture_create(RB_TextureDesc *desc, RB_TextureHeap heap_h, i64 offset)
{
    Assert(desc, "Missing texture desc");
    RB_VK_TextureHeap *heap = RB_HANDLE_UNPACK(RB_VK_TextureHeap*, heap_h);
    Assert(heap, "Texture '{}' needs a texture heap to be placed in", fmt_str8(desc->debug_name));
    RB_VK_BackendCtx *backend = heap->backend;
    RB_VK_Procedures *vk = &backend->procedures;

    RB_VK_Texture *texture = SLL_STACK_POP_Z(backend->texture_free);
    if(!texture){
        texture = push_struct_no_zero(backend->permanent_arena, RB_VK_Texture);
    }
    RB_VK_ImageCreateInfo image_create_info;
    rb_vk_image_create_info_from_texture_desc(backend, desc, &image_create_info);
    texture->backend            = backend;
    texture->vk_extent3d        = image_create_info.image_info.extent;
    texture->vk_format          = image_create_info.image_info.format;
    texture->vk_aspect          = rb_vk_aspect_from_format(desc->format_kind);
    texture->vk_view_type       = rb_vk_image_view_type_from_texture_dimension_kind(desc->dimension_kind);
    DOT_DebugNameSet(texture->debug_name, desc->debug_name);

    VkDevice vk_device = backend->device.vk_device;
    RB_VK_CHECK(vk->vkCreateImage(vk_device, &image_create_info.image_info, NULL, &texture->vk_image));
    RB_VK_CHECK(vk->vkBindImageMemory(vk_device, texture->vk_image, heap->vk_memory, cast(u64)offset));
    rb_vk_resource_set_name(backend, VK_OBJECT_TYPE_IMAGE, cast(u64)texture->vk_image, desc->debug_name);

    RB_Texture h = RB_HANDLE_PACK(RB_Texture, RB_BackendKind_Vk, texture);
    return(h);
}

internal void
rb_vk_cmd_list_texture_initialize(RB_CommandList cmd_list_h, RB_Texture *textures, u32 texture_count)
{
    if(!texture_count){
        return;
    }
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Procedures *vk = &cmd->allocator->backend->procedures;
    Scratch s = scratch_begin(0,0);
    VkImageMemoryBarrier2 *barriers = push_array(s.arena, VkImageMemoryBarrier2, texture_count);
    for(u32 i = 0; i < texture_count; ++i){
        RB_VK_Texture *texture = RB_HANDLE_UNPACK(RB_VK_Texture*, textures[i]);
        barriers[i] = (VkImageMemoryBarrier2){
            .sType            = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask     = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .srcAccessMask    = VK_ACCESS_2_MEMORY_WRITE_BIT,
            .dstStageMask     = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .dstAccessMask    = VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT,
            .oldLayout        = VK_IMAGE_LAYOUT_UNDEFINED,
            .newLayout        = VK_IMAGE_LAYOUT_GENERAL,
            .image            = texture->vk_image,
            .subresourceRange = (VkImageSubresourceRange){
                .aspectMask     = texture->vk_aspect,
                .baseMipLevel   = 0,
                .levelCount     = VK_REMAINING_MIP_LEVELS,
                .baseArrayLayer = 0,
                .layerCount     = VK_REMAINING_ARRAY_LAYERS,
            },
        };
    }
    VkDependencyInfo dep_info = {
        .sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = texture_count,
        .pImageMemoryBarriers    = barriers,
    };
    vk->vkCmdPipelineBarrier2(cmd->vk_cmd, &dep_info);
    scratch_end(s);
}

internal RB_VK_DescriptorHeapLayout
rb_vk_descriptor_heap_layout(RB_VK_BackendCtx *backend, RB_MemoryKind kind)
{
    VkPhysicalDeviceDescriptorHeapPropertiesEXT *p = &backend->bindless_info.heap_properties;
    RB_VK_DescriptorHeapLayout layout = {0};
    if(kind == RB_MemoryKind_TextureDescriptorHeap){
        layout.descriptor_size    = p->imageDescriptorSize;
        layout.reserved_alignment = DOT_MAX(p->imageDescriptorAlignment, p->bufferDescriptorAlignment);
        layout.reserved_size      = p->minResourceHeapReservedRange;
        layout.heap_alignment     = p->resourceHeapAlignment;
    }else{
        Assert(kind == RB_MemoryKind_SamplerDescriptorHeap, "Not a descriptor heap kind ({})", fmt_int(kind));
        layout.descriptor_size    = p->samplerDescriptorSize;
        layout.reserved_alignment = p->samplerDescriptorAlignment;
        layout.reserved_size      = p->minSamplerHeapReservedRange;
        layout.heap_alignment     = p->samplerHeapAlignment;
    }
    return(layout);
}

internal VkHostAddressRangeEXT
rb_vk_descriptor_heap_slot(RB_GpuHeap heap_h, RB_MemoryKind memory_kind, u32 index)
{
    RB_VK_GpuHeap *heap = RB_HANDLE_UNPACK(RB_VK_GpuHeap*, heap_h);
    Assert(heap && heap->memory_kind == memory_kind, "Descriptor written into a heap of the wrong memory kind");

    RB_VK_DescriptorHeapLayout layout = rb_vk_descriptor_heap_layout(heap->backend, memory_kind);
    u64 descriptor_size = layout.descriptor_size;
    u64 offset = cast(u64) index * descriptor_size;
    Assert(offset + descriptor_size <= cast(u64) heap->size, "Descriptor index {} out of range", fmt_uint(index));

    VkHostAddressRangeEXT range = {0};
    range.address = cast(u8*) heap->memory.cpu_base + offset;
    range.size    = descriptor_size;
    return(range);
}

internal VkMutableDescriptorTypeCreateInfoEXT
rb_vk_texture_mutable_info(void)
{
    VkMutableDescriptorTypeCreateInfoEXT info = {0};
    info.sType                          = VK_STRUCTURE_TYPE_MUTABLE_DESCRIPTOR_TYPE_CREATE_INFO_EXT;
    info.mutableDescriptorTypeListCount = 1;
    info.pMutableDescriptorTypeLists    = &rb_vk_g_texture_descriptor_type_list;
    return(info);
}

internal VkDescriptorSetLayout
rb_vk_descriptor_set_layout_single(RB_VK_BackendCtx *backend, u32 binding, VkDescriptorType type, u32 max_count, VkMutableDescriptorTypeCreateInfoEXT *mutable_info)
{
    RB_VK_Procedures *vk = &backend->procedures;
    VkDescriptorSetLayoutBinding layout_binding = {0};
    layout_binding.binding         = binding;
    layout_binding.descriptorType  = type;
    layout_binding.descriptorCount = max_count;
    layout_binding.stageFlags      = VK_SHADER_STAGE_ALL;

    VkDescriptorBindingFlags binding_flags = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT
        | VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT;

    VkDescriptorSetLayoutBindingFlagsCreateInfo binding_flags_info = {0};
    binding_flags_info.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
    binding_flags_info.pNext         = mutable_info;
    binding_flags_info.bindingCount  = 1;
    binding_flags_info.pBindingFlags = &binding_flags;

    VkDescriptorSetLayoutCreateInfo layout_info = {0};
    layout_info.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layout_info.pNext        = &binding_flags_info;
    layout_info.flags        = VK_DESCRIPTOR_SET_LAYOUT_CREATE_DESCRIPTOR_BUFFER_BIT_EXT;
    layout_info.bindingCount = 1;
    layout_info.pBindings    = &layout_binding;

    VkDescriptorSetLayout layout = VK_NULL_HANDLE;
    RB_VK_CHECK(vk->vkCreateDescriptorSetLayout(backend->device.vk_device, &layout_info, NULL, &layout));
    return(layout);
}

internal void
rb_vk_descriptor_buffer_layout_create(RB_VK_BackendCtx *backend)
{
    RB_VK_DescriptorBufferLayout *layout = &backend->bindless_info.descriptor_buffer_layout;
    RB_BindlessLayout *bindless = &backend->desc.bindless_layout;
    VkDevice vk_device = backend->device.vk_device;
    RB_VK_Procedures *vk = &backend->procedures;

    VkPhysicalDeviceDescriptorBufferPropertiesEXT *properties = &layout->properties;
    properties->sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_PROPERTIES_EXT;
    VkPhysicalDeviceProperties2 properties2 = {0};
    properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    properties2.pNext = properties;
    vk->vkGetPhysicalDeviceProperties2(backend->device.vk_gpu, &properties2);

    u64 texture_descriptor_size = DOT_MAX(properties->sampledImageDescriptorSize, properties->storageImageDescriptorSize);
    layout->texture_descriptor_size = cast(i64)texture_descriptor_size;

    VkPhysicalDeviceLimits *limits = &backend->device.device_properties->limits;
    u64 sampler_range_limit = properties->maxSamplerDescriptorBufferRange / properties->samplerDescriptorSize;
    u64 texture_range_limit = properties->maxResourceDescriptorBufferRange / texture_descriptor_size;
    u64 sampler_limit = DOT_MIN(limits->maxPerStageDescriptorSamplers, limits->maxDescriptorSetSamplers);
    u64 sampled_limit = DOT_MIN(limits->maxPerStageDescriptorSampledImages, limits->maxDescriptorSetSampledImages);
    u64 storage_limit = DOT_MIN(limits->maxPerStageDescriptorStorageImages, limits->maxDescriptorSetStorageImages);
    u64 texture_limit = DOT_MIN(sampled_limit, storage_limit);
    layout->sampler_max = cast(u32)DOT_MIN(cast(u64)RB_VK_SAMPLER_DESCRIPTOR_MAX, DOT_MIN(sampler_limit, sampler_range_limit));
    layout->texture_max = cast(u32)DOT_MIN(cast(u64)RB_VK_TEXTURE_DESCRIPTOR_MAX, DOT_MIN(texture_limit, texture_range_limit));

    VkMutableDescriptorTypeCreateInfoEXT mutable_info = rb_vk_texture_mutable_info();
    layout->vk_texture_set_layout = rb_vk_descriptor_set_layout_single(backend, bindless->texture_binding, VK_DESCRIPTOR_TYPE_MUTABLE_EXT, layout->texture_max, &mutable_info);
    layout->vk_sampler_set_layout = rb_vk_descriptor_set_layout_single(backend, bindless->sampler_binding, VK_DESCRIPTOR_TYPE_SAMPLER, layout->sampler_max, NULL);

    VkDeviceSize texture_binding_offset = 0;
    VkDeviceSize sampler_binding_offset = 0;
    vk->vkGetDescriptorSetLayoutBindingOffsetEXT(vk_device, layout->vk_texture_set_layout, bindless->texture_binding, &texture_binding_offset);
    vk->vkGetDescriptorSetLayoutBindingOffsetEXT(vk_device, layout->vk_sampler_set_layout, bindless->sampler_binding, &sampler_binding_offset);
    layout->texture_binding_offset = cast(i64)texture_binding_offset;
    layout->sampler_binding_offset = cast(i64)sampler_binding_offset;

    VkDescriptorSetLayout set_layouts[RB_VK_BINDLESS_SET_COUNT] = {0};
    set_layouts[bindless->texture_set] = layout->vk_texture_set_layout;
    set_layouts[bindless->sampler_set] = layout->vk_sampler_set_layout;

    VkPushConstantRange push_range = {0};
    push_range.stageFlags = VK_SHADER_STAGE_ALL;
    push_range.size       = sizeof(RB_GpuAddress);

    VkPipelineLayoutCreateInfo pipeline_layout_info = {0};
    pipeline_layout_info.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipeline_layout_info.setLayoutCount         = CountOfArray(set_layouts);
    pipeline_layout_info.pSetLayouts            = set_layouts;
    pipeline_layout_info.pushConstantRangeCount = 1;
    pipeline_layout_info.pPushConstantRanges    = &push_range;
    RB_VK_CHECK(vk->vkCreatePipelineLayout(vk_device, &pipeline_layout_info, NULL, &layout->vk_pipeline_layout));
}

internal void
rb_vk_descriptor_buffer_layout_destroy(RB_VK_BackendCtx *backend)
{
    RB_VK_DescriptorBufferLayout *layout = &backend->bindless_info.descriptor_buffer_layout;
    VkDevice vk_device = backend->device.vk_device;
    RB_VK_Procedures *vk = &backend->procedures;
    vk->vkDestroyPipelineLayout(vk_device, layout->vk_pipeline_layout, NULL);
    vk->vkDestroyDescriptorSetLayout(vk_device, layout->vk_texture_set_layout, NULL);
    vk->vkDestroyDescriptorSetLayout(vk_device, layout->vk_sampler_set_layout, NULL);
}

internal i64
rb_vk_descriptor_buffer_descriptor_size(RB_VK_BackendCtx *backend, RB_MemoryKind kind)
{
    RB_VK_DescriptorBufferLayout *layout = &backend->bindless_info.descriptor_buffer_layout;
    i64 descriptor_size = layout->texture_descriptor_size;
    if(kind != RB_MemoryKind_TextureDescriptorHeap){
        Assert(kind == RB_MemoryKind_SamplerDescriptorHeap, "Not a descriptor heap kind ({})", fmt_int(kind));
        descriptor_size = cast(i64)layout->properties.samplerDescriptorSize;
    }
    return(descriptor_size);
}

internal i64
rb_vk_descriptor_buffer_binding_offset(RB_VK_BackendCtx *backend, RB_MemoryKind kind)
{
    RB_VK_DescriptorBufferLayout *layout = &backend->bindless_info.descriptor_buffer_layout;
    i64 binding_offset = layout->texture_binding_offset;
    if(kind != RB_MemoryKind_TextureDescriptorHeap){
        Assert(kind == RB_MemoryKind_SamplerDescriptorHeap, "Not a descriptor heap kind ({})", fmt_int(kind));
        binding_offset = layout->sampler_binding_offset;
    }
    return(binding_offset);
}

internal i64
rb_vk_descriptor_buffer_slot_count(RB_VK_GpuHeap *heap)
{
    i64 descriptor_size = rb_vk_descriptor_buffer_descriptor_size(heap->backend, heap->memory_kind);
    i64 slot_count      = heap->size / descriptor_size;
    return(slot_count);
}

internal void *
rb_vk_descriptor_buffer_slot(RB_VK_GpuHeap *heap, u32 index)
{
    i64 slot_count = rb_vk_descriptor_buffer_slot_count(heap);
    Assert(cast(i64)index < slot_count, "Descriptor index {} out of range ({} slots)", fmt_uint(index), fmt_int(slot_count));
    i64 descriptor_size = rb_vk_descriptor_buffer_descriptor_size(heap->backend, heap->memory_kind);
    i64 binding_offset  = rb_vk_descriptor_buffer_binding_offset(heap->backend, heap->memory_kind);
    i64 slot_offset     = binding_offset + cast(i64)index * descriptor_size;
    void *slot = cast(u8*)heap->memory.cpu_base + slot_offset;
    return(slot);
}

internal void
rb_vk_descriptor_buffer_objects_create(RB_VK_GpuHeap *heap)
{
    RB_VK_BackendCtx *backend = heap->backend;
    RB_VK_DescriptorBufferLayout *layout = &backend->bindless_info.descriptor_buffer_layout;
    b32 is_texture_heap = heap->memory_kind == RB_MemoryKind_TextureDescriptorHeap;
    u32 max_count  = is_texture_heap ? layout->texture_max : layout->sampler_max;
    i64 slot_count = rb_vk_descriptor_buffer_slot_count(heap);
    Assert(slot_count > 0 && slot_count <= cast(i64)max_count, "Descriptor heap of {} slots exceeds the device's {}", fmt_int(slot_count), fmt_uint(max_count));

    if(is_texture_heap){
        heap->vk_image_views = push_array(backend->permanent_arena, VkImageView, cast(u64)slot_count);
    }else{
        heap->vk_samplers = push_array(backend->permanent_arena, VkSampler, cast(u64)slot_count);
    }
}

internal void
rb_vk_descriptor_buffer_objects_destroy(RB_VK_GpuHeap *heap)
{
    VkDevice vk_device = heap->backend->device.vk_device;
    RB_VK_Procedures *vk = &heap->backend->procedures;
    if(heap->vk_image_views){
        i64 slot_count = rb_vk_descriptor_buffer_slot_count(heap);
        for(i64 i = 0; i < slot_count; ++i){
            vk->vkDestroyImageView(vk_device, heap->vk_image_views[i], NULL);
        }
    }
    if(heap->vk_samplers){
        i64 slot_count = rb_vk_descriptor_buffer_slot_count(heap);
        for(i64 i = 0; i < slot_count; ++i){
            vk->vkDestroySampler(vk_device, heap->vk_samplers[i], NULL);
        }
    }
}

internal void
rb_vk_descriptor_buffers_bind(RB_VK_CommandList *cmd, RB_VK_GpuHeap *texture_heap, RB_VK_GpuHeap *sampler_heap)
{
    RB_VK_BackendCtx  *backend  = cmd->allocator->backend;
    RB_VK_Procedures  *vk       = &backend->procedures;
    RB_BindlessLayout *bindless = &backend->desc.bindless_layout;
    u32 texture_buffer_index = 0;
    u32 sampler_buffer_index = 1;

    VkDescriptorBufferBindingInfoEXT binding_infos[RB_VK_BINDLESS_SET_COUNT] = {0};
    binding_infos[texture_buffer_index].sType   = VK_STRUCTURE_TYPE_DESCRIPTOR_BUFFER_BINDING_INFO_EXT;
    binding_infos[texture_buffer_index].address = texture_heap->memory.gpu_base;
    binding_infos[texture_buffer_index].usage   = VK_BUFFER_USAGE_RESOURCE_DESCRIPTOR_BUFFER_BIT_EXT;
    binding_infos[sampler_buffer_index].sType   = VK_STRUCTURE_TYPE_DESCRIPTOR_BUFFER_BINDING_INFO_EXT;
    binding_infos[sampler_buffer_index].address = sampler_heap->memory.gpu_base;
    binding_infos[sampler_buffer_index].usage   = VK_BUFFER_USAGE_SAMPLER_DESCRIPTOR_BUFFER_BIT_EXT;
    vk->vkCmdBindDescriptorBuffersEXT(cmd->vk_cmd, CountOfArray(binding_infos), binding_infos);

    u32 buffer_indices[RB_VK_BINDLESS_SET_COUNT] = {0};
    buffer_indices[bindless->texture_set] = texture_buffer_index;
    buffer_indices[bindless->sampler_set] = sampler_buffer_index;
    VkDeviceSize offsets[RB_VK_BINDLESS_SET_COUNT] = {0};

    VkPipelineLayout pipeline_layout = backend->bindless_info.descriptor_buffer_layout.vk_pipeline_layout;
    VkPipelineBindPoint bind_points[] = { VK_PIPELINE_BIND_POINT_GRAPHICS, VK_PIPELINE_BIND_POINT_COMPUTE };
    for(u32 i = 0; i < CountOfArray(bind_points); ++i){
        vk->vkCmdSetDescriptorBufferOffsetsEXT(cmd->vk_cmd, bind_points[i], pipeline_layout, 0, RB_VK_BINDLESS_SET_COUNT, buffer_indices, offsets);
    }
}

internal VkImageAspectFlags
rb_vk_aspect_from_texture_aspect_kind(RB_VK_Texture *texture, RB_TextureAspectKind aspect_kind)
{
    VkImageAspectFlags aspect = 0;
    switch(aspect_kind){
    case RB_TextureAspectKind_Auto:{
        if(texture->vk_aspect & VK_IMAGE_ASPECT_DEPTH_BIT){
            aspect = VK_IMAGE_ASPECT_DEPTH_BIT;
        }else if(texture->vk_aspect & VK_IMAGE_ASPECT_STENCIL_BIT){
            aspect = VK_IMAGE_ASPECT_STENCIL_BIT;
        }else{
            aspect = VK_IMAGE_ASPECT_COLOR_BIT;
        }
    }break;
    case RB_TextureAspectKind_Color:   aspect = VK_IMAGE_ASPECT_COLOR_BIT;   break;
    case RB_TextureAspectKind_Depth:   aspect = VK_IMAGE_ASPECT_DEPTH_BIT;   break;
    case RB_TextureAspectKind_Stencil: aspect = VK_IMAGE_ASPECT_STENCIL_BIT; break;
    }
    return(aspect);
}

internal VkImageViewCreateInfo
rb_vk_texture_descriptor_view_info(RB_VK_Texture *texture, b32 storage, RB_TextureDescriptorDesc *desc, VkImageViewUsageCreateInfo *view_usage)
{
    VkFormat view_format = texture->vk_format;
    if(desc->format_kind != RB_FormatKind_None){
        view_format = rb_vk_format_from_format_kind(desc->format_kind);
    }

    *view_usage = (VkImageViewUsageCreateInfo){0};
    view_usage->sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO;
    view_usage->usage = storage ? VK_IMAGE_USAGE_STORAGE_BIT : VK_IMAGE_USAGE_SAMPLED_BIT;

    VkImageViewCreateInfo view_info = {0};
    view_info.sType                           = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view_info.pNext                           = view_usage;
    view_info.image                           = texture->vk_image;
    view_info.viewType                        = texture->vk_view_type;
    view_info.format                          = view_format;
    view_info.subresourceRange.aspectMask     = rb_vk_aspect_from_texture_aspect_kind(texture, desc->aspect_kind);
    view_info.subresourceRange.baseMipLevel   = desc->base_mip;
    view_info.subresourceRange.levelCount     = desc->mip_count ? desc->mip_count : VK_REMAINING_MIP_LEVELS;
    view_info.subresourceRange.baseArrayLayer = desc->base_layer;
    view_info.subresourceRange.layerCount     = desc->layer_count ? desc->layer_count : VK_REMAINING_ARRAY_LAYERS;
    return(view_info);
}

internal void
rb_vk_descriptor_buffer_texture_write(RB_GpuHeap heap_h, u32 index, b32 storage, VkImageViewCreateInfo *view_info, String8 texture_debug_name)
{
    RB_VK_GpuHeap *heap = RB_HANDLE_UNPACK(RB_VK_GpuHeap*, heap_h);
    Assert(heap && heap->memory_kind == RB_MemoryKind_TextureDescriptorHeap, "Descriptor written into a heap of the wrong memory kind");
    RB_VK_BackendCtx *backend = heap->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    VkDevice vk_device = backend->device.vk_device;
    VkPhysicalDeviceDescriptorBufferPropertiesEXT *properties = &backend->bindless_info.descriptor_buffer_layout.properties;
    void *slot = rb_vk_descriptor_buffer_slot(heap, index);

    // Descriptor buffer descriptors reference a VkImageView object, so each slot keeps one; the caller
    // only rewrites a slot once the GPU is done with its old descriptor
    VkImageView *slot_view = &heap->vk_image_views[index];
    if(*slot_view){
        vk->vkDestroyImageView(vk_device, *slot_view, NULL);
    }
    RB_VK_CHECK(vk->vkCreateImageView(vk_device, view_info, NULL, slot_view));
    rb_vk_resource_set_name(backend, VK_OBJECT_TYPE_IMAGE_VIEW, cast(u64)*slot_view, texture_debug_name);

    VkDescriptorImageInfo image_info = {0};
    image_info.imageView   = *slot_view;
    image_info.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

    VkDescriptorGetInfoEXT get_info = {0};
    get_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_GET_INFO_EXT;
    u64 descriptor_size = 0;
    if(storage){
        get_info.type               = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        get_info.data.pStorageImage = &image_info;
        descriptor_size             = properties->storageImageDescriptorSize;
    }else{
        get_info.type               = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        get_info.data.pSampledImage = &image_info;
        descriptor_size             = properties->sampledImageDescriptorSize;
    }
    vk->vkGetDescriptorEXT(vk_device, &get_info, cast(usize)descriptor_size, slot);
}

internal void
rb_vk_descriptor_buffer_sampler_write(RB_GpuHeap heap_h, u32 index, RB_SamplerDesc *desc, VkSamplerCreateInfo *sampler_info)
{
    RB_VK_GpuHeap *heap = RB_HANDLE_UNPACK(RB_VK_GpuHeap*, heap_h);
    Assert(heap && heap->memory_kind == RB_MemoryKind_SamplerDescriptorHeap, "Descriptor written into a heap of the wrong memory kind");
    RB_VK_BackendCtx *backend = heap->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    VkDevice vk_device = backend->device.vk_device;
    VkPhysicalDeviceDescriptorBufferPropertiesEXT *properties = &backend->bindless_info.descriptor_buffer_layout.properties;
    void *slot = rb_vk_descriptor_buffer_slot(heap, index);

    // Like the image views, one VkSampler per slot; the caller only rewrites a slot once the GPU is done with it
    VkSampler *slot_sampler = &heap->vk_samplers[index];
    if(*slot_sampler){
        vk->vkDestroySampler(vk_device, *slot_sampler, NULL);
    }
    RB_VK_CHECK(vk->vkCreateSampler(vk_device, sampler_info, NULL, slot_sampler));
    rb_vk_resource_set_name(backend, VK_OBJECT_TYPE_SAMPLER, cast(u64)*slot_sampler, desc->debug_name);

    VkDescriptorGetInfoEXT get_info = {0};
    get_info.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_GET_INFO_EXT;
    get_info.type          = VK_DESCRIPTOR_TYPE_SAMPLER;
    get_info.data.pSampler = slot_sampler;
    vk->vkGetDescriptorEXT(vk_device, &get_info, cast(usize)properties->samplerDescriptorSize, slot);
}

internal void
rb_vk_texture_descriptor_write(RB_GpuHeap heap, u32 index, RB_Texture texture_h, RB_TextureDescriptorKind kind, RB_TextureDescriptorDesc *desc)
{
    RB_VK_Texture    *texture = RB_HANDLE_UNPACK(RB_VK_Texture*, texture_h);
    RB_VK_BackendCtx *backend = texture->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    b32 storage = kind == RB_TextureDescriptorKind_Storage;

    VkImageViewUsageCreateInfo view_usage;
    VkImageViewCreateInfo view_info = rb_vk_texture_descriptor_view_info(texture, storage, desc, &view_usage);

    if(!backend->device.has_descriptor_heap){
        String8 texture_debug_name = DOT_DebugNameGet(texture->debug_name);
        rb_vk_descriptor_buffer_texture_write(heap, index, storage, &view_info, texture_debug_name);
        return;
    }

    VkImageDescriptorInfoEXT image_info = {0};
    image_info.sType  = VK_STRUCTURE_TYPE_IMAGE_DESCRIPTOR_INFO_EXT;
    image_info.pView  = &view_info;
    image_info.layout = VK_IMAGE_LAYOUT_GENERAL;

    VkResourceDescriptorInfoEXT descriptor_info = {0};
    descriptor_info.sType       = VK_STRUCTURE_TYPE_RESOURCE_DESCRIPTOR_INFO_EXT;
    descriptor_info.type        = storage ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    descriptor_info.data.pImage = &image_info;

    VkHostAddressRangeEXT destination = rb_vk_descriptor_heap_slot(heap, RB_MemoryKind_TextureDescriptorHeap, index);
    RB_VK_CHECK(vk->vkWriteResourceDescriptorsEXT(backend->device.vk_device, 1, &descriptor_info, &destination));
}

internal void
rb_vk_sampler_descriptor_write(RB_GpuHeap heap, u32 index, RB_SamplerDesc *desc)
{
    RB_VK_GpuHeap    *vk_heap = RB_HANDLE_UNPACK(RB_VK_GpuHeap*, heap);
    RB_VK_BackendCtx *backend = vk_heap->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    VkSamplerCreateInfo sampler_info = {0};
    sampler_info.sType         = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sampler_info.minFilter     = rb_vk_filter_from_sampler_filter_kind(desc->min_filter);
    sampler_info.magFilter     = rb_vk_filter_from_sampler_filter_kind(desc->mag_filter);
    sampler_info.mipmapMode    = rb_vk_sampler_mipmap_mode_from_sampler_mipmap_filter_kind(desc->mipmap_filter);
    sampler_info.addressModeU  = rb_vk_sampler_address_mode_from_sampler_address_mode_kind(desc->address_mode_u);
    sampler_info.addressModeV  = rb_vk_sampler_address_mode_from_sampler_address_mode_kind(desc->address_mode_v);
    sampler_info.addressModeW  = rb_vk_sampler_address_mode_from_sampler_address_mode_kind(desc->address_mode_w);
    sampler_info.borderColor   = VK_BORDER_COLOR_INT_OPAQUE_WHITE;
    sampler_info.maxLod        = VK_LOD_CLAMP_NONE;
    sampler_info.compareEnable = desc->is_compare_enabled;
    sampler_info.compareOp     = rb_vk_compare_op_from_compare_op_kind(desc->compare_op);
    if(desc->max_anisotropy > 1.0f && backend->device.has_sampler_anisotropy){
        sampler_info.anisotropyEnable = VK_TRUE;
        sampler_info.maxAnisotropy    = DOT_MIN(desc->max_anisotropy, backend->device.device_properties->limits.maxSamplerAnisotropy);
    }

    if(!backend->device.has_descriptor_heap){
        rb_vk_descriptor_buffer_sampler_write(heap, index, desc, &sampler_info);
        return;
    }

    VkHostAddressRangeEXT destination = rb_vk_descriptor_heap_slot(heap, RB_MemoryKind_SamplerDescriptorHeap, index);
    RB_VK_CHECK(vk->vkWriteSamplerDescriptorsEXT(backend->device.vk_device, 1, &sampler_info, &destination));
}

internal VkBindHeapInfoEXT
rb_vk_descriptor_heap_bind_info(RB_GpuHeap heap_h, RB_MemoryKind memory_kind)
{
    RB_VK_GpuHeap *heap = RB_HANDLE_UNPACK(RB_VK_GpuHeap*, heap_h);
    Assert(heap && heap->memory_kind == memory_kind, "Bound a heap of the wrong memory kind as a descriptor heap");
    RB_VK_DescriptorHeapLayout layout = rb_vk_descriptor_heap_layout(heap->backend, memory_kind);
    u64 reserved_offset = AlignPow2(cast(u64) heap->size, layout.reserved_alignment);

    VkBindHeapInfoEXT info = {0};
    info.sType               = VK_STRUCTURE_TYPE_BIND_HEAP_INFO_EXT;
    info.heapRange.address   = heap->memory.gpu_base;
    info.heapRange.size      = reserved_offset + layout.reserved_size;
    info.reservedRangeOffset = reserved_offset;
    info.reservedRangeSize   = layout.reserved_size;
    return(info);
}

internal void
rb_vk_cmd_list_descriptor_heaps_set(RB_CommandList cmd_list_h, RB_GpuHeap texture_heap_h, RB_GpuHeap sampler_heap_h)
{
    RB_VK_CommandList *cmd     = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_BackendCtx    *backend = cmd->allocator->backend;
    RB_VK_Procedures    *vk      = &backend->procedures;
    if(!backend->device.has_descriptor_heap){
        RB_VK_GpuHeap *texture_heap = RB_HANDLE_UNPACK(RB_VK_GpuHeap*, texture_heap_h);
        RB_VK_GpuHeap *sampler_heap = RB_HANDLE_UNPACK(RB_VK_GpuHeap*, sampler_heap_h);
        Assert(texture_heap && texture_heap->memory_kind == RB_MemoryKind_TextureDescriptorHeap, "Bound a heap of the wrong memory kind as the texture descriptor heap");
        Assert(sampler_heap && sampler_heap->memory_kind == RB_MemoryKind_SamplerDescriptorHeap, "Bound a heap of the wrong memory kind as the sampler descriptor heap");
        rb_vk_descriptor_buffers_bind(cmd, texture_heap, sampler_heap);
        return;
    }
    VkBindHeapInfoEXT texture_info = rb_vk_descriptor_heap_bind_info(texture_heap_h, RB_MemoryKind_TextureDescriptorHeap);
    vk->vkCmdBindResourceHeapEXT(cmd->vk_cmd, &texture_info);
    VkBindHeapInfoEXT sampler_info = rb_vk_descriptor_heap_bind_info(sampler_heap_h, RB_MemoryKind_SamplerDescriptorHeap);
    vk->vkCmdBindSamplerHeapEXT(cmd->vk_cmd, &sampler_info);
}

internal VkShaderModule
rb_vk_shader_module_create(RB_VK_BackendCtx *backend, String8 spirv)
{
    RB_VK_Procedures *vk = &backend->procedures;
    VkShaderModule module = VK_NULL_HANDLE;
    RB_VK_CHECK(vk->vkCreateShaderModule(backend->device.vk_device,
        &(VkShaderModuleCreateInfo){
            .sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
            .codeSize = cast(usize)spirv.size,
            .pCode    = cast(u32*)spirv.str,
        }, NULL, &module));
    return(module);
}

internal RB_VK_PSO *
rb_vk_pso_alloc(RB_VK_BackendCtx *backend)
{
    RB_VK_PSO *pipeline = SLL_STACK_POP_Z(backend->pso_free);
    if(!pipeline){
        pipeline = push_struct_no_zero(backend->permanent_arena, RB_VK_PSO);
    }
    pipeline->backend = backend;
    return(pipeline);
}

internal VkPipelineCreateFlags2
rb_vk_pipeline_create_flags(RB_VK_BackendCtx *backend)
{
    VkPipelineCreateFlags2 flags = 0;
    if(backend->device.has_descriptor_heap){
        flags |= VK_PIPELINE_CREATE_2_DESCRIPTOR_HEAP_BIT_EXT;
    }else{
        flags |= VK_PIPELINE_CREATE_2_DESCRIPTOR_BUFFER_BIT_EXT;
    }
    return(flags);
}

internal VkPipelineLayout
rb_vk_pipeline_layout(RB_VK_BackendCtx *backend)
{
    VkPipelineLayout layout = VK_NULL_HANDLE;
    if(!backend->device.has_descriptor_heap){
        layout = backend->bindless_info.descriptor_buffer_layout.vk_pipeline_layout;
    }
    return(layout);
}

internal VkPipeline
rb_vk_pipeline_raster_create(RB_VK_BackendCtx *backend, VkPipelineShaderStageCreateInfo *stages, u32 stage_count, b32 mesh, RB_PSOGraphicsDesc *desc)
{
    VkFormat color_formats[RB_IMAGE_OUTPUTS_MAX];
    u32 color_target_count = 0;
    for(; color_target_count < RB_IMAGE_OUTPUTS_MAX && desc->color_targets[color_target_count].format != RB_FormatKind_None;  ++color_target_count){
        color_formats[color_target_count] = rb_vk_format_from_format_kind(desc->color_targets[color_target_count].format);
    }
    b32 has_depth_or_stencil = desc->depth_format != RB_FormatKind_None || desc->stencil_format != RB_FormatKind_None;
    Assert(color_target_count > 0 || has_depth_or_stencil, "Must provide a color target or a depth/stencil format");

    VkFormat depth_format = desc->depth_format == RB_FormatKind_None
        ? VK_FORMAT_UNDEFINED : rb_vk_format_from_format_kind(desc->depth_format);
    VkFormat stencil_format = desc->stencil_format == RB_FormatKind_None
        ? VK_FORMAT_UNDEFINED : rb_vk_format_from_format_kind(desc->stencil_format);

    VkPipelineRenderingCreateInfo rendering_info = {0};
    rendering_info.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    rendering_info.colorAttachmentCount    = color_target_count;
    rendering_info.pColorAttachmentFormats = color_formats;
    rendering_info.depthAttachmentFormat   = depth_format;
    rendering_info.stencilAttachmentFormat = stencil_format;

    VkPipelineVertexInputStateCreateInfo vertex_input_info = {0};
    vertex_input_info.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    switch(desc->topology){
    case RB_PrimitiveTopologyKind_TriangleList:  topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; break;
    case RB_PrimitiveTopologyKind_TriangleStrip: topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP; break;
    case RB_PrimitiveTopologyKind_LineList:      topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST; break;
    case RB_PrimitiveTopologyKind_PointList:     topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST; break;
    }
    VkPipelineInputAssemblyStateCreateInfo input_assembly = {0};
    input_assembly.sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    input_assembly.topology = topology;

    VkPipelineRasterizationStateCreateInfo rasterizer = {0};
    rasterizer.sType       = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.polygonMode = desc->raster_state.fill_mode == RB_FillModeKind_Wireframe ? VK_POLYGON_MODE_LINE
        : desc->raster_state.fill_mode == RB_FillModeKind_Point ? VK_POLYGON_MODE_POINT : VK_POLYGON_MODE_FILL;
    rasterizer.cullMode    = rb_vk_cull_mode_flags_from_cull_mode_kind(desc->raster_state.cull_mode);

    rasterizer.frontFace   = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.lineWidth   = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample = {0};
    multisample.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo depth_stencil = {0};
    depth_stencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;

    VkPipelineColorBlendAttachmentState vk_blend_attachments[RB_IMAGE_OUTPUTS_MAX] = {0};
    for(u32 i = 0; i < color_target_count; ++i){
        RB_BlendState *bs = &desc->color_targets[i].blend;
        VkPipelineColorBlendAttachmentState *att = &vk_blend_attachments[i];
        att->colorWriteMask = VK_COLOR_COMPONENT_R_BIT
            | VK_COLOR_COMPONENT_G_BIT
            | VK_COLOR_COMPONENT_B_BIT
            | VK_COLOR_COMPONENT_A_BIT;

        att->blendEnable = bs->blend_enabled ? VK_TRUE : VK_FALSE;
        att->srcColorBlendFactor = rb_vk_blend_factor_from_blend_factor_kind(bs->src_color);
        att->dstColorBlendFactor = rb_vk_blend_factor_from_blend_factor_kind(bs->dst_color);
        att->colorBlendOp        = rb_vk_blend_op_from_blend_op_kind(bs->blend_op);
        if(bs->separate_blend){
            att->srcAlphaBlendFactor = rb_vk_blend_factor_from_blend_factor_kind(bs->src_alpha);
            att->dstAlphaBlendFactor = rb_vk_blend_factor_from_blend_factor_kind(bs->dst_alpha);
            att->alphaBlendOp        = rb_vk_blend_op_from_blend_op_kind(bs->alpha_blend_op);
        }else{
            att->srcAlphaBlendFactor = att->srcColorBlendFactor;
            att->dstAlphaBlendFactor = att->dstColorBlendFactor;
            att->alphaBlendOp        = att->colorBlendOp;
        }
    }

    VkPipelineColorBlendStateCreateInfo color_blend = {0};
    color_blend.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    color_blend.attachmentCount = color_target_count;
    color_blend.pAttachments    = vk_blend_attachments;

    VkPipelineViewportStateCreateInfo viewport_state = {0};
    viewport_state.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport_state.viewportCount = 1;
    viewport_state.scissorCount  = 1;

    VkDynamicState dyn_states[10] = {0};
    u32 dyn_state_count = 0;
    dyn_states[dyn_state_count++] = VK_DYNAMIC_STATE_VIEWPORT;
    dyn_states[dyn_state_count++] = VK_DYNAMIC_STATE_SCISSOR;
    if(has_depth_or_stencil){
        dyn_states[dyn_state_count++] = VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE;
        dyn_states[dyn_state_count++] = VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE;
        dyn_states[dyn_state_count++] = VK_DYNAMIC_STATE_DEPTH_COMPARE_OP;
        dyn_states[dyn_state_count++] = VK_DYNAMIC_STATE_STENCIL_TEST_ENABLE;
        dyn_states[dyn_state_count++] = VK_DYNAMIC_STATE_STENCIL_OP;
        dyn_states[dyn_state_count++] = VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK;
        dyn_states[dyn_state_count++] = VK_DYNAMIC_STATE_STENCIL_WRITE_MASK;
        dyn_states[dyn_state_count++] = VK_DYNAMIC_STATE_STENCIL_REFERENCE;
        Assert(dyn_state_count <= CountOfArray(dyn_states));
    }

    VkPipelineDynamicStateCreateInfo dyn_state = {0};
    dyn_state.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dyn_state.dynamicStateCount = dyn_state_count;
    dyn_state.pDynamicStates    = dyn_states;

    VkPipelineCreateFlags2CreateInfo flags_info = {0};
    flags_info.sType = VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO;
    flags_info.pNext = &rendering_info;
    flags_info.flags = rb_vk_pipeline_create_flags(backend);

    VkGraphicsPipelineCreateInfo pipeline_info = {0};
    pipeline_info.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipeline_info.pNext               = &flags_info;
    pipeline_info.layout              = rb_vk_pipeline_layout(backend);
    pipeline_info.stageCount          = stage_count;
    pipeline_info.pStages             = stages;
    pipeline_info.pVertexInputState   = mesh ? NULL : &vertex_input_info;
    pipeline_info.pInputAssemblyState = mesh ? NULL : &input_assembly;
    pipeline_info.pViewportState      = &viewport_state;
    pipeline_info.pRasterizationState = &rasterizer;
    pipeline_info.pMultisampleState   = &multisample;
    pipeline_info.pDepthStencilState  = has_depth_or_stencil ? &depth_stencil : NULL;
    pipeline_info.pColorBlendState    = &color_blend;
    pipeline_info.pDynamicState       = &dyn_state;

    RB_VK_Procedures *vk = &backend->procedures;
    VkPipeline vk_pipeline = VK_NULL_HANDLE;
    RB_VK_CHECK(vk->vkCreateGraphicsPipelines(backend->device.vk_device, VK_NULL_HANDLE, 1, &pipeline_info, NULL, &vk_pipeline));
    rb_vk_resource_set_name(backend, VK_OBJECT_TYPE_PIPELINE, cast(u64)vk_pipeline, desc->debug_name);
    return(vk_pipeline);
}

// The entry point name must stay null terminated while the pipeline is created
internal VkPipelineShaderStageCreateInfo
rb_vk_shader_stage_info(VkShaderStageFlagBits stage, VkShaderModule module, String8 entry_point)
{
    VkPipelineShaderStageCreateInfo info = {0};
    info.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    info.stage  = stage;
    info.module = module;
    info.pName  = entry_point.size ? entry_point.cstr : "main";
    return(info);
}

internal RB_PSO
rb_vk_pso_graphics_create(RB_Device device, RB_PSOGraphicsDesc *desc)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_VK_Procedures *vk = &backend->procedures;
    RB_VK_PSO *pipeline = rb_vk_pso_alloc(backend);
    pipeline->vk_bind_point = VK_PIPELINE_BIND_POINT_GRAPHICS;

    VkShaderModule modules[2] = {0};
    VkPipelineShaderStageCreateInfo stages[2];
    u32 stage_count = 0;
    modules[stage_count] = rb_vk_shader_module_create(backend, desc->vertex.code);
    stages[stage_count]  = rb_vk_shader_stage_info(VK_SHADER_STAGE_VERTEX_BIT, modules[stage_count], desc->vertex.entry_point); ++stage_count;
    if(desc->fragment.code.size){
        modules[stage_count] = rb_vk_shader_module_create(backend, desc->fragment.code);
        stages[stage_count]  = rb_vk_shader_stage_info(VK_SHADER_STAGE_FRAGMENT_BIT, modules[stage_count], desc->fragment.entry_point); ++stage_count;
    }

    pipeline->vk_pipeline = rb_vk_pipeline_raster_create(backend, stages, stage_count, false, desc);

    for(u32 i = 0; i < stage_count; ++i){
        vk->vkDestroyShaderModule(backend->device.vk_device, modules[i], NULL);
    }
    RB_PSO h = RB_HANDLE_PACK(RB_PSO, RB_BackendKind_Vk, pipeline);
    return(h);
}

internal RB_PSO
rb_vk_pso_mesh_create(RB_Device device, RB_PSOMeshDesc *desc)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_VK_Procedures *vk = &backend->procedures;
    Assert(backend->device.has_mesh_shaders,"Mesh pipelines need VK_EXT_mesh_shader, which this GPU doesn't expose");
    RB_VK_PSO *pipeline = rb_vk_pso_alloc(backend);
    pipeline->vk_bind_point = VK_PIPELINE_BIND_POINT_GRAPHICS;

    VkShaderModule modules[3] = {0};
    VkPipelineShaderStageCreateInfo stages[3];
    u32 stage_count = 0;
    if(desc->task.code.size){
        modules[stage_count] = rb_vk_shader_module_create(backend, desc->task.code);
        stages[stage_count]  = rb_vk_shader_stage_info(VK_SHADER_STAGE_TASK_BIT_EXT, modules[stage_count], desc->task.entry_point); ++stage_count;
    }
    modules[stage_count] = rb_vk_shader_module_create(backend, desc->mesh.code);
    stages[stage_count]  = rb_vk_shader_stage_info(VK_SHADER_STAGE_MESH_BIT_EXT, modules[stage_count], desc->mesh.entry_point); ++stage_count;
    if(desc->fragment.code.size){
        modules[stage_count] = rb_vk_shader_module_create(backend, desc->fragment.code);
        stages[stage_count]  = rb_vk_shader_stage_info(VK_SHADER_STAGE_FRAGMENT_BIT, modules[stage_count], desc->fragment.entry_point); ++stage_count;
    }

    RB_PSOGraphicsDesc raster_desc = {0};
    raster_desc.raster_state   = desc->raster_state;
    raster_desc.depth_format   = desc->depth_format;
    raster_desc.stencil_format = desc->stencil_format;
    raster_desc.debug_name     = desc->debug_name;
    MemoryCopy(raster_desc.color_targets, desc->color_targets, sizeof(desc->color_targets));
    pipeline->vk_pipeline = rb_vk_pipeline_raster_create(backend, stages, stage_count, true, &raster_desc);

    for(u32 i = 0; i < stage_count; ++i){
        vk->vkDestroyShaderModule(backend->device.vk_device, modules[i], NULL);
    }
    RB_PSO h = RB_HANDLE_PACK(RB_PSO, RB_BackendKind_Vk, pipeline);
    return(h);
}

internal RB_PSO
rb_vk_pso_compute_create(RB_Device device, RB_PSOComputeDesc *desc)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_VK_Procedures *vk = &backend->procedures;
    RB_VK_PSO *pipeline = rb_vk_pso_alloc(backend);
    pipeline->vk_bind_point = VK_PIPELINE_BIND_POINT_COMPUTE;

    VkShaderModule module = rb_vk_shader_module_create(backend, desc->compute.code);
    VkPipelineCreateFlags2CreateInfo flags_info = {0};
    flags_info.sType = VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO;
    flags_info.flags = rb_vk_pipeline_create_flags(backend);

    VkComputePipelineCreateInfo pipeline_info = {0};
    pipeline_info.sType  = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipeline_info.pNext  = &flags_info;
    pipeline_info.layout = rb_vk_pipeline_layout(backend);
    pipeline_info.stage  = rb_vk_shader_stage_info(VK_SHADER_STAGE_COMPUTE_BIT, module, desc->compute.entry_point);
    RB_VK_CHECK(vk->vkCreateComputePipelines(backend->device.vk_device, VK_NULL_HANDLE, 1, &pipeline_info, NULL, &pipeline->vk_pipeline));
    rb_vk_resource_set_name(backend, VK_OBJECT_TYPE_PIPELINE, cast(u64)pipeline->vk_pipeline, desc->debug_name);
    vk->vkDestroyShaderModule(backend->device.vk_device, module, NULL);
    RB_PSO h = RB_HANDLE_PACK(RB_PSO, RB_BackendKind_Vk, pipeline);
    return(h);
}

internal void
rb_vk_pso_destroy(RB_PSO handle)
{
    RB_VK_PSO *pipeline = RB_HANDLE_UNPACK(RB_VK_PSO*, handle);
    if(!pipeline){ return; }
    RB_VK_BackendCtx *backend = pipeline->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    vk->vkDestroyPipeline(backend->device.vk_device, pipeline->vk_pipeline, NULL);
    SLL_STACK_PUSH(backend->pso_free, pipeline);
}

internal void
rb_vk_texture_destroy(RB_Texture handle)
{
    if(!RB_HANDLE_VALID(handle)){ return; }
    RB_VK_Texture    *texture = RB_HANDLE_UNPACK(RB_VK_Texture*, handle);
    RB_VK_BackendCtx *backend = texture->backend;
    RB_VK_Procedures *vk = &backend->procedures;

    VkDevice device = backend->device.vk_device;
    vk->vkDestroyImage(device, texture->vk_image, NULL);
    SLL_STACK_PUSH(backend->texture_free, texture);
}

internal void
rb_vk_swapchain_images_destroy(RB_VK_BackendCtx *backend)
{
    VkDevice device = backend->device.vk_device;
    RB_VK_Procedures *vk = &backend->procedures;
    RB_VK_Swapchain *swapchain = &backend->swapchain;
    for(u32 i = 0; i < swapchain->swapchain_image_count; ++i){
        RB_VK_SwapchainImage *swapchain_image = &swapchain->swapchain_images[i];
        vk->vkDestroyImageView(device, swapchain_image->vk_image_view, NULL);
    }
}

internal void
rb_vk_retired_swapchains_collect(RB_VK_BackendCtx *backend)
{
    VkDevice device = backend->device.vk_device;
    RB_VK_Procedures *vk = &backend->procedures;

    for(u32 i = 0; i < backend->present_context_count; ++i){
        RB_VK_PresentContext *context = &backend->present_contexts[i];
        if(context->is_present_pending){
            VkResult present_fence_status = vk->vkGetFenceStatus(device, context->present_fence);
            b32 present_done = present_fence_status != VK_NOT_READY;
            if(present_done){
                RB_VK_CHECK(present_fence_status);
                context->is_present_pending  = false;
                context->presented_swapchain = VK_NULL_HANDLE;
            }
        }
    }

    u64 completed_retirement_value = 0;
    RB_VK_CHECK(vk->vkGetSemaphoreCounterValue(device, backend->presentation_retirement_semaphore, &completed_retirement_value));

    for(u32 i = 0; i < RB_VK_SWAPCHAIN_IMAGE_MAX; ++i){
        RB_VK_RetiredSwapchain *retired = &backend->retired_swapchains[i];
        if(retired->swapchain == VK_NULL_HANDLE){
            continue;
        }
        if(!retired->are_presents_finished){
            b32 has_pending_present = false;
            for(u32 c = 0; c < backend->present_context_count; ++c){
                RB_VK_PresentContext *context = &backend->present_contexts[c];
                has_pending_present |= context->is_present_pending && context->presented_swapchain == retired->swapchain;
            }
            if(!has_pending_present){
                retired->are_presents_finished = true;
                retired->retirement_value      = backend->presentation_retirement_value;
            }
        }

        b32 is_destroyable = retired->are_presents_finished && completed_retirement_value >= retired->retirement_value;
        if(is_destroyable){
            for(u32 v = 0; v < retired->image_view_count; ++v){
                vk->vkDestroyImageView(device, retired->image_views[v], NULL);
            }
            vk->vkDestroySwapchainKHR(device, retired->swapchain, NULL);
            MemoryZeroStruct(retired);
        }
    }
}

internal void
rb_vk_present_contexts_wait(RB_VK_BackendCtx *backend)
{
    VkDevice device = backend->device.vk_device;
    RB_VK_Procedures *vk = &backend->procedures;
    for(u32 i = 0; i < backend->present_context_count; ++i){
        RB_VK_PresentContext *context = &backend->present_contexts[i];
        if(context->is_present_pending){
            RB_VK_CHECK(vk->vkWaitForFences(device, 1, &context->present_fence, VK_TRUE, U64_MAX));
        }
    }
    VkSemaphoreWaitInfo wait_info = {
        .sType          = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,
        .semaphoreCount = 1,
        .pSemaphores    = &backend->presentation_retirement_semaphore,
        .pValues        = &backend->presentation_retirement_value,
    };
    RB_VK_CHECK(vk->vkWaitSemaphores(device, &wait_info, U64_MAX));
    rb_vk_retired_swapchains_collect(backend);
}

internal RB_VK_RetiredSwapchain *
rb_vk_retired_swapchain_free_slot(RB_VK_BackendCtx *backend)
{
    RB_VK_RetiredSwapchain *free_slot = NULL;
    for(u32 i = 0; i < RB_VK_SWAPCHAIN_IMAGE_MAX && !free_slot; ++i){
        if(backend->retired_swapchains[i].swapchain == VK_NULL_HANDLE){
            free_slot = &backend->retired_swapchains[i];
        }
    }
    return(free_slot);
}

internal void
rb_vk_swapchain_retire(RB_VK_BackendCtx *backend, VkSwapchainKHR old_swapchain)
{
    RB_VK_Swapchain *swapchain = &backend->swapchain;
    RB_VK_RetiredSwapchain *retired = rb_vk_retired_swapchain_free_slot(backend);
    if(!retired){
        rb_vk_present_contexts_wait(backend);
        retired = rb_vk_retired_swapchain_free_slot(backend);
    }
    Assert(retired, "No retired swapchain slot free after waiting for every retirement");

    retired->swapchain = old_swapchain;
    for(u32 i = 0; i < swapchain->swapchain_image_count; ++i){
        retired->image_views[retired->image_view_count++] = swapchain->swapchain_images[i].vk_image_view;
    }
    rb_vk_retired_swapchains_collect(backend);
}

internal void
rb_vk_swapchain_create(RB_VK_BackendCtx *backend)
{
    Scratch s = scratch_begin(0,0);
    VkDevice device = backend->device.vk_device;
    RB_VK_Procedures *vk = &backend->procedures;
    RB_VK_Swapchain *swapchain = &backend->swapchain;
    VkSwapchainKHR old_swapchain = swapchain->swapchain;

    RB_VK_SwapchainDetails details = {
        .preferred_format       = swapchain->image_format,
        .preferred_color_space  = swapchain->color_space,
        .preferred_present_mode = rb_vk_present_mode_from_present_mode_kind(backend->desc.present_mode),
        .requested_extent = backend->swapchain_extent_requested,
    };
    rb_vk_physical_device_swapchain_support(backend, backend->device.vk_gpu, &details);

    swapchain->extent = details.surface_extent;
    swapchain->image_format = details.best_surface_format.format;

    // (jd) NOTE: Window minimized/zero-sized; keep the old swapchain around, we'll retry next frame
    b32 surface_has_area = swapchain->extent.width > 0 && swapchain->extent.height > 0;
    if(surface_has_area){
        VkSwapchainCreateInfoKHR swapchain_create_info = {0};
        swapchain_create_info.sType            = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        swapchain_create_info.surface          = backend->surface;
        swapchain_create_info.minImageCount    = details.image_count;
        swapchain_create_info.imageFormat      = details.best_surface_format.format;
        swapchain_create_info.imageColorSpace  = details.best_surface_format.colorSpace;
        swapchain_create_info.imageExtent      = details.surface_extent;
        swapchain_create_info.preTransform     = details.current_transform;
        swapchain_create_info.presentMode      = details.best_present_mode;        swapchain_create_info.clipped          = VK_TRUE;
        swapchain_create_info.imageArrayLayers = 1;
        swapchain_create_info.imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        swapchain_create_info.compositeAlpha   = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        swapchain_create_info.imageSharingMode      = rb_vk_sharing_mode(&backend->device);
        swapchain_create_info.queueFamilyIndexCount = backend->device.used_queue_family_count;
        swapchain_create_info.pQueueFamilyIndices   = backend->device.used_queue_family_indices;
        swapchain_create_info.oldSwapchain     = old_swapchain;
        RB_VK_CHECK(vk->vkCreateSwapchainKHR(device, &swapchain_create_info, NULL, &swapchain->swapchain));

        if(old_swapchain != VK_NULL_HANDLE){
            rb_vk_swapchain_retire(backend, old_swapchain);
            arena_reset(backend->swapchain_arena);
        }

        //  --- Create Image Datas ---
        // (jd) NOTE: Since vk expects a VkImage array we need to s alloc this and copy it over
        vk->vkGetSwapchainImagesKHR(device, swapchain->swapchain, &swapchain->swapchain_image_count, NULL);
        Assert(swapchain->swapchain_image_count <= RB_VK_SWAPCHAIN_IMAGE_MAX, "Swapchain has {} images, more than RB_VK_SWAPCHAIN_IMAGE_MAX ({})", fmt_uint(swapchain->swapchain_image_count), fmt_uint(RB_VK_SWAPCHAIN_IMAGE_MAX));
        VkImage *vk_swapchain_images    = push_array(s.arena, VkImage, swapchain->swapchain_image_count);
        swapchain->swapchain_images     = push_array(backend->swapchain_arena, RB_VK_SwapchainImage, swapchain->swapchain_image_count);
        swapchain->render_views         = push_array(backend->swapchain_arena, RB_VK_RenderView, swapchain->swapchain_image_count);
        vk->vkGetSwapchainImagesKHR(device, swapchain->swapchain, &swapchain->swapchain_image_count, vk_swapchain_images);

        RB_VK_SwapchainImage *swapchain_images = swapchain->swapchain_images;
        for(u32 i = 0; i < swapchain->swapchain_image_count; ++i){
            swapchain_images[i].vk_image = vk_swapchain_images[i];
            RB_VK_CHECK(vk->vkCreateImageView(device,
                &(VkImageViewCreateInfo) {
                    .sType      = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                    .image      = swapchain_images[i].vk_image,
                    .viewType   = VK_IMAGE_VIEW_TYPE_2D,
                    .format     = swapchain->image_format,
                    .components = {
                        .r = VK_COMPONENT_SWIZZLE_IDENTITY,
                        .g = VK_COMPONENT_SWIZZLE_IDENTITY,
                        .b = VK_COMPONENT_SWIZZLE_IDENTITY,
                        .a = VK_COMPONENT_SWIZZLE_IDENTITY,
                    },
                    .subresourceRange = {
                        .aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT,
                        .baseMipLevel   = 0,
                        .levelCount     = 1,
                        .baseArrayLayer = 0,
                        .layerCount     = 1,
                    },
                },
                NULL,
                &swapchain_images[i].vk_image_view
            ));

            RB_VK_RenderView *view = &swapchain->render_views[i];
            view->backend           = backend;
            view->vk_image_view     = swapchain_images[i].vk_image_view;
            view->extent            = swapchain->extent;
            view->is_swapchain_view = true;
        }
    }

    scratch_end(s);
}

internal void
rb_vk_swapchain_recreate(RB_VK_BackendCtx *backend)
{
    rb_vk_swapchain_create(backend);
    backend->swapchain.recreate_required = false;
}

internal VkExtent2D
rb_vk_surface_extent(RB_VK_BackendCtx *backend)
{
    RB_VK_Procedures *vk = &backend->procedures;
    VkSurfaceCapabilitiesKHR caps = {0};
    RB_VK_CHECK(vk->vkGetPhysicalDeviceSurfaceCapabilitiesKHR(backend->device.vk_gpu, backend->surface, &caps));
    if(caps.currentExtent.width != U32_MAX){
        return(caps.currentExtent);
    }
    i32x2 requested = backend->swapchain_extent_requested;
    if(requested.x <= 0 || requested.y <= 0){
        return((VkExtent2D){0});
    }
    VkExtent2D extent = {
        DOT_CLAMP(cast(u32) requested.x, caps.minImageExtent.width,  caps.maxImageExtent.width),
        DOT_CLAMP(cast(u32) requested.y, caps.minImageExtent.height, caps.maxImageExtent.height),
    };
    return(extent);
}

internal const char *
rb_vk_surface_extension_name(OS_WindowSystemKind kind)
{
    partial_switch_begin(kind){
#if defined(VK_USE_PLATFORM_WIN32_KHR)
    case OS_WindowSystemKind_Win32:   return(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
#endif
#if defined(VK_USE_PLATFORM_XLIB_KHR)
    case OS_WindowSystemKind_Xlib:    return(VK_KHR_XLIB_SURFACE_EXTENSION_NAME);
#endif
#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
    case OS_WindowSystemKind_Wayland: return(VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME);
#endif
    }partial_switch_end;
    FatalError("No Vulkan surface support for window system {}", fmt_int(kind));
}

internal VkResult
rb_vk_surface_create(RB_VK_BackendCtx *backend, OS_NativeWindow window, VkSurfaceKHR *surface)
{
    VkInstance instance = backend->instance;
    RB_VK_Procedures *vk = &backend->procedures;
    partial_switch_begin(window.kind){
#if defined(VK_USE_PLATFORM_WIN32_KHR)
    case OS_WindowSystemKind_Win32:{
        VkWin32SurfaceCreateInfoKHR info = {0};
        info.sType     = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
        info.hinstance = GetModuleHandleW(NULL);
        info.hwnd      = cast(HWND) window.window;
        return(vk->vkCreateWin32SurfaceKHR(instance, &info, NULL, surface));
    }
#endif
#if defined(VK_USE_PLATFORM_XLIB_KHR)
    case OS_WindowSystemKind_Xlib:{
        VkXlibSurfaceCreateInfoKHR info = {0};
        info.sType  = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
        info.dpy    = cast(Display*) window.display;
        info.window = cast(Window) cast(uintptr_t) window.window;
        return(vk->vkCreateXlibSurfaceKHR(instance, &info, NULL, surface));
    }
#endif
#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
    case OS_WindowSystemKind_Wayland:{
        VkWaylandSurfaceCreateInfoKHR info = {0};
        info.sType   = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
        info.display = cast(struct wl_display*) window.display;
        info.surface = cast(struct wl_surface*) window.window;
        return(vk->vkCreateWaylandSurfaceKHR(instance, &info, NULL, surface));
    }
#endif
    }partial_switch_end;
    FatalError("No Vulkan surface support for window system {}", fmt_int(window.kind));
}

internal void
rb_vk_swapchain_extent_set(RB_Device device, i32x2 extent)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    backend->swapchain_extent_requested = extent;
}

internal void
rb_vk_swapchain_present_mode_set(RB_Device device, RB_PresentModeKind present_mode)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    b32 present_mode_changed = backend->desc.present_mode != present_mode;
    if(present_mode_changed){
        backend->desc.present_mode           = present_mode;
        backend->swapchain.recreate_required = true;
    }
}

internal void
rb_vk_debug_message_proc_set(RB_Device device, RB_DebugMessageProc *fn, void *user_data)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    backend->desc.debug_message_proc      = fn ? fn : rb_debug_message_default;
    backend->desc.debug_message_user_data = fn ? user_data : NULL;
}

internal void
rb_vk_procedures_load_loader(RB_VK_Procedures *procedures)
{
    procedures->loader_library = os_library_open(str8(RB_VK_LOADER_LIBRARY));
    if(!procedures->loader_library){
        FatalError("Could not open the Vulkan loader {}", fmt_cstr(RB_VK_LOADER_LIBRARY));
    }
    procedures->vkGetInstanceProcAddr = cast(PFN_vkGetInstanceProcAddr)os_library_symbol(procedures->loader_library, str8("vkGetInstanceProcAddr"));
    if(!procedures->vkGetInstanceProcAddr){
        FatalError("The Vulkan loader {} has no vkGetInstanceProcAddr", fmt_cstr(RB_VK_LOADER_LIBRARY));
    }
#define X(name) procedures->name = cast(PFN_##name)procedures->vkGetInstanceProcAddr(NULL, #name);
    RB_VK_LoaderProcedureXList
#undef X
}

internal void
rb_vk_procedures_load_instance(RB_VK_Procedures *procedures, VkInstance instance)
{
    procedures->vkGetDeviceProcAddr = cast(PFN_vkGetDeviceProcAddr)procedures->vkGetInstanceProcAddr(instance, "vkGetDeviceProcAddr");
#define X(name) procedures->name = cast(PFN_##name)procedures->vkGetInstanceProcAddr(instance, #name);
    RB_VK_InstanceProcedureXList
    RB_VK_Win32ProcedureXList
    RB_VK_XlibProcedureXList
    RB_VK_WaylandProcedureXList
#undef X
}

internal void
rb_vk_procedures_load_device(RB_VK_Procedures *procedures, VkDevice device)
{
#define X(name) procedures->name = cast(PFN_##name)procedures->vkGetDeviceProcAddr(device, #name);
    RB_VK_DeviceProcedureXList
#undef X
}

internal RB_Device
rb_vk_device_create(OS_NativeWindow window, const RB_DeviceDesc *desc)
{
    Scratch s = scratch_begin(0,0);
    Arena *backend_arena = arena_create(
        .reserve_size = desc->permanent_memory_size,
        .name         = str8("Vk permanent"));

    RB_VK_BackendCtx *backend = push_struct(backend_arena, RB_VK_BackendCtx);
    RB_VK_Procedures *vk = &backend->procedures;
    backend->permanent_arena = backend_arena;
    backend->heap_ranges     = push_array(backend_arena, RB_VK_GpuHeapRange, RB_VK_GPU_HEAP_MAX);
    backend->native_window = window;
    backend->desc = *desc;

    RB_Device device_h = RB_HANDLE_PACK(RB_Device, RB_BackendKind_Vk, backend);
    rb_vk_debug_message_proc_set(device_h, desc->debug_message_proc, desc->debug_message_user_data);

    if(desc->bindless_layout.texture_set == desc->bindless_layout.sampler_set){
        FatalError(
            "RB_DeviceDesc.bindless_layout texture and sampler sets are both {} "
            "(default initialized?): provide the sets and bindings your shaders "
            "use for the bindless texture and sampler arrays",
            fmt_uint(desc->bindless_layout.texture_set)
            );
    }
    if(desc->bindless_layout.texture_set >= RB_VK_BINDLESS_SET_COUNT || desc->bindless_layout.sampler_set >= RB_VK_BINDLESS_SET_COUNT){
        FatalError("RB_DeviceDesc.bindless_layout sets must be 0 and 1 (texture set {}, sampler set {})",
          fmt_uint(desc->bindless_layout.texture_set),
          fmt_uint(desc->bindless_layout.sampler_set));
    }
    backend->swapchain_arena = arena_create(.reserve_size = DOT_KB(16), .name = str8("Vk Swapchain"));

    rb_vk_procedures_load_loader(vk);
    // backend->vk_allocator = VkAllocatorParams(ctx_arena);
    u32 validation_layer_count = rb_vk_g_config.validation_layer_count;
    if(!rb_vk_all_layers(vk, &rb_vk_g_config)){
        log_warning("Could not find all requested layers, continuing without validation layers");
        validation_layer_count = 0;
    }

    RB_VK_InstanceExtensionSupport instance_extension_support = rb_vk_instance_all_required_extensions(vk, &rb_vk_g_config);
    if(!instance_extension_support.has_all_required){
        FatalError("Could not find all requested instance extensions");
    }

    u32 instance_extension_count = 0;
    const char **instance_extensions = push_array(s.arena, const char*, RB_VK_InstanceExtensionKind_Count + 1);
    for(u32 i = 0; i < RB_VK_InstanceExtensionKind_Count; ++i){
        if(instance_extension_support.is_enabled[i]){
            instance_extensions[instance_extension_count++] = rb_vk_g_config.instance.extensions[i].name.cstr;
        }
    }
    instance_extensions[instance_extension_count++] = rb_vk_surface_extension_name(window.kind);

    VkDebugUtilsMessengerCreateInfoEXT debug_utils_info = {0};
    if(DOT_ENABLED(RB_VK_DEBUG_UTILS_ENABLE)){
        debug_utils_info = (VkDebugUtilsMessengerCreateInfoEXT)
        {
            .sType           = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,

            .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT
                | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT
                | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,

            .messageType     = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT
                | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT
                | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
            .pfnUserCallback = rb_vk_debug_callback,
            .pUserData       = backend,
        };
    }
    RB_VK_CHECK(vk->vkCreateInstance(
        &(VkInstanceCreateInfo)
        {
            .sType                   = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,

            .enabledLayerCount      = validation_layer_count,
            .ppEnabledLayerNames    = cstr_array_from_string8_array(s.arena,
                validation_layer_count,
                rb_vk_g_config.validation_layers),

            .enabledExtensionCount      = instance_extension_count,
            .ppEnabledExtensionNames    = instance_extensions,

            .pApplicationInfo = &(VkApplicationInfo)
            {
                .sType              = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                .pApplicationName   = rb_vk_g_config.instance.application_name.cstr,
                .applicationVersion = rb_vk_g_config.instance.application_version,
                .pEngineName        = rb_vk_g_config.instance.engine_name.cstr,
                .engineVersion      = rb_vk_g_config.instance.engine_version,
                .apiVersion         = rb_vk_g_config.instance.api_version,
            },
            .pNext = &debug_utils_info,
        },
        NULL, &backend->instance));

    rb_vk_procedures_load_instance(vk, backend->instance);

    if(DOT_ENABLED(RB_VK_DEBUG_UTILS_ENABLE)){
        if(vk->vkCreateDebugUtilsMessengerEXT){
            RB_VK_CHECK(vk->vkCreateDebugUtilsMessengerEXT(backend->instance, &debug_utils_info, NULL, &backend->debug_messenger));
        }
    }

    // --- Create Surface ---
    RB_VK_CHECK(rb_vk_surface_create(backend, window, &backend->surface));
    // --- Create Device ---
    {
        RB_VK_Device *device = &backend->device;
        *device = rb_vk_pick_best_device(backend, &rb_vk_g_config);
        device->has_swapchain_color_space = instance_extension_support.is_enabled[RB_VK_InstanceExtensionKind_SwapchainColorSpace];
        device->device_properties = push_struct(backend_arena, VkPhysicalDeviceProperties);

        vk->vkGetPhysicalDeviceProperties(device->vk_gpu, device->device_properties);
        log_info("Vulkan version: {}.{}.{}",
                  fmt_uint(VK_VERSION_MAJOR(device->device_properties->apiVersion)),
                  fmt_uint(VK_VERSION_MINOR(device->device_properties->apiVersion)),
                  fmt_uint(VK_VERSION_PATCH(device->device_properties->apiVersion)));

        RB_VK_QueueFamilies queue_families = rb_vk_queue_families_select(backend, device->vk_gpu);
        u32 requested_queue_counts[RB_QUEUE_KIND_COUNT] = {
            [RB_QueueKind_General / RB_QUEUE_PER_KIND_MAX] = DOT_MAX(desc->general_queue_count, 1),
            [RB_QueueKind_Compute / RB_QUEUE_PER_KIND_MAX] = desc->compute_queue_count,
            [RB_QueueKind_Copy    / RB_QUEUE_PER_KIND_MAX] = desc->copy_queue_count,
        };
        String8 queue_kind_names[RB_QUEUE_KIND_COUNT] = { str8_lit("general"), str8_lit("compute"), str8_lit("copy") };
        f32 queue_priorities[RB_QUEUE_PER_KIND_MAX];
        for(u32 i = 0; i < RB_QUEUE_PER_KIND_MAX; ++i){
            queue_priorities[i] = 1.0f;
        }

        VkDeviceQueueCreateInfo queue_infos[RB_QUEUE_KIND_COUNT];
        u32 queue_info_count = 0;
        for(u32 block = 0; block < RB_QUEUE_KIND_COUNT; ++block){
            u32 available_count = queue_families.available_count[block];
            b32 is_kind_missing = requested_queue_counts[block] > 0 && available_count == 0;
            if(is_kind_missing){
                log_warning("{} {} queue(s) requested, but the GPU has no {} queue family", fmt_uint(requested_queue_counts[block]), fmt_str8(queue_kind_names[block]), fmt_str8(queue_kind_names[block]));
            }
            u32 offered_count = DOT_MIN(available_count, RB_QUEUE_PER_KIND_MAX);
            u32 queue_count   = DOT_MIN(requested_queue_counts[block], offered_count);
            device->queue_counts[block] = queue_count;
            if(queue_count == 0){
                continue;
            }
            device->used_queue_family_indices[device->used_queue_family_count++] = queue_families.family_index[block];
            queue_infos[queue_info_count++] = (VkDeviceQueueCreateInfo){
                .sType            = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                .queueFamilyIndex = queue_families.family_index[block],
                .queueCount       = queue_count,
                .pQueuePriorities = queue_priorities,
            };
        }
        device->copy_texture_granularity = queue_families.copy_texture_granularity;

        RB_VK_DeviceFeatureSupport feature_support = rb_vk_physical_device_all_required_extensions(vk, &rb_vk_g_config, device->vk_gpu);
        b32 has_descriptor_heap = feature_support.is_enabled[RB_VK_DeviceFeatureKind_DescriptorHeap] && feature_support.is_enabled[RB_VK_DeviceFeatureKind_ShaderUntypedPointers];
        if(has_descriptor_heap){
            feature_support.is_enabled[RB_VK_DeviceFeatureKind_DescriptorBuffer] = false;
        }else{
            feature_support.is_enabled[RB_VK_DeviceFeatureKind_DescriptorHeap] = false;
            feature_support.is_enabled[RB_VK_DeviceFeatureKind_ShaderUntypedPointers] = false;
        }

        u32 extension_count = 0;
        const char *extensions[RB_VK_DeviceFeatureKind_Count];
        VkBaseOutStructure *features = NULL;
        for(u32 i = 0; i < RB_VK_DeviceFeatureKind_Count; ++i){
            const RB_VK_DeviceFeature *feature = &rb_vk_g_config.device.features[i];
            if(!feature_support.is_enabled[i]){
                continue;
            }
            if(feature->extension.size){
                extensions[extension_count++] = feature->extension.cstr;
            }
            if(feature->features){
                VkBaseOutStructure *next = feature->features;
                next->pNext = features;
                features = next;
            }
        }
        device->has_mesh_shaders  = feature_support.is_enabled[RB_VK_DeviceFeatureKind_MeshShader];
        device->has_memory_budget = feature_support.is_enabled[RB_VK_DeviceFeatureKind_MemoryBudget];
        device->has_device_address_commands = feature_support.is_enabled[RB_VK_DeviceFeatureKind_DeviceAddressCommands];
        if(!device->has_device_address_commands){
            log_warning("VK_KHR_device_address_commands unsupported, falling back to resolving GPU addresses to VkBuffers");
        }
        device->has_descriptor_heap = cast(b8)has_descriptor_heap;
        if(!device->has_descriptor_heap){
            log_warning("VK_EXT_descriptor_heap or VK_KHR_shader_untyped_pointers unsupported, falling back to descriptor buffers");
        }

        VkPhysicalDeviceFeatures supported_core_features;
        vk->vkGetPhysicalDeviceFeatures(device->vk_gpu, &supported_core_features);
        VkPhysicalDeviceFeatures core_features = rb_vk_g_config.device.core_features;
        core_features.samplerAnisotropy = supported_core_features.samplerAnisotropy;
        device->has_sampler_anisotropy = cast(b8)supported_core_features.samplerAnisotropy;
        if(!device->has_sampler_anisotropy){
            log_warning("samplerAnisotropy unsupported, samplers fall back to trilinear filtering");
        }
        core_features.textureCompressionBC = supported_core_features.textureCompressionBC;
        device->has_texture_compression_bc = cast(b8)supported_core_features.textureCompressionBC;
        if(!device->has_texture_compression_bc){
            log_warning("textureCompressionBC unsupported, baked textures stay uncompressed");
        }

        for(u32 format_kind = RB_FormatKind_None + 1; format_kind < RB_FormatKind_Count; ++format_kind){
            VkFormatProperties3 format_properties3 = {0};
            format_properties3.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3;
            VkFormatProperties2 format_properties2 = {0};
            format_properties2.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2;
            format_properties2.pNext = &format_properties3;
            VkFormat vk_format = rb_vk_format_from_format_kind(cast(RB_FormatKind)format_kind);
            vk->vkGetPhysicalDeviceFormatProperties2(device->vk_gpu, vk_format, &format_properties2);
            device->optimal_tiling_format_features[format_kind] = format_properties3.optimalTilingFeatures;
        }

        VkDeviceCreateInfo device_create_info = {
            .sType                   = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
            .pQueueCreateInfos       = queue_infos,
            .queueCreateInfoCount    = queue_info_count,
            .pEnabledFeatures        = &core_features,
            .ppEnabledExtensionNames = extensions,
            .enabledExtensionCount   = extension_count,
            .pNext = features,
        };

        RB_VK_CHECK(vk->vkCreateDevice(device->vk_gpu, &device_create_info, NULL, &device->vk_device));
        rb_vk_procedures_load_device(vk, device->vk_device);

        for(u32 block = 0; block < RB_QUEUE_KIND_COUNT; ++block){
            for(u32 local_index = 0; local_index < device->queue_counts[block]; ++local_index){
                RB_VK_Queue *queue = &device->queues[block * RB_QUEUE_PER_KIND_MAX + local_index];
                queue->family_index   = queue_families.family_index[block];
                queue->has_timestamps = queue_families.has_timestamps[block];
                vk->vkGetDeviceQueue(device->vk_device, queue->family_index, local_index, &queue->vk_queue);
            }
            log_info("Created {} {} queue(s)", fmt_uint(device->queue_counts[block]), fmt_str8(queue_kind_names[block]));
        }

        b32 has_general_timestamps = device->queues[RB_QueueKind_General].has_timestamps;
        device->timestamp_query_count = has_general_timestamps ? desc->timestamp_query_max : 0;
        device->timestamp_period_ns   = device->device_properties->limits.timestampPeriod;
        if(device->timestamp_query_count && feature_support.is_enabled[RB_VK_DeviceFeatureKind_CalibratedTimestamps]){
#if DOT_OS_WINDOWS
            device->host_time_domain = VK_TIME_DOMAIN_QUERY_PERFORMANCE_COUNTER_KHR;
#else
            device->host_time_domain = VK_TIME_DOMAIN_CLOCK_MONOTONIC_RAW_KHR;
#endif
            u32 domain_count = 0;
            vk->vkGetPhysicalDeviceCalibrateableTimeDomainsKHR(device->vk_gpu, &domain_count, NULL);
            VkTimeDomainKHR *domains = push_array(s.arena, VkTimeDomainKHR, domain_count);
            vk->vkGetPhysicalDeviceCalibrateableTimeDomainsKHR(device->vk_gpu, &domain_count, domains);
            b32 has_device_domain = false;
            b32 has_host_domain   = false;
            for(u32 i = 0; i < domain_count; ++i){
                has_device_domain |= domains[i] == VK_TIME_DOMAIN_DEVICE_KHR;
                has_host_domain   |= domains[i] == device->host_time_domain;
            }
            device->has_calibrated_timestamps = cast(b8)(has_device_domain && has_host_domain);
        }
        if(device->timestamp_query_count && !device->has_calibrated_timestamps){
            log_info("Calibrated timestamps unsupported, GPU profile zones can drift from CPU zones");
        }
    }
    {
        RB_ColorSpaceKind color_space_kind = desc->swapchain_color_space;
        b32 is_color_space_available = color_space_kind == RB_ColorSpaceKind_Srgb || backend->device.has_swapchain_color_space;
        if(!is_color_space_available){
            log_warning("VK_EXT_swapchain_colorspace unsupported, swapchain color space falls back to sRGB");
            color_space_kind = RB_ColorSpaceKind_Srgb;
        }
        RB_VK_SwapchainDetails details = {
            .preferred_format       = rb_vk_format_from_format_kind(desc->swapchain_format),
            .preferred_color_space  = rb_vk_color_space_from_color_space_kind(color_space_kind),
            .preferred_present_mode = rb_vk_present_mode_from_present_mode_kind(desc->present_mode),
        };
        rb_vk_physical_device_swapchain_support(backend, backend->device.vk_gpu, &details);
        b32 is_preferred_surface_format = details.best_surface_format.format == details.preferred_format &&
                                          details.best_surface_format.colorSpace == details.preferred_color_space;
        if(!is_preferred_surface_format){
            log_warning("Surface doesn't offer swapchain format {} with color space {}, using the first surface format",
                        fmt_uint(desc->swapchain_format), fmt_uint(color_space_kind));
        }
        backend->swapchain.image_format      = details.best_surface_format.format;
        backend->swapchain.color_space       = details.best_surface_format.colorSpace;
        backend->swapchain.recreate_required = true;
    }

    {
        VkFormat preferred = rb_vk_format_from_format_kind(desc->depth_format);
        VkFormatFeatureFlags2 features = backend->device.optimal_tiling_format_features[desc->depth_format];
        VkFormatFeatureFlags2 need     = VK_FORMAT_FEATURE_2_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT;
        if(DOT_BITS_MATCH(features, need)){
            backend->depth_format = preferred;
        }else{
            log_warning("Depth format {} unsupported, falling back to D16_UNORM", fmt_str8(rfl_string8_from_enum(RB_FormatKind, desc->depth_format)));
            backend->depth_format = VK_FORMAT_D16_UNORM;
        }
    }

    {
        VkFormat preferred = rb_vk_format_from_format_kind(desc->output_color_format);
        VkFormatFeatureFlags2 features = backend->device.optimal_tiling_format_features[desc->output_color_format];
        VkFormatFeatureFlags2 need     = VK_FORMAT_FEATURE_2_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_2_COLOR_ATTACHMENT_BLEND_BIT | VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT;
        if(DOT_BITS_MATCH(features, need)){
            backend->output_color_format = preferred;
        }else{
            log_warning("Output color format {} unsupported, falling back to Rgba16_Float", fmt_str8(rfl_string8_from_enum(RB_FormatKind, desc->output_color_format)));
            backend->output_color_format = VK_FORMAT_R16G16B16A16_SFLOAT;
        }
    }
    rb_vk_texture_memory_select(backend);

    {
        VkDevice device = backend->device.vk_device;
        {
            Assert(desc->frame_overlap <= RB_VK_SWAPCHAIN_IMAGE_MAX, "frame_overlap {} is above RB_VK_SWAPCHAIN_IMAGE_MAX ({})", fmt_uint(desc->frame_overlap), fmt_uint(RB_VK_SWAPCHAIN_IMAGE_MAX));
            backend->present_context_count = desc->frame_overlap;
            for(u32 i = 0; i < backend->present_context_count; ++i){
                RB_VK_PresentContext *context = &backend->present_contexts[i];
                RB_VK_CHECK(vk->vkCreateFence(device,
                    &(VkFenceCreateInfo){
                        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                        .flags = VK_FENCE_CREATE_SIGNALED_BIT,
                    },
                    NULL, &context->present_fence));

                VkSemaphoreCreateInfo semaphore_info = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
                RB_VK_CHECK(vk->vkCreateSemaphore(device, &semaphore_info, NULL, &context->image_acquired_semaphore));
                RB_VK_CHECK(vk->vkCreateSemaphore(device, &semaphore_info, NULL, &context->render_finished_semaphore));
            }

            VkSemaphoreTypeCreateInfo retirement_type_info = {
                .sType         = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
                .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
                .initialValue  = 0,
            };
            VkSemaphoreCreateInfo retirement_info = {
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
                .pNext = &retirement_type_info,
            };
            RB_VK_CHECK(vk->vkCreateSemaphore(device, &retirement_info, NULL, &backend->presentation_retirement_semaphore));
            backend->presentation_retirement_value = 0;
        }
        if(backend->device.has_descriptor_heap){
            backend->bindless_info.heap_properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_HEAP_PROPERTIES_EXT;
            VkPhysicalDeviceProperties2 properties2 = {0};
            properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
            properties2.pNext = &backend->bindless_info.heap_properties;
            vk->vkGetPhysicalDeviceProperties2(backend->device.vk_gpu, &properties2);
        }else{
            rb_vk_descriptor_buffer_layout_create(backend);
        }
    }

    scratch_end(s);
    return(device_h);
}

internal RB_DeviceInfo
rb_vk_device_info(RB_Device device)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_DeviceInfo rb_info = {0};
    rb_info.kind = RB_BackendKind_Vk;
    VkPhysicalDeviceProperties *properties = backend->device.device_properties;
    rb_info.is_integrated_gpu =cast(b8) backend->device.is_integrated_gpu;
    rb_info.vendor_id          = properties->vendorID;
    rb_info.driver_version     = properties->driverVersion;
    rb_info.api_version        = properties->apiVersion;
    rb_info.swapchain_format   = rb_vk_format_kind_from_vk_format(backend->swapchain.image_format);
    rb_info.swapchain_color_space = rb_vk_color_space_kind_from_color_space(backend->swapchain.color_space);
    rb_info.depth_format       = rb_vk_format_kind_from_vk_format(backend->depth_format);
    rb_info.output_color_format = rb_vk_format_kind_from_vk_format(backend->output_color_format);
    rb_info.texture_heap_alignment  = backend->device.texture_heap_alignment;
    if(backend->device.has_descriptor_heap){
        rb_info.texture_descriptor_size = backend->bindless_info.heap_properties.imageDescriptorSize;
        rb_info.sampler_descriptor_size = backend->bindless_info.heap_properties.samplerDescriptorSize;
    }else{
        i64 texture_descriptor_size = rb_vk_descriptor_buffer_descriptor_size(backend, RB_MemoryKind_TextureDescriptorHeap);
        i64 sampler_descriptor_size = rb_vk_descriptor_buffer_descriptor_size(backend, RB_MemoryKind_SamplerDescriptorHeap);
        rb_info.texture_descriptor_size = cast(u64)texture_descriptor_size;
        rb_info.sampler_descriptor_size = cast(u64)sampler_descriptor_size;
    }
    rb_info.timestamp_period_ns     = backend->device.timestamp_query_count ? backend->device.timestamp_period_ns : 0.0f;

    rb_info.has_descriptor_heap     = backend->device.has_descriptor_heap;
    rb_info.has_mesh_shaders        = backend->device.has_mesh_shaders;
    rb_info.has_texture_compression_bc = backend->device.has_texture_compression_bc;
    rb_info.general_queue_count        = backend->device.queue_counts[RB_QueueKind_General / RB_QUEUE_PER_KIND_MAX];
    rb_info.compute_queue_count        = backend->device.queue_counts[RB_QueueKind_Compute / RB_QUEUE_PER_KIND_MAX];
    rb_info.copy_queue_count           = backend->device.queue_counts[RB_QueueKind_Copy    / RB_QUEUE_PER_KIND_MAX];
    rb_info.copy_texture_granularity   = backend->device.copy_texture_granularity;
    rb_info.has_general_queue_timestamps = backend->device.queues[RB_QueueKind_General].has_timestamps;
    rb_info.has_compute_queue_timestamps = backend->device.queues[RB_QueueKind_Compute].has_timestamps;
    rb_info.has_copy_queue_timestamps    = backend->device.queues[RB_QueueKind_Copy].has_timestamps;
    rb_info.name = str8_from_cstring(properties->deviceName);
    return(rb_info);
}

internal i32x2
rb_vk_swapchain_extent_get(RB_Device device)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    VkExtent2D extent = backend->swapchain.extent;
    return((i32x2){ .x = cast(i32) extent.width, .y = cast(i32) extent.height });
}

internal void
rb_vk_wait_idle(RB_Device device)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_VK_Procedures *vk = &backend->procedures;
    RB_VK_CHECK(vk->vkDeviceWaitIdle(backend->device.vk_device));
    rb_vk_present_contexts_wait(backend);
}

internal RB_RenderView
rb_vk_render_view_create(RB_Texture texture_h, RB_RenderViewDesc desc)
{
    RB_VK_Texture    *texture = RB_HANDLE_UNPACK(RB_VK_Texture*, texture_h);
    RB_VK_BackendCtx *backend = texture->backend;
    RB_VK_Procedures *vk = &backend->procedures;

    RB_VK_RenderView *view = SLL_STACK_POP_Z(backend->render_view_free);
    if(!view){
        view = push_struct_no_zero(backend->permanent_arena, RB_VK_RenderView);
    }
    view->backend           = backend;
    view->is_swapchain_view = false;
    view->extent            = (VkExtent2D){
        DOT_MAX(1u, texture->vk_extent3d.width  >> desc.mip_level),
        DOT_MAX(1u, texture->vk_extent3d.height >> desc.mip_level),
    };

    VkImageViewCreateInfo view_info = {0};
    view_info.sType                           = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view_info.image                           = texture->vk_image;
    view_info.viewType                        = VK_IMAGE_VIEW_TYPE_2D;
    view_info.format                          = texture->vk_format;
    view_info.subresourceRange.aspectMask     = texture->vk_aspect;
    view_info.subresourceRange.baseMipLevel   = desc.mip_level;
    view_info.subresourceRange.levelCount     = 1;
    view_info.subresourceRange.baseArrayLayer = desc.slice;
    view_info.subresourceRange.layerCount     = 1;
    RB_VK_CHECK(vk->vkCreateImageView(backend->device.vk_device, &view_info, NULL, &view->vk_image_view));
    rb_vk_resource_set_name(backend, VK_OBJECT_TYPE_IMAGE_VIEW, cast(u64)view->vk_image_view, DOT_DebugNameGet(texture->debug_name));
    RB_RenderView h = RB_HANDLE_PACK(RB_RenderView, RB_BackendKind_Vk, view);
    return(h);
}

internal void
rb_vk_render_view_destroy(RB_RenderView handle)
{
    if(!RB_HANDLE_VALID(handle)){ return; }
    RB_VK_RenderView *view = RB_HANDLE_UNPACK(RB_VK_RenderView*, handle);

    Assert(!view->is_swapchain_view, "Swapchain render views are owned by the backend");
    RB_VK_BackendCtx *backend = view->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    vk->vkDestroyImageView(backend->device.vk_device, view->vk_image_view, NULL);
    SLL_STACK_PUSH(backend->render_view_free, view);
}

////////////////////////////////////////////////////////////////
/// Command recording, timeline completion, dynamic rendering (Phase 3)

internal RB_TimelineSemaphore
rb_vk_timeline_create(RB_Device device, u64 initial_value)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_VK_Procedures *vk = &backend->procedures;
    RB_VK_TimelineSemaphore *timeline = SLL_STACK_POP_Z(backend->timeline_free);
    if(!timeline){
        timeline = push_struct(backend->permanent_arena, RB_VK_TimelineSemaphore);
    }
    timeline->backend = backend;

    VkSemaphoreTypeCreateInfo type_info = {0};
    type_info.sType         = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
    type_info.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
    type_info.initialValue  = initial_value;

    VkSemaphoreCreateInfo create_info = {0};
    create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    create_info.pNext = &type_info;

    RB_VK_CHECK(vk->vkCreateSemaphore(backend->device.vk_device, &create_info, NULL, &timeline->vk_semaphore));
    RB_TimelineSemaphore h = RB_HANDLE_PACK(RB_TimelineSemaphore, RB_BackendKind_Vk, timeline);
    return(h);
}

internal void
rb_vk_timeline_destroy(RB_TimelineSemaphore semaphore)
{
    if(!RB_HANDLE_VALID(semaphore)){ return; }
    RB_VK_TimelineSemaphore *timeline = RB_HANDLE_UNPACK(RB_VK_TimelineSemaphore*, semaphore);
    RB_VK_BackendCtx        *backend  = timeline->backend;
    RB_VK_Procedures        *vk       = &backend->procedures;
    vk->vkDestroySemaphore(backend->device.vk_device, timeline->vk_semaphore, NULL);
    SLL_STACK_PUSH(backend->timeline_free, timeline);
}

internal u64
rb_vk_timeline_completed_value(RB_TimelineSemaphore semaphore)
{
    RB_VK_TimelineSemaphore *timeline = RB_HANDLE_UNPACK(RB_VK_TimelineSemaphore*, semaphore);
    RB_VK_Procedures        *vk       = &timeline->backend->procedures;
    u64 value = 0;
    vk->vkGetSemaphoreCounterValue(timeline->backend->device.vk_device, timeline->vk_semaphore, &value);
    return(value);
}

internal void
rb_vk_timeline_wait(RB_TimelinePoint point)
{
    RB_VK_TimelineSemaphore *timeline = RB_HANDLE_UNPACK(RB_VK_TimelineSemaphore*, point.semaphore);
    RB_VK_Procedures        *vk       = &timeline->backend->procedures;
    VkSemaphoreWaitInfo wait_info = {0};
    wait_info.sType          = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
    wait_info.semaphoreCount = 1;
    wait_info.pSemaphores    = &timeline->vk_semaphore;
    wait_info.pValues        = &point.value;
    RB_VK_CHECK(vk->vkWaitSemaphores(timeline->backend->device.vk_device, &wait_info, U64_MAX));
}

internal RB_TimestampCalibration
rb_vk_timestamp_calibrate(RB_Device device_h)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device_h);
    RB_VK_Procedures *vk = &backend->procedures;
    RB_TimestampCalibration result = {0};
    RB_VK_Device *device = &backend->device;
    if(!device->has_calibrated_timestamps){
        return(result);
    }
    VkCalibratedTimestampInfoKHR infos[2] = {
        { .sType = VK_STRUCTURE_TYPE_CALIBRATED_TIMESTAMP_INFO_KHR, .timeDomain = VK_TIME_DOMAIN_DEVICE_KHR },
        { .sType = VK_STRUCTURE_TYPE_CALIBRATED_TIMESTAMP_INFO_KHR, .timeDomain = device->host_time_domain },
    };
    u64 best_deviation = U64_MAX;
    for(u32 i = 0; i < RB_TIMESTAMP_CALIBRATION_SAMPLES; ++i){
        u64 timestamps[2];
        u64 deviation = 0;
        if(vk->vkGetCalibratedTimestampsKHR(device->vk_device, 2, infos, timestamps, &deviation) != VK_SUCCESS){
            continue;
        }
        if(deviation < best_deviation){
            best_deviation   = deviation;
            result.valid     = true;
            result.gpu_ticks = timestamps[0];
            result.cpu_ns    = os_time_ns_from_counter(timestamps[1]);
        }
    }
    return(result);
}

internal RB_SwapchainFrame
rb_vk_cmd_list_swapchain_frame_acquire(RB_CommandList cmd_list_h)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_BackendCtx *backend = cmd->allocator->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    RB_VK_Swapchain *swapchain = &backend->swapchain;
    VkDevice device = backend->device.vk_device;
    Assert(!swapchain->image_acquired, "Swapchain image already acquired - present it with rb_submit_and_present first");

    VkExtent2D surface_extent = rb_vk_surface_extent(backend);
    b32 surface_resized = surface_extent.width != swapchain->extent.width || surface_extent.height != swapchain->extent.height;
    if(surface_resized){
        swapchain->recreate_required = true;
    }

    RB_VK_PresentContext *context = &backend->present_contexts[backend->next_present_context];
    RB_VK_CHECK(vk->vkWaitForFences(device, 1, &context->present_fence, VK_TRUE, U64_MAX));
    rb_vk_retired_swapchains_collect(backend);

    u32 image_index = 0;
    bool image_acquired = true;
    for(;;){
        if(swapchain->recreate_required){
            surface_extent = rb_vk_surface_extent(backend);
            if(surface_extent.width == 0 || surface_extent.height == 0){
                image_acquired = false;
                break;
            }
            rb_vk_swapchain_recreate(backend);
        }
        if(swapchain->extent.width == 0 || swapchain->extent.height == 0){
            image_acquired = false;
            break;
        }
        VkResult result = vk->vkAcquireNextImageKHR(device, swapchain->swapchain, U64_MAX, context->image_acquired_semaphore, VK_NULL_HANDLE, &image_index);
        if(result == VK_ERROR_OUT_OF_DATE_KHR){
            swapchain->recreate_required = true;
            continue;
        }
        if(result != VK_SUBOPTIMAL_KHR){ RB_VK_CHECK(result); }
        swapchain->recreate_required = result == VK_SUBOPTIMAL_KHR;
        break;
    }
    RB_SwapchainFrame frame = {0};
    if(image_acquired){
        Assert(image_index < swapchain->swapchain_image_count, "Swapchain returned image {} out of {}", fmt_uint(image_index), fmt_uint(swapchain->swapchain_image_count));

        RB_VK_SwapchainImage *image = &swapchain->swapchain_images[image_index];
        VkImageLayout old_layout = image->is_initialized ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR : VK_IMAGE_LAYOUT_UNDEFINED;
        rb_vk_image_transition(vk, cmd->vk_cmd, image->vk_image, VK_IMAGE_ASPECT_COLOR_BIT, old_layout, VK_IMAGE_LAYOUT_GENERAL);

        swapchain->image_index        = image_index;
        swapchain->present_context    = context;
        swapchain->image_acquired     = true;
        swapchain->acquiring_cmd      = cmd;
        cmd->acquired_swapchain_image = true;

        frame.view   = RB_HANDLE_PACK(RB_RenderView, RB_BackendKind_Vk, &swapchain->render_views[image_index]);
        frame.extent = (i32x2){ .x = cast(i32) swapchain->extent.width, .y = cast(i32) swapchain->extent.height };
    }
    return(frame);
}

internal RB_CommandAllocator
rb_vk_cmd_allocator_create(RB_Device device, u32 queue)
{
    RB_VK_BackendCtx  *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_VK_Procedures  *vk      = &backend->procedures;
    RB_VK_Queue       *vk_queue = rb_vk_queue_from_index(&backend->device, queue);

    RB_VK_CommandAllocator *pool = SLL_STACK_POP_Z(backend->command_pool_free);
    if(!pool){
        pool = push_struct_no_zero(backend->permanent_arena, RB_VK_CommandAllocator);
    }
    pool->backend            = backend;
    pool->queue_family_index = vk_queue->family_index;
    pool->has_timestamps     = cast(b8)(vk_queue->has_timestamps && backend->device.timestamp_query_count > 0);

    VkCommandPoolCreateInfo create_info = {0};
    create_info.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    create_info.queueFamilyIndex = vk_queue->family_index;

    RB_VK_CHECK(vk->vkCreateCommandPool(backend->device.vk_device, &create_info, NULL, &pool->vk_pool));
    RB_CommandAllocator h = RB_HANDLE_PACK(RB_CommandAllocator, RB_BackendKind_Vk, pool);
    return(h);
}

internal void
rb_vk_cmd_allocator_destroy(RB_CommandAllocator pool_h)
{
    RB_VK_CommandAllocator *pool = RB_HANDLE_UNPACK(RB_VK_CommandAllocator*, pool_h);
    if(!pool){ return; }
    RB_VK_BackendCtx *backend = pool->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    VkDevice device = backend->device.vk_device;
    for(RB_VK_CommandList *cmd = pool->first; cmd; cmd = cmd->next){
        if(cmd->timestamp_pool){ vk->vkDestroyQueryPool(device, cmd->timestamp_pool, NULL); }
    }
    vk->vkDestroyCommandPool(device, pool->vk_pool, NULL);
    SLL_STACK_PUSH(backend->command_pool_free, pool);
}

internal void
rb_vk_cmd_allocator_reset(RB_CommandAllocator pool_h)
{
    RB_VK_CommandAllocator *pool = RB_HANDLE_UNPACK(RB_VK_CommandAllocator*, pool_h);
    RB_VK_Procedures  *vk = &pool->backend->procedures;
    for(RB_VK_CommandList *cmd = pool->first; cmd; cmd = cmd->next){
        Assert(!cmd->acquired_swapchain_image, "An acquired swapchain image must be presented before resetting its command allocator");
        cmd->timestamp_count = 0;
        cmd->is_submitted    = false;
    }
    RB_VK_CHECK(vk->vkResetCommandPool(pool->backend->device.vk_device, pool->vk_pool, 0));
    pool->next_free = pool->first;
}

internal void
rb_vk_cmd_allocator_read_timestamps(RB_CommandAllocator pool_h)
{
    RB_VK_CommandAllocator *pool = RB_HANDLE_UNPACK(RB_VK_CommandAllocator*, pool_h);
    RB_VK_Procedures *vk = &pool->backend->procedures;
    VkDevice device = pool->backend->device.vk_device;
    for(RB_VK_CommandList *cmd = pool->first; cmd; cmd = cmd->next){
        if(!cmd->is_submitted){ continue; }
        for(u32 i = 0; i < cmd->timestamp_count; ++i){
            VkResult result = vk->vkGetQueryPoolResults(device, cmd->timestamp_pool, i, 1, sizeof(u64), cmd->timestamp_dsts[i], sizeof(u64), VK_QUERY_RESULT_64_BIT);
            Assert(result == VK_SUCCESS, "Timestamps read before their submit completed");
        }
        cmd->timestamp_count = 0;
    }
}

internal RB_CommandList
rb_vk_cmd_list_begin(RB_CommandAllocator pool_h)
{
    RB_VK_CommandAllocator *pool    = RB_HANDLE_UNPACK(RB_VK_CommandAllocator*, pool_h);
    RB_VK_BackendCtx  *backend = pool->backend;
    RB_VK_Procedures  *vk      = &backend->procedures;
    VkDevice device = backend->device.vk_device;

    RB_VK_CommandList *cmd = SLL_STACK_POP(pool->next_free);
    if(!cmd){
        cmd = push_struct(backend->permanent_arena, RB_VK_CommandList);
        cmd->allocator = pool;
        VkCommandBufferAllocateInfo alloc_info = {0};
        alloc_info.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        alloc_info.commandPool        = pool->vk_pool;
        alloc_info.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        alloc_info.commandBufferCount = 1;
        RB_VK_CHECK(vk->vkAllocateCommandBuffers(device, &alloc_info, &cmd->vk_cmd));

        if(pool->has_timestamps){
            VkQueryPoolCreateInfo query_info = {0};
            query_info.sType      = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
            query_info.queryType  = VK_QUERY_TYPE_TIMESTAMP;
            query_info.queryCount = backend->device.timestamp_query_count;
            RB_VK_CHECK(vk->vkCreateQueryPool(device, &query_info, NULL, &cmd->timestamp_pool));
            cmd->timestamp_dsts = push_array(backend->permanent_arena, u64*, backend->device.timestamp_query_count);
        }
        SLL_QUEUE_PUSH(pool->first, pool->last, cmd);
    }

    VkCommandBufferBeginInfo begin_info = {0};
    begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    RB_VK_CHECK(vk->vkBeginCommandBuffer(cmd->vk_cmd, &begin_info));

    if(cmd->timestamp_pool){
        vk->vkResetQueryPool(device, cmd->timestamp_pool, 0, backend->device.timestamp_query_count);
    }
    cmd->timestamp_count          = 0;
    cmd->has_epilogue             = false;
    cmd->acquired_swapchain_image = false;
    cmd->is_submitted             = false;

    RB_CommandList h = RB_HANDLE_PACK(RB_CommandList, RB_BackendKind_Vk, cmd);
    return(h);
}

internal void
rb_vk_cmd_list_end(RB_CommandList cmd_list_h)
{
    RB_VK_CommandList *cmd     = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_BackendCtx    *backend = cmd->allocator->backend;
    RB_VK_Procedures    *vk      = &backend->procedures;
    RB_VK_CHECK(vk->vkEndCommandBuffer(cmd->vk_cmd));

    if(cmd->acquired_swapchain_image){
        if(!cmd->epilogue_vk_cmd){
            VkCommandBufferAllocateInfo alloc_info = {0};
            alloc_info.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            alloc_info.commandPool        = cmd->allocator->vk_pool;
            alloc_info.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            alloc_info.commandBufferCount = 1;
            RB_VK_CHECK(vk->vkAllocateCommandBuffers(backend->device.vk_device, &alloc_info, &cmd->epilogue_vk_cmd));
        }

        VkCommandBufferBeginInfo begin_info = {0};
        begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        RB_VK_CHECK(vk->vkBeginCommandBuffer(cmd->epilogue_vk_cmd, &begin_info));

        RB_VK_Swapchain      *swapchain       = &backend->swapchain;
        RB_VK_SwapchainImage *swapchain_image = &swapchain->swapchain_images[swapchain->image_index];
        rb_vk_image_transition(vk, cmd->epilogue_vk_cmd, swapchain_image->vk_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);

        RB_VK_CHECK(vk->vkEndCommandBuffer(cmd->epilogue_vk_cmd));
        cmd->has_epilogue = true;
    }
}

internal VkPipelineStageFlags2
rb_vk_pipeline_stage_flags2_from_rb_stage(RB_StageFlags stage)
{
    VkPipelineStageFlags2 flags = 0;
    if(DOT_BITS_ANY(stage, RB_StageBit_Indirect))          flags |= VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT;
    if(DOT_BITS_ANY(stage, RB_StageBit_IndexInput))        flags |= VK_PIPELINE_STAGE_2_INDEX_INPUT_BIT;
    if(DOT_BITS_ANY(stage, RB_StageBit_Vertex))            flags |= VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
    if(DOT_BITS_ANY(stage, RB_StageBit_Task))              flags |= VK_PIPELINE_STAGE_2_TASK_SHADER_BIT_EXT;
    if(DOT_BITS_ANY(stage, RB_StageBit_Mesh))              flags |= VK_PIPELINE_STAGE_2_MESH_SHADER_BIT_EXT;
    if(DOT_BITS_ANY(stage, RB_StageBit_DepthStencilTests)) flags |= VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    if(DOT_BITS_ANY(stage, RB_StageBit_Fragment))          flags |= VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    if(DOT_BITS_ANY(stage, RB_StageBit_ColorOutput))       flags |= VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    if(DOT_BITS_ANY(stage, RB_StageBit_Compute))           flags |= VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    if(DOT_BITS_ANY(stage, RB_StageBit_Transfer))          flags |= VK_PIPELINE_STAGE_2_COPY_BIT;
    if(DOT_BITS_ANY(stage, RB_StageBit_Host))              flags |= VK_PIPELINE_STAGE_2_HOST_BIT;
    if(DOT_BITS_ANY(stage, RB_StageBit_AllCommands))       flags |= VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    return(flags);
}

internal VkAccessFlags2
rb_vk_access_flags_from_rb_access(RB_AccessFlags access)
{
    VkAccessFlags2 flags = 0;
    if(DOT_BITS_ANY(access, RB_AccessBit_TransferRead))      flags |= VK_ACCESS_2_TRANSFER_READ_BIT;
    if(DOT_BITS_ANY(access, RB_AccessBit_TransferWrite))     flags |= VK_ACCESS_2_TRANSFER_WRITE_BIT;
    if(DOT_BITS_ANY(access, RB_AccessBit_ShaderRead))        flags |= VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    if(DOT_BITS_ANY(access, RB_AccessBit_ShaderWrite))       flags |= VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    if(DOT_BITS_ANY(access, RB_AccessBit_ColorRead))         flags |= VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
    if(DOT_BITS_ANY(access, RB_AccessBit_ColorWrite))        flags |= VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    if(DOT_BITS_ANY(access, RB_AccessBit_DepthStencilRead))  flags |= VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
    if(DOT_BITS_ANY(access, RB_AccessBit_DepthStencilWrite)) flags |= VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    if(DOT_BITS_ANY(access, RB_AccessBit_IndirectRead))      flags |= VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT;
    if(DOT_BITS_ANY(access, RB_AccessBit_IndexRead))         flags |= VK_ACCESS_2_INDEX_READ_BIT;
    if(DOT_BITS_ANY(access, RB_AccessBit_HostRead))          flags |= VK_ACCESS_2_HOST_READ_BIT;
    return(flags);
}

internal void
rb_vk_cmd_list_barrier(RB_CommandList cmd_list_h, RB_StageFlags before_stage, RB_AccessFlags before_access, RB_StageFlags after_stage, RB_AccessFlags after_access)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Procedures    *vk  = &cmd->allocator->backend->procedures;

    VkMemoryBarrier2 barrier = {0};
    barrier.sType         = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask  = rb_vk_pipeline_stage_flags2_from_rb_stage(before_stage);
    barrier.srcAccessMask = rb_vk_access_flags_from_rb_access(before_access);
    barrier.dstStageMask  = rb_vk_pipeline_stage_flags2_from_rb_stage(after_stage);
    barrier.dstAccessMask = rb_vk_access_flags_from_rb_access(after_access);

    VkDependencyInfo dep_info = {0};
    dep_info.sType              = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dep_info.memoryBarrierCount = 1;
    dep_info.pMemoryBarriers    = &barrier;
    vk->vkCmdPipelineBarrier2(cmd->vk_cmd, &dep_info);
}

internal void
rb_vk_cmd_list_set_viewport(RB_CommandList cmd_list_h, RB_Viewport viewport)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Procedures    *vk  = &cmd->allocator->backend->procedures;
    VkViewport vk_viewport = {0};
    vk_viewport.x        = cast(f32) viewport.viewport_rect.x;
    vk_viewport.y        = cast(f32) viewport.viewport_rect.y;
    vk_viewport.width    = cast(f32) viewport.viewport_rect.w;
    vk_viewport.height   = cast(f32) viewport.viewport_rect.h;
    vk_viewport.minDepth = viewport.min_depth;
    vk_viewport.maxDepth = viewport.max_depth;
    vk->vkCmdSetViewport(cmd->vk_cmd, 0, 1, &vk_viewport);
}

internal void
rb_vk_cmd_list_set_scissor(RB_CommandList cmd_list_h, RB_Extent2D16 scissor)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Procedures    *vk  = &cmd->allocator->backend->procedures;
    VkRect2D vk_scissor = {0};
    vk_scissor.offset = (VkOffset2D){ scissor.x, scissor.y };
    vk_scissor.extent = (VkExtent2D){ cast(u32) scissor.w, cast(u32) scissor.h };
    vk->vkCmdSetScissor(cmd->vk_cmd, 0, 1, &vk_scissor);
}

internal void
rb_vk_cmd_list_set_depth_stencil_state(RB_CommandList cmd_list_h, RB_DepthStencilState *state)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    VkCommandBuffer vk_cmd   = cmd->vk_cmd;
    RB_VK_Procedures *vk     = &cmd->allocator->backend->procedures;

    vk->vkCmdSetDepthTestEnable(vk_cmd, state->depth_enable ? VK_TRUE : VK_FALSE);
    vk->vkCmdSetDepthWriteEnable(vk_cmd, state->depth_write_enable ? VK_TRUE : VK_FALSE);
    vk->vkCmdSetDepthCompareOp(vk_cmd, rb_vk_compare_op_from_compare_op_kind(state->depth_comparison));

    vk->vkCmdSetStencilTestEnable(vk_cmd, state->stencil_enable ? VK_TRUE : VK_FALSE);
    RB_StencilState *faces[2] = { &state->front, &state->back };
    VkStencilFaceFlags face_bits[2] = { VK_STENCIL_FACE_FRONT_BIT, VK_STENCIL_FACE_BACK_BIT };
    for(u32 i = 0; i < 2; ++i){
        RB_StencilState *s = faces[i];
        vk->vkCmdSetStencilOp(vk_cmd, face_bits[i],
            rb_vk_stencil_op_from_stencil_op_kind(s->fail),
            rb_vk_stencil_op_from_stencil_op_kind(s->pass),
            rb_vk_stencil_op_from_stencil_op_kind(s->depth_fail),
            rb_vk_compare_op_from_compare_op_kind(s->compare_op));
        vk->vkCmdSetStencilCompareMask(vk_cmd, face_bits[i], s->compare_mask);
        vk->vkCmdSetStencilWriteMask(vk_cmd, face_bits[i], s->write_mask);
        vk->vkCmdSetStencilReference(vk_cmd, face_bits[i], s->reference_mask);
    }
}

internal VkAttachmentLoadOp
rb_vk_attachment_load_op_from_rb_load_op(RB_LoadOpKind kind)
{
    switch(kind){
    case RB_LoadOpKind_Load:     return VK_ATTACHMENT_LOAD_OP_LOAD;
    case RB_LoadOpKind_Clear:    return VK_ATTACHMENT_LOAD_OP_CLEAR;
    case RB_LoadOpKind_DontCare: return VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    }
    return VK_ATTACHMENT_LOAD_OP_DONT_CARE;
}

internal VkAttachmentStoreOp
rb_vk_attachment_store_op_from_rb_store_op(RB_StoreOpKind kind)
{
    return kind == RB_StoreOpKind_Store ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
}

internal void
rb_vk_cmd_list_render_pass_begin(RB_CommandList cmd_list_h, RB_RenderingDesc *desc, RB_RenderingFlags flags)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    VkCommandBuffer vk_cmd = cmd->vk_cmd;
    RB_VK_Procedures *vk   = &cmd->allocator->backend->procedures;

    b32 resuming   = DOT_BITS_ANY(flags, RB_RenderingBit_Resuming);
    b32 suspending = DOT_BITS_ANY(flags, RB_RenderingBit_Suspending);

    VkRenderingAttachmentInfo color_infos[RB_IMAGE_OUTPUTS_MAX] = {0};
    u32 color_attachement_count = 0;
    for(; color_attachement_count < RB_IMAGE_OUTPUTS_MAX; ++color_attachement_count){
        const RB_ColorAttachment *att = &desc->color_attachments[color_attachement_count];
        if(!RB_HANDLE_VALID(att->view)){ break; }

        RB_VK_RenderView *view = RB_HANDLE_UNPACK(RB_VK_RenderView*, att->view);

        color_infos[color_attachement_count].sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        color_infos[color_attachement_count].imageView   = view->vk_image_view;
        color_infos[color_attachement_count].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        color_infos[color_attachement_count].loadOp      = rb_vk_attachment_load_op_from_rb_load_op(att->load_op);
        color_infos[color_attachement_count].storeOp     = rb_vk_attachment_store_op_from_rb_store_op(att->store_op);
        color_infos[color_attachement_count].clearValue.color = (VkClearColorValue){ .float32 = {att->clear_color.r, att->clear_color.g, att->clear_color.b, att->clear_color.a} };
    }

    RB_VK_RenderView *first_color_view = RB_HANDLE_UNPACK(RB_VK_RenderView*, desc->color_attachments[0].view);
    RB_VK_RenderView *dview = RB_HANDLE_UNPACK(RB_VK_RenderView*, desc->depth_attachment.view);
    RB_VK_RenderView *sview = RB_HANDLE_UNPACK(RB_VK_RenderView*, desc->stencil_attachment.view);

    VkRenderingAttachmentInfo depth_info = {0};
    depth_info.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    depth_info.imageView   = dview ? dview->vk_image_view : VK_NULL_HANDLE;
    depth_info.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
    depth_info.loadOp      = rb_vk_attachment_load_op_from_rb_load_op(desc->depth_attachment.load_op);
    depth_info.storeOp     = rb_vk_attachment_store_op_from_rb_store_op(desc->depth_attachment.store_op);
    depth_info.clearValue.depthStencil.depth = desc->depth_attachment.clear_value;

    VkRenderingAttachmentInfo stencil_info = {0};
    stencil_info.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stencil_info.imageView   = sview ? sview->vk_image_view : VK_NULL_HANDLE;
    stencil_info.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
    stencil_info.loadOp      = rb_vk_attachment_load_op_from_rb_load_op(desc->stencil_attachment.load_op);
    stencil_info.storeOp     = rb_vk_attachment_store_op_from_rb_store_op(desc->stencil_attachment.store_op);
    stencil_info.clearValue.depthStencil.stencil = desc->stencil_attachment.clear_value;

    RB_VK_RenderView *area_view = color_attachement_count ? first_color_view : (dview ? dview : sview);
    Assert(area_view, "A render pass needs at least one attachment");
    VkExtent2D area = area_view->extent;
    b32 has_explicit_extent = desc->extent.x || desc->extent.y;
    if(has_explicit_extent){
        area =(VkExtent2D){ cast(u32) desc->extent.x, cast(u32) desc->extent.y };
    }

    VkRenderingInfo rendering_info = {0};
    rendering_info.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
    rendering_info.flags                = (suspending ? VK_RENDERING_SUSPENDING_BIT : 0) | (resuming ? VK_RENDERING_RESUMING_BIT : 0);
    rendering_info.renderArea.extent    = area;
    rendering_info.layerCount           = 1;
    rendering_info.colorAttachmentCount = color_attachement_count;
    rendering_info.pColorAttachments    = color_infos;
    rendering_info.pDepthAttachment     = dview ? &depth_info : NULL;
    rendering_info.pStencilAttachment   = sview ? &stencil_info : NULL;
    vk->vkCmdBeginRendering(vk_cmd, &rendering_info);

    RB_Viewport viewport = {0};
    viewport.viewport_rect = (RB_Extent2D16){ .w = cast(u16) area.width, .h = cast(u16) area.height };
    viewport.max_depth     = 1.0f;
    rb_vk_cmd_list_set_viewport(cmd_list_h, viewport);
    rb_vk_cmd_list_set_scissor(cmd_list_h, viewport.viewport_rect);
    rb_vk_cmd_list_set_depth_stencil_state(cmd_list_h, &(RB_DepthStencilState){ .depth_comparison = RB_CompareOpKind_Always });
}

internal void
rb_vk_cmd_list_render_pass_end(RB_CommandList cmd_list_h)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Procedures    *vk  = &cmd->allocator->backend->procedures;
    vk->vkCmdEndRendering(cmd->vk_cmd);
}

internal void
rb_vk_cmd_list_pso_bind(RB_CommandList cmd_list_h, RB_PSO pso_h)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_PSO *pso = RB_HANDLE_UNPACK(RB_VK_PSO*, pso_h);
    RB_VK_Procedures *vk = &cmd->allocator->backend->procedures;
    vk->vkCmdBindPipeline(cmd->vk_cmd, pso->vk_bind_point, pso->vk_pipeline);
}

internal void
rb_vk_root_push(RB_VK_CommandList *cmd, RB_GpuAddress root)
{
    RB_VK_BackendCtx *backend = cmd->allocator->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    if(!backend->device.has_descriptor_heap){
        VkPushConstantsInfo push_info = {0};
        push_info.sType      = VK_STRUCTURE_TYPE_PUSH_CONSTANTS_INFO;
        push_info.layout     = backend->bindless_info.descriptor_buffer_layout.vk_pipeline_layout;
        push_info.stageFlags = VK_SHADER_STAGE_ALL;
        push_info.size       = sizeof(root);
        push_info.pValues    = &root;
        vk->vkCmdPushConstants2(cmd->vk_cmd, &push_info);
        return;
    }
    VkPushDataInfoEXT info = {0};
    info.sType        = VK_STRUCTURE_TYPE_PUSH_DATA_INFO_EXT;
    info.data.address = &root;
    info.data.size    = sizeof(root);
    vk->vkCmdPushDataEXT(cmd->vk_cmd, &info);
}

internal void
rb_vk_index_buffer_bind(RB_VK_CommandList *cmd, RB_GpuRange indices, RB_IndexKind index_kind)
{
    RB_VK_BackendCtx *backend = cmd->allocator->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    VkIndexType index_type = index_kind == RB_IndexKind_U16 ? VK_INDEX_TYPE_UINT16 : VK_INDEX_TYPE_UINT32;
    if(!backend->device.has_device_address_commands){
        VkDeviceSize offset = 0;
        VkBuffer vk_buffer = rb_vk_buffer_from_gpu_address(backend, indices.gpu, &offset);
        vk->vkCmdBindIndexBuffer(cmd->vk_cmd, vk_buffer, offset, index_type);
        return;
    }
    VkBindIndexBuffer3InfoKHR bind_info = {0};
    bind_info.sType                = VK_STRUCTURE_TYPE_BIND_INDEX_BUFFER_3_INFO_KHR;
    bind_info.addressRange.address = indices.gpu;
    bind_info.addressRange.size    = cast(u64)indices.size;
    bind_info.addressFlags         = VK_ADDRESS_COMMAND_FULLY_BOUND_BIT_KHR;
    bind_info.indexType            = index_type;
    vk->vkCmdBindIndexBuffer3KHR(cmd->vk_cmd, &bind_info);
}

internal void
rb_vk_cmd_list_draw(RB_CommandList cmd_list_h, RB_GpuAddress root, u32 vertex_count, u32 instance_count, u32 first_vertex, u32 first_instance)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Procedures    *vk  = &cmd->allocator->backend->procedures;
    rb_vk_root_push(cmd, root);
    vk->vkCmdDraw(cmd->vk_cmd, vertex_count, instance_count, first_vertex, first_instance);
}

internal void
rb_vk_cmd_list_draw_indexed(RB_CommandList cmd_list_h, RB_GpuAddress root, RB_GpuRange indices, RB_IndexKind index_kind, u32 index_count, u32 instance_count, u32 first_index, i32 vertex_offset, u32 first_instance)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Procedures    *vk  = &cmd->allocator->backend->procedures;
    rb_vk_root_push(cmd, root);
    rb_vk_index_buffer_bind(cmd, indices, index_kind);
    vk->vkCmdDrawIndexed(cmd->vk_cmd, index_count, instance_count, first_index, vertex_offset, first_instance);
}

internal void
rb_vk_cmd_list_draw_indirect(RB_CommandList cmd_list_h, RB_GpuAddress root, RB_GpuRange args, u32 draw_count, u32 stride)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    rb_vk_root_push(cmd, root);

    RB_VK_BackendCtx *backend = cmd->allocator->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    u32 draw_stride = stride ? stride : sizeof(RB_DrawIndirectArgs);
    if(!backend->device.has_device_address_commands){
        VkDeviceSize offset = 0;
        VkBuffer vk_buffer = rb_vk_buffer_from_gpu_address(backend, args.gpu, &offset);
        vk->vkCmdDrawIndirect(cmd->vk_cmd, vk_buffer, offset, draw_count, draw_stride);
        return;
    }
    VkDrawIndirect2InfoKHR info = {0};
    info.sType                = VK_STRUCTURE_TYPE_DRAW_INDIRECT_2_INFO_KHR;
    info.addressRange.address = args.gpu;
    info.addressRange.size    = cast(u64)args.size;
    info.addressRange.stride  = draw_stride;
    info.addressFlags         = VK_ADDRESS_COMMAND_FULLY_BOUND_BIT_KHR;
    info.drawCount            = draw_count;
    vk->vkCmdDrawIndirect2KHR(cmd->vk_cmd, &info);
}

internal void
rb_vk_cmd_list_draw_indexed_indirect(RB_CommandList cmd_list_h, RB_GpuAddress root, RB_GpuRange indices, RB_IndexKind index_kind, RB_GpuRange args, u32 draw_count, u32 stride)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    rb_vk_root_push(cmd, root);
    rb_vk_index_buffer_bind(cmd, indices, index_kind);

    RB_VK_BackendCtx *backend = cmd->allocator->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    u32 draw_stride = stride ? stride : sizeof(RB_DrawIndexedIndirectArgs);
    if(!backend->device.has_device_address_commands){
        VkDeviceSize offset = 0;
        VkBuffer vk_buffer = rb_vk_buffer_from_gpu_address(backend, args.gpu, &offset);
        vk->vkCmdDrawIndexedIndirect(cmd->vk_cmd, vk_buffer, offset, draw_count, draw_stride);
        return;
    }
    VkDrawIndirect2InfoKHR info = {0};
    info.sType                = VK_STRUCTURE_TYPE_DRAW_INDIRECT_2_INFO_KHR;
    info.addressRange.address = args.gpu;
    info.addressRange.size    = cast(u64)args.size;
    info.addressRange.stride  = draw_stride;
    info.addressFlags         = VK_ADDRESS_COMMAND_FULLY_BOUND_BIT_KHR;
    info.drawCount            = draw_count;
    vk->vkCmdDrawIndexedIndirect2KHR(cmd->vk_cmd, &info);
}

internal void
rb_vk_cmd_list_draw_meshlets(RB_CommandList cmd_list_h, RB_GpuAddress root, u32 group_x, u32 group_y, u32 group_z)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Procedures    *vk  = &cmd->allocator->backend->procedures;
    Assert(cmd->allocator->backend->device.has_mesh_shaders, "Meshlet draws need VK_EXT_mesh_shader");
    rb_vk_root_push(cmd, root);
    vk->vkCmdDrawMeshTasksEXT(cmd->vk_cmd, group_x, group_y, group_z);
}

internal void
rb_vk_cmd_list_draw_meshlets_indirect(RB_CommandList cmd_list_h, RB_GpuAddress root, RB_GpuRange args, u32 draw_count, u32 stride)
{
    RB_VK_CommandList *cmd     = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_BackendCtx    *backend = cmd->allocator->backend;
    RB_VK_Procedures    *vk      = &backend->procedures;
    Assert(backend->device.has_mesh_shaders, "Meshlet draws need VK_EXT_mesh_shader");
    rb_vk_root_push(cmd, root);

    u32 draw_stride = stride ? stride : sizeof(RB_DrawMeshletsIndirectArgs);
    if(!backend->device.has_device_address_commands){
        VkDeviceSize offset = 0;
        VkBuffer vk_buffer = rb_vk_buffer_from_gpu_address(backend, args.gpu, &offset);
        vk->vkCmdDrawMeshTasksIndirectEXT(cmd->vk_cmd, vk_buffer, offset, draw_count, draw_stride);
        return;
    }
    VkDrawIndirect2InfoKHR info = {0};
    info.sType                = VK_STRUCTURE_TYPE_DRAW_INDIRECT_2_INFO_KHR;
    info.addressRange.address = args.gpu;
    info.addressRange.size    = cast(u64)args.size;
    info.addressRange.stride  = draw_stride;
    info.addressFlags         = VK_ADDRESS_COMMAND_FULLY_BOUND_BIT_KHR;
    info.drawCount            = draw_count;
    vk->vkCmdDrawMeshTasksIndirect2EXT(cmd->vk_cmd, &info);
}

internal void
rb_vk_cmd_list_dispatch(RB_CommandList cmd_list_h, RB_GpuAddress root, u32 group_x, u32 group_y, u32 group_z)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Procedures    *vk  = &cmd->allocator->backend->procedures;
    rb_vk_root_push(cmd, root);
    vk->vkCmdDispatch(cmd->vk_cmd, group_x, group_y, group_z);
}

internal void
rb_vk_cmd_list_dispatch_indirect(RB_CommandList cmd_list_h, RB_GpuAddress root, RB_GpuRange args)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    rb_vk_root_push(cmd, root);

    RB_VK_BackendCtx *backend = cmd->allocator->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    if(!backend->device.has_device_address_commands){
        VkDeviceSize offset = 0;
        VkBuffer vk_buffer = rb_vk_buffer_from_gpu_address(backend, args.gpu, &offset);
        vk->vkCmdDispatchIndirect(cmd->vk_cmd, vk_buffer, offset);
        return;
    }
    VkDispatchIndirect2InfoKHR info = {0};
    info.sType                = VK_STRUCTURE_TYPE_DISPATCH_INDIRECT_2_INFO_KHR;
    info.addressRange.address = args.gpu;
    info.addressRange.size    = cast(u64)args.size;
    info.addressFlags         = VK_ADDRESS_COMMAND_FULLY_BOUND_BIT_KHR;
    vk->vkCmdDispatchIndirect2KHR(cmd->vk_cmd, &info);
}

internal void
rb_vk_cmd_list_write_timestamp(RB_CommandList cmd_list_h, u64 *dst, RB_StageFlags stage)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    if(!cmd->timestamp_pool){ return; }
    RB_VK_Device *device = &cmd->allocator->backend->device;
    RB_VK_Procedures *vk = &cmd->allocator->backend->procedures;
    Assert(cmd->timestamp_count < device->timestamp_query_count, "More than RB_DeviceDesc.timestamp_query_max ({}) timestamps in one command buffer", fmt_uint(device->timestamp_query_count));

    cmd->timestamp_dsts[cmd->timestamp_count] = dst;
    vk->vkCmdWriteTimestamp2(cmd->vk_cmd, rb_vk_pipeline_stage_flags2_from_rb_stage(stage), cmd->timestamp_pool, cmd->timestamp_count);
    cmd->timestamp_count += 1;
}

internal void
rb_vk_cmd_list_debug_label_begin(RB_CommandList cmd_list_h, String8 name)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Procedures    *vk  = &cmd->allocator->backend->procedures;
    if(!DOT_ENABLED(RB_VK_DEBUG_UTILS_ENABLE) || !vk->vkCmdBeginDebugUtilsLabelEXT){ return; }
    char label[RB_DEBUG_LABEL_SIZE];
    dot_debug_name_set(sizeof(label), label, name);

    VkDebugUtilsLabelEXT label_info = {0};
    label_info.sType      = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
    label_info.pLabelName = label;
    vk->vkCmdBeginDebugUtilsLabelEXT(cmd->vk_cmd, &label_info);
}

internal void
rb_vk_cmd_list_debug_label_end(RB_CommandList cmd_list_h)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Procedures    *vk  = &cmd->allocator->backend->procedures;
    if(!DOT_ENABLED(RB_VK_DEBUG_UTILS_ENABLE) || !vk->vkCmdEndDebugUtilsLabelEXT){ return; }
    vk->vkCmdEndDebugUtilsLabelEXT(cmd->vk_cmd);
}

internal VkSemaphoreSubmitInfo
rb_vk_semaphore_submit_info_from_timeline_point(RB_TimelinePoint point)
{
    RB_VK_TimelineSemaphore *timeline = RB_HANDLE_UNPACK(RB_VK_TimelineSemaphore*, point.semaphore);
    VkSemaphoreSubmitInfo info = {
        .sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = timeline->vk_semaphore,
        .value     = point.value,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
    };
    return(info);
}

internal RB_VK_CommandListSubmitInfos
rb_vk_submit_infos_from_commands(Arena *arena, RB_CommandList *cmds, u32 count)
{
    u32 epilogue_count = 0;
    for(u32 i = 0; i < count; ++i){
        RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmds[i]);
        cmd->is_submitted = true;
        if(cmd->has_epilogue){ epilogue_count += 1; }
    }

    RB_VK_CommandListSubmitInfos submit_infos = slice_create(arena, VkCommandBufferSubmitInfo, count + epilogue_count);

    u32 epilogue_index = count;
    for(i64 i = 0; i < count; ++i){
        RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmds[i]);

        VkCommandBufferSubmitInfo *submit_info = &slice_get(submit_infos, i);
        submit_info->sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        submit_info->commandBuffer = cmd->vk_cmd;

        if(cmd->has_epilogue){
            VkCommandBufferSubmitInfo *epilogue_submit_info = &slice_get(submit_infos, epilogue_index);

            epilogue_submit_info->sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
            epilogue_submit_info->commandBuffer = cmd->epilogue_vk_cmd;
            epilogue_index += 1;
        }
    }
    return(submit_infos);
}


internal void
rb_vk_submit(RB_Device device, RB_SubmitDesc *desc)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_VK_Procedures *vk = &backend->procedures;
    u32 count = desc->command_buffer_count;
    Assert(count > 0, "Submitting needs at least one command buffer");
    for(u32 i = 0; i < count; ++i){
        RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, desc->command_buffers[i]);
        Assert(!cmd->acquired_swapchain_image, "A command buffer passed to rb_cmd_list_swapchain_frame_acquire must be submitted with rb_submit_and_present");
    }
    Scratch scratch = scratch_begin(0,0);
    RB_VK_CommandListSubmitInfos cmd_list_infos = rb_vk_submit_infos_from_commands(scratch.arena, desc->command_buffers, count);

    VkSemaphoreSubmitInfo *wait_infos = push_array(scratch.arena, VkSemaphoreSubmitInfo, desc->wait_count);
    for(u32 i = 0; i < desc->wait_count; ++i){
        wait_infos[i] = rb_vk_semaphore_submit_info_from_timeline_point(desc->waits[i]);
    }
    VkSemaphoreSubmitInfo signal_info = rb_vk_semaphore_submit_info_from_timeline_point(desc->completion);

    VkSubmitInfo2 submit = {0};
    submit.sType                     = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submit.waitSemaphoreInfoCount    = desc->wait_count;
    submit.pWaitSemaphoreInfos       = wait_infos;
    submit.commandBufferInfoCount    = cast(u32)cmd_list_infos.count;
    submit.pCommandBufferInfos       = cmd_list_infos.data;
    submit.signalSemaphoreInfoCount  = 1;
    submit.pSignalSemaphoreInfos     = &signal_info;
    RB_VK_Queue *queue = rb_vk_queue_from_index(&backend->device, desc->queue);
    RB_VK_CHECK(vk->vkQueueSubmit2(queue->vk_queue, 1, &submit, VK_NULL_HANDLE));
    scratch_end(scratch);
}

internal void
rb_vk_submit_and_present(RB_Device device, RB_SubmitDesc *desc)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_VK_Procedures *vk = &backend->procedures;
    RB_VK_Swapchain *swapchain = &backend->swapchain;
    Assert(swapchain->image_acquired &&swapchain->acquiring_cmd && swapchain->present_context, "Presenting without an acquired swapchain image");
    Assert(desc->queue == RB_QueueKind_General, "Presenting submits go to general queue 0, not queue {}", fmt_uint(desc->queue));
    RB_VK_PresentContext *context = swapchain->present_context;
    VkQueue present_queue = backend->device.queues[RB_QueueKind_General].vk_queue;

    u32 count = desc->command_buffer_count;
    Assert(count > 0, "Presenting needs at least one command buffer");

#if DOT_ENABLED(DOT_DEBUG)
    b32 contains_swapchain = false;
    for(u32 i = 0; i < count; ++i){
        RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, desc->command_buffers[i]);
        contains_swapchain |= cmd == swapchain->acquiring_cmd;
    }
    Assert(contains_swapchain, "The presenting submission must include the command buffer passed to rb_cmd_list_swapchain_frame_acquire");
#endif

    Scratch scratch = scratch_begin(0,0);
    RB_VK_CommandListSubmitInfos cmd_list_infos = rb_vk_submit_infos_from_commands(scratch.arena, desc->command_buffers, count);

    u32 wait_count = desc->wait_count + 1;
    VkSemaphoreSubmitInfo *wait_infos = push_array(scratch.arena, VkSemaphoreSubmitInfo, wait_count);
    for(u32 i = 0; i < desc->wait_count; ++i){
        wait_infos[i] = rb_vk_semaphore_submit_info_from_timeline_point(desc->waits[i]);
    }
    wait_infos[desc->wait_count] = (VkSemaphoreSubmitInfo){
        .sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = context->image_acquired_semaphore,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
    };

    VkSemaphoreSubmitInfo signal_infos[] = {
        {
            .sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
            .semaphore = context->render_finished_semaphore,
            .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        },
        rb_vk_semaphore_submit_info_from_timeline_point(desc->completion),
        {
            .sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
            .semaphore = backend->presentation_retirement_semaphore,
            .value     = backend->presentation_retirement_value + 1,
            .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        },
    };
    backend->presentation_retirement_value += 1;

    {
        VkSubmitInfo2 submit = {0};
        submit.sType                    = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;

        submit.waitSemaphoreInfoCount   = wait_count;
        submit.pWaitSemaphoreInfos      = wait_infos;

        submit.commandBufferInfoCount   = cast(u32)cmd_list_infos.count;
        submit.pCommandBufferInfos      =          cmd_list_infos.data;

        submit.signalSemaphoreInfoCount = CountOfArray(signal_infos);
        submit.pSignalSemaphoreInfos    = signal_infos;

        RB_VK_CHECK(vk->vkQueueSubmit2(present_queue, 1, &submit, VK_NULL_HANDLE));

        RB_VK_CHECK(vk->vkResetFences(backend->device.vk_device, 1, &context->present_fence));
        VkSwapchainPresentFenceInfoKHR fence_info = {
            .sType          = VK_STRUCTURE_TYPE_SWAPCHAIN_PRESENT_FENCE_INFO_KHR,
            .swapchainCount = 1,
            .pFences        = &context->present_fence,
        };
        VkPresentInfoKHR presentInfo = {
	        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
	        .pNext = &fence_info,
	        .pSwapchains = &swapchain->swapchain,
	        .swapchainCount = 1,
	        .pWaitSemaphores = &context->render_finished_semaphore,
	        .waitSemaphoreCount = 1,
	        .pImageIndices = &swapchain->image_index,
	    };
	    VkResult present_result = vk->vkQueuePresentKHR(present_queue, &presentInfo);
	    context->is_present_pending  = true;
	    context->presented_swapchain = swapchain->swapchain;
	    if(present_result == VK_ERROR_OUT_OF_DATE_KHR || present_result == VK_SUBOPTIMAL_KHR){
	        swapchain->recreate_required = true;
	    }else{
	        RB_VK_CHECK(present_result);
	    }
	}
    swapchain->swapchain_images[swapchain->image_index].is_initialized = true;
    swapchain->acquiring_cmd->acquired_swapchain_image = false;
    swapchain->acquiring_cmd   = NULL;
    swapchain->present_context = NULL;
    swapchain->image_acquired  = false;
    backend->next_present_context = (backend->next_present_context + 1) % backend->present_context_count;
    scratch_end(scratch);
}

internal void
rb_vk_device_destroy(RB_Device device_h)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device_h);
    VkDevice device = backend->device.vk_device;
    RB_VK_Procedures *vk = &backend->procedures;

    vk->vkDeviceWaitIdle(device);
    rb_vk_present_contexts_wait(backend);
    for(u32 i = 0; i < RB_VK_SWAPCHAIN_IMAGE_MAX; ++i){
        Assert(backend->retired_swapchains[i].swapchain == VK_NULL_HANDLE, "Retired swapchain still alive after waiting for every present");
    }
    vk->vkDestroySemaphore(device, backend->presentation_retirement_semaphore, NULL);

    for(u32 i = 0; i < backend->present_context_count; ++i){
        RB_VK_PresentContext *context = &backend->present_contexts[i];
        vk->vkDestroyFence(device, context->present_fence, NULL);
        vk->vkDestroySemaphore(device, context->image_acquired_semaphore, NULL);
        vk->vkDestroySemaphore(device, context->render_finished_semaphore, NULL);
    }

    rb_vk_swapchain_images_destroy(backend);

    vk->vkDestroySwapchainKHR(device, backend->swapchain.swapchain, NULL);
    vk->vkDestroySurfaceKHR(backend->instance, backend->surface, NULL);
    if(!backend->device.has_descriptor_heap){
        rb_vk_descriptor_buffer_layout_destroy(backend);
    }
    vk->vkDestroyDevice(backend->device.vk_device, NULL);
    if(DOT_ENABLED(RB_VK_DEBUG_UTILS_ENABLE)){
        if(vk->vkDestroyDebugUtilsMessengerEXT){
            vk->vkDestroyDebugUtilsMessengerEXT(backend->instance, backend->debug_messenger, NULL);
        }
    }
    vk->vkDestroyInstance(backend->instance, NULL);
    os_library_close(backend->procedures.loader_library);

    arena_destroy(backend->swapchain_arena);
    arena_destroy(backend->permanent_arena);
}

internal SizeAlign
rb_vk_texture_size_align(RB_Device device, RB_TextureDesc *desc)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_VK_Procedures *vk = &backend->procedures;

    RB_VK_ImageCreateInfo image_create_info;
    rb_vk_image_create_info_from_texture_desc(backend, desc, &image_create_info);

    VkDeviceImageMemoryRequirements device_image_reqs = {0};
    device_image_reqs.sType       = VK_STRUCTURE_TYPE_DEVICE_IMAGE_MEMORY_REQUIREMENTS;
    device_image_reqs.pCreateInfo = &image_create_info.image_info;

    VkMemoryRequirements2 mem_reqs2 = {0};
    mem_reqs2.sType = VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2;
    vk->vkGetDeviceImageMemoryRequirements(backend->device.vk_device, &device_image_reqs, &mem_reqs2);

    SizeAlign size_align = {0};
    size_align.size  = cast(i64)mem_reqs2.memoryRequirements.size;
    size_align.align = cast(i64)mem_reqs2.memoryRequirements.alignment;
    return(size_align);
}


internal RB_VK_GpuMemoryProperties
rb_vk_gpu_memory_properties_from_memory_kind(RB_VK_BackendCtx *backend, RB_MemoryKind mem_kind)
{
    VkBufferUsageFlags superset_usage = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT
        | VK_BUFFER_USAGE_INDEX_BUFFER_BIT
        | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT
        | VK_BUFFER_USAGE_TRANSFER_SRC_BIT
        | VK_BUFFER_USAGE_TRANSFER_DST_BIT;

    RB_VK_GpuMemoryProperties props = {0};
    props.usage = superset_usage;
    switch(mem_kind){
    default: FatalError("Invalid gpu alloc memory kind {}", fmt_int(mem_kind));
    case RB_MemoryKind_GpuOnly:
        props.required  = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        props.forbidden = backend->device.is_integrated_gpu ? 0 : VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
    break;
    case RB_MemoryKind_CpuToGpu:
        props.required  = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT
            | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        props.preferred = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    break;
    case RB_MemoryKind_Staging:
        props.required  = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT
            | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        props.forbidden = backend->device.is_integrated_gpu ? 0 : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    break;
    case RB_MemoryKind_Readback:
        props.required  = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT
            | VK_MEMORY_PROPERTY_HOST_CACHED_BIT
            | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        props.forbidden = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    break;
    case RB_MemoryKind_TextureDescriptorHeap:
    case RB_MemoryKind_SamplerDescriptorHeap:
        props.required  = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT
            | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        props.preferred = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        if(backend->device.has_descriptor_heap){
            props.usage |= VK_BUFFER_USAGE_DESCRIPTOR_HEAP_BIT_EXT;
        }else if(mem_kind == RB_MemoryKind_TextureDescriptorHeap){
            props.usage |= VK_BUFFER_USAGE_RESOURCE_DESCRIPTOR_BUFFER_BIT_EXT;
        }else{
            props.usage |= VK_BUFFER_USAGE_SAMPLER_DESCRIPTOR_BUFFER_BIT_EXT;
        }
    break;
    };

    return(props);
}

internal u32
rb_vk_find_memory_type(RB_VK_BackendCtx *backend, u32 type_bits, RB_VK_GpuMemoryProperties properties, u64 size)
{
    RB_VK_Procedures *vk = &backend->procedures;
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {0};
    budget.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT;

    VkPhysicalDeviceMemoryProperties2 memory_properties2 = {0};
    memory_properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2;
    memory_properties2.pNext = backend->device.has_memory_budget ? &budget : NULL;
    vk->vkGetPhysicalDeviceMemoryProperties2(backend->device.vk_gpu, &memory_properties2);
    VkPhysicalDeviceMemoryProperties memory_properties = memory_properties2.memoryProperties;

    i64 best = -1;
    for(u32 i = 0; i < memory_properties.memoryTypeCount; ++i){
        b32 type_allowed = type_bits == 0 || (type_bits & (1u << i)) != 0;
        if(!type_allowed){
            continue;
        }
        VkMemoryPropertyFlags flags = memory_properties.memoryTypes[i].propertyFlags;

        if(DOT_BITS_ANY(flags, RB_VK_MEMORY_TYPE_ALWAYS_FORBIDDEN))
            continue;

        if(DOT_BITS_ANY(flags, properties.forbidden))
            continue;

        if(!DOT_BITS_MATCH(flags, properties.required))
            continue;

        if(properties.preferred && DOT_BITS_MATCH(flags, properties.preferred)){
            u32 heap_idx = memory_properties.memoryTypes[i].heapIndex;
            VkDeviceSize available = memory_properties.memoryHeaps[heap_idx].size;
            if(backend->device.has_memory_budget){
                VkDeviceSize used     = budget.heapUsage[heap_idx];
                VkDeviceSize capacity = budget.heapBudget[heap_idx];
                available = used < capacity ? capacity - used : 0;
            }
            if(available >= size){
                return cast(u32)i;
            }
            continue;
        }

        if(best < 0)
            best = cast(u32)i;
    }

    if(best < 0){
        return U32_MAX;
    }
    return(cast(u32)best);
}

internal i32
rb_vk_heap_range_compare(void *element, void *key)
{
    VkDeviceAddress base    = (cast(RB_VK_GpuHeapRange*) element)->base;
    VkDeviceAddress address = *cast(VkDeviceAddress*) key;
    return(base < address ? -1 : base > address ? 1 : 0);
}

internal void
rb_vk_heap_range_insert(RB_VK_GpuHeap *heap)
{
    RB_VK_BackendCtx  *backend = heap->backend;
    RB_VK_GpuHeapRange range   = { .base = heap->memory.gpu_base, .heap = heap };
    BINARY_SEARCH_INSERT(backend->heap_ranges, &backend->heap_range_count, RB_VK_GPU_HEAP_MAX, &range, &range.base, rb_vk_heap_range_compare);
}

internal void
rb_vk_heap_range_remove(RB_VK_GpuHeap *heap)
{
    RB_VK_BackendCtx *backend = heap->backend;
    i64 idx = BINARY_SEARCH_FIND(backend->heap_ranges, backend->heap_range_count, &heap->memory.gpu_base, rb_vk_heap_range_compare);
    b32 heap_registered = idx >= 0 && backend->heap_ranges[idx].heap == heap;
    if(!heap_registered){ return; }
    REMOVE_SWAP(backend->heap_ranges, &backend->heap_range_count, idx);
}

// (jd) The API only ever hands us a raw RB_GpuAddress, so the legacy commands recover the
// owning heap here: the offset is just the distance from that heap's base.
internal VkBuffer
rb_vk_buffer_from_gpu_address(RB_VK_BackendCtx *backend, RB_GpuAddress address, VkDeviceSize *out_offset)
{
    i64 idx = BINARY_SEARCH_LAST_LE(backend->heap_ranges, backend->heap_range_count, &address, rb_vk_heap_range_compare);
    if(idx >= 0){
        RB_VK_GpuHeap *heap = backend->heap_ranges[idx].heap;
        b32 address_in_heap = address < heap->memory.gpu_base + cast(u64)heap->size;
        if(address_in_heap){
            *out_offset = address - heap->memory.gpu_base;
            return(heap->memory.vk_buffer);
        }
    }
    FatalError("GPU address 0x{x} doesn't belong to any live heap", fmt_uint(address));
}

internal RB_GpuHeap
rb_vk_gpu_heap_create(RB_Device device, RB_MemoryKind kind, i64 bytes)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_VK_Procedures *vk = &backend->procedures;
    VkDevice vk_device = backend->device.vk_device;
    RB_VK_GpuMemoryProperties props = rb_vk_gpu_memory_properties_from_memory_kind(backend, kind);
    b32 is_descriptor_heap = (kind == RB_MemoryKind_TextureDescriptorHeap) || (kind == RB_MemoryKind_SamplerDescriptorHeap);
    b32 host_visible       = (kind == RB_MemoryKind_CpuToGpu) || (kind == RB_MemoryKind_Staging) || (kind == RB_MemoryKind_Readback) || is_descriptor_heap;

    RB_VK_GpuHeap *vk_gpu_heap = SLL_STACK_POP_Z(backend->head);
    if(!vk_gpu_heap){
        vk_gpu_heap = push_struct_no_zero(backend->permanent_arena, RB_VK_GpuHeap);
    }
    vk_gpu_heap->backend        = backend;
    vk_gpu_heap->memory_kind    = kind;
    vk_gpu_heap->size    = bytes;

    b32 is_descriptor_buffer = is_descriptor_heap && !backend->device.has_descriptor_heap;
    u64 buffer_size = bytes ? cast(u64)bytes : 1;
    u64 base_alignment = RB_GPU_HEAP_ALIGN;
    if(is_descriptor_buffer){
        u64 offset_alignment = backend->bindless_info.descriptor_buffer_layout.properties.descriptorBufferOffsetAlignment;
        i64 binding_offset   = rb_vk_descriptor_buffer_binding_offset(backend, kind);
        base_alignment = DOT_MAX(offset_alignment, RB_GPU_HEAP_ALIGN);
        buffer_size   += cast(u64)binding_offset;
    }else if(is_descriptor_heap){
        RB_VK_DescriptorHeapLayout layout = rb_vk_descriptor_heap_layout(backend, kind);
        base_alignment = DOT_MAX(layout.heap_alignment, RB_GPU_HEAP_ALIGN);
        buffer_size    = AlignPow2(buffer_size, layout.reserved_alignment) + layout.reserved_size;
    }
    buffer_size += base_alignment - 1;

    VkBufferCreateInfo buffer_create_info = {0};
    buffer_create_info.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    buffer_create_info.size        = buffer_size;
    buffer_create_info.usage       = props.usage;
    buffer_create_info.sharingMode           = rb_vk_sharing_mode(&backend->device);
    buffer_create_info.queueFamilyIndexCount = backend->device.used_queue_family_count;
    buffer_create_info.pQueueFamilyIndices   = backend->device.used_queue_family_indices;

    RB_VK_CHECK(vk->vkCreateBuffer(vk_device, &buffer_create_info, NULL, &vk_gpu_heap->memory.vk_buffer));

    VkBufferMemoryRequirementsInfo2 buffer_reqs_info = {0};
    buffer_reqs_info.sType  = VK_STRUCTURE_TYPE_BUFFER_MEMORY_REQUIREMENTS_INFO_2;
    buffer_reqs_info.buffer = vk_gpu_heap->memory.vk_buffer;

    VkMemoryRequirements2 mem_reqs2 = {0};
    mem_reqs2.sType = VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2;

    vk->vkGetBufferMemoryRequirements2(vk_device, &buffer_reqs_info, &mem_reqs2);

    u32 memory_type_idx = rb_vk_find_memory_type(backend, mem_reqs2.memoryRequirements.memoryTypeBits, props, mem_reqs2.memoryRequirements.size);
    if(memory_type_idx == U32_MAX){
        FatalError("No suitable memory type for gpu alloc kind {}", fmt_int(kind));
    }

    VkMemoryAllocateFlagsInfo alloc_flags_info = {0};
    alloc_flags_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO;
    alloc_flags_info.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;

    VkMemoryAllocateInfo alloc_info = {0};
    alloc_info.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    alloc_info.pNext           = &alloc_flags_info;
    alloc_info.memoryTypeIndex = memory_type_idx;
    alloc_info.allocationSize  = mem_reqs2.memoryRequirements.size;

    RB_VK_CHECK(vk->vkAllocateMemory(vk_device, &alloc_info, NULL, &vk_gpu_heap->memory.vk_memory));
    RB_VK_CHECK(vk->vkBindBufferMemory(vk_device, vk_gpu_heap->memory.vk_buffer, vk_gpu_heap->memory.vk_memory, 0));

    VkBufferDeviceAddressInfo bda_info = {0};
    bda_info.sType  = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
    bda_info.buffer = vk_gpu_heap->memory.vk_buffer;
    VkDeviceAddress buffer_address = vk->vkGetBufferDeviceAddress(vk_device, &bda_info);
    vk_gpu_heap->memory.gpu_base = AlignPow2(buffer_address, base_alignment);

    rb_vk_heap_range_insert(vk_gpu_heap);

    if(host_visible){
        RB_VK_CHECK(vk->vkMapMemory(vk_device, vk_gpu_heap->memory.vk_memory, 0, VK_WHOLE_SIZE, 0, &vk_gpu_heap->memory.cpu_base));
        vk_gpu_heap->memory.cpu_base = cast(u8*) vk_gpu_heap->memory.cpu_base + (vk_gpu_heap->memory.gpu_base - buffer_address);
        b32 is_cpu_base_aligned = (cast(u64)vk_gpu_heap->memory.cpu_base & (RB_GPU_HEAP_ALIGN - 1)) == 0;
        Assert(is_cpu_base_aligned, "Mapped GPU heap base isn't {}-byte aligned once its GPU address is", fmt_uint(RB_GPU_HEAP_ALIGN));
    }

    if(is_descriptor_buffer){
        rb_vk_descriptor_buffer_objects_create(vk_gpu_heap);
    }

    RB_GpuHeap ret = RB_HANDLE_PACK(RB_GpuHeap, RB_BackendKind_Vk, vk_gpu_heap);
    return(ret);
}

internal RB_GpuAddress
rb_vk_gpu_heap_address(RB_GpuHeap heap)
{
    RB_VK_GpuHeap *vk_gpu_heap = RB_HANDLE_UNPACK(RB_VK_GpuHeap*, heap);
    return(vk_gpu_heap->memory.gpu_base);
}

internal void*
rb_vk_gpu_heap_cpu_address(RB_GpuHeap heap)
{
    RB_VK_GpuHeap *vk_gpu_heap = RB_HANDLE_UNPACK(RB_VK_GpuHeap*, heap);
    Assert(vk_gpu_heap->memory.cpu_base, "Heap isn't host-visible (only CpuToGpu heaps have a CPU address)");
    return(vk_gpu_heap->memory.cpu_base);
}

internal void
rb_vk_gpu_heap_write(RB_GpuHeap heap, i64 offset, void *data, i64 size)
{
    RB_VK_GpuHeap *vk_gpu_heap = RB_HANDLE_UNPACK(RB_VK_GpuHeap*, heap);
    Assert(vk_gpu_heap->memory.cpu_base, "Heap isn't host-visible (only CpuToGpu heaps can be written)");
    b32 is_in_heap = offset >= 0 && size >= 0 && offset + size <= vk_gpu_heap->size;
    Assert(is_in_heap, "Heap write [{}, +{}) outside the heap's {} bytes", fmt_int(offset), fmt_int(size), fmt_int(vk_gpu_heap->size));
    MemoryCopy(cast(u8*)vk_gpu_heap->memory.cpu_base + offset, data, cast(u64)size);
}

internal b32
rb_vk_image_create_info_supported(RB_VK_BackendCtx *backend, VkImageCreateInfo *info)
{
    RB_VK_Procedures *vk = &backend->procedures;
    VkPhysicalDeviceImageFormatInfo2 format_info = {0};
    format_info.sType  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2;
    format_info.format = info->format;
    format_info.type   = info->imageType;
    format_info.tiling = info->tiling;
    format_info.usage  = info->usage;
    format_info.flags  = info->flags;

    VkImageFormatProperties2 format_props = {0};
    format_props.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2;

    if(vk->vkGetPhysicalDeviceImageFormatProperties2(backend->device.vk_gpu, &format_info, &format_props) != VK_SUCCESS){
        return(false);
    }

    VkImageFormatProperties *limits = &format_props.imageFormatProperties;
    return(info->extent.width  <= limits->maxExtent.width
        && info->extent.height <= limits->maxExtent.height
        && info->extent.depth  <= limits->maxExtent.depth
        && info->mipLevels     <= limits->maxMipLevels
        && info->arrayLayers   <= limits->maxArrayLayers);
}

internal void
rb_vk_texture_memory_select(RB_VK_BackendCtx *backend)
{
    // (jd) TODO: Add more probe tyeps as we go based on needs
    const VkImageCreateInfo probes[] = {
        {
            .sType       = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType   = VK_IMAGE_TYPE_2D,
            .format      = VK_FORMAT_R8G8B8A8_UNORM,
            .extent      = {1024, 1024, 1},
            .mipLevels   = 1,
            .arrayLayers = 1,
            .samples     = VK_SAMPLE_COUNT_1_BIT,
            .tiling      = VK_IMAGE_TILING_OPTIMAL,
            .usage       = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT
                         | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT
                         | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT
        },
        {
            .sType       = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType   = VK_IMAGE_TYPE_2D,
            .format      = VK_FORMAT_D32_SFLOAT_S8_UINT,
            .extent      = {1024, 1024, 1},
            .mipLevels   = 1,
            .arrayLayers = 1,
            .samples     = VK_SAMPLE_COUNT_1_BIT,
            .tiling      = VK_IMAGE_TILING_OPTIMAL,
            .usage       = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT
        },
        {
            .sType       = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType   = VK_IMAGE_TYPE_2D,
            .format      = backend->depth_format,
            .extent      = {1024, 1024, 1},
            .mipLevels   = 1,
            .arrayLayers = 1,
            .samples     = VK_SAMPLE_COUNT_1_BIT,
            .tiling      = VK_IMAGE_TILING_OPTIMAL,
            .usage       = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT
        },
        {
            .sType       = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType   = VK_IMAGE_TYPE_2D,
            .format      = backend->output_color_format,
            .extent      = {1024, 1024, 1},
            .mipLevels   = 1,
            .arrayLayers = 1,
            .samples     = VK_SAMPLE_COUNT_1_BIT,
            .tiling      = VK_IMAGE_TILING_OPTIMAL,
            .usage       = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT
                         | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT
        },
    };

    RB_VK_Procedures *vk = &backend->procedures;
    u32 type_bits = U32_MAX;
    u64 align     = 16;
    for(u64 i = 0; i < CountOfArray(probes); ++i){
        VkImageCreateInfo info = probes[i];
        if(!rb_vk_image_create_info_supported(backend, &info)){ continue; }

        VkDeviceImageMemoryRequirements device_image_reqs = {0};
        device_image_reqs.sType       = VK_STRUCTURE_TYPE_DEVICE_IMAGE_MEMORY_REQUIREMENTS;
        device_image_reqs.pCreateInfo = &info;

        VkMemoryRequirements2 mem_reqs2 = {0};
        mem_reqs2.sType = VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2;
        vk->vkGetDeviceImageMemoryRequirements(backend->device.vk_device, &device_image_reqs, &mem_reqs2);

        type_bits &= mem_reqs2.memoryRequirements.memoryTypeBits;
        align      = DOT_MAX(align, mem_reqs2.memoryRequirements.alignment);
    }

    if(type_bits == 0){
        FatalError("No single memory type accepts every texture format - color and depth/stencil images cannot share one texture heap on this GPU");
    }

    RB_VK_GpuMemoryProperties props = rb_vk_gpu_memory_properties_from_memory_kind(backend, RB_MemoryKind_GpuOnly);
    u32 memory_type_idx = rb_vk_find_memory_type(backend, type_bits, props, 0);
    if(memory_type_idx == U32_MAX){
        FatalError("No device-local memory type among those every texture format accepts");
    }

    backend->device.texture_memory_type    = memory_type_idx;
    backend->device.texture_heap_alignment = align;
}

internal RB_TextureHeap
rb_vk_texture_heap_create(RB_Device device, i64 bytes)
{
    RB_VK_BackendCtx *backend = RB_HANDLE_UNPACK(RB_VK_BackendCtx*, device);
    RB_VK_Procedures *vk = &backend->procedures;
    Assert(backend->device.texture_memory_type != 0 || backend->device.texture_heap_alignment != 0, "Tried to alloc before texture_memory_select ran!");
    RB_VK_TextureHeap *heap = SLL_STACK_POP_Z(backend->texture_heap_free);
    if(!heap){
        heap = push_struct(backend->permanent_arena, RB_VK_TextureHeap);
    }
    heap->backend = backend;

    VkMemoryAllocateInfo alloc_info = {0};
    alloc_info.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    alloc_info.memoryTypeIndex = backend->device.texture_memory_type;
    alloc_info.allocationSize  = cast(u64)bytes;
    RB_VK_CHECK(vk->vkAllocateMemory(backend->device.vk_device, &alloc_info, NULL, &heap->vk_memory));

    RB_TextureHeap h = RB_HANDLE_PACK(RB_TextureHeap, RB_BackendKind_Vk, heap);
    return(h);
}

internal void
rb_vk_texture_heap_destroy(RB_TextureHeap heap_h)
{
    if(!RB_HANDLE_VALID(heap_h)){ return; }
    RB_VK_TextureHeap *heap    = RB_HANDLE_UNPACK(RB_VK_TextureHeap*, heap_h);
    RB_VK_BackendCtx  *backend = heap->backend;
    RB_VK_Procedures  *vk      = &backend->procedures;
    vk->vkFreeMemory(backend->device.vk_device, heap->vk_memory, NULL);
    SLL_STACK_PUSH(backend->texture_heap_free, heap);
}

internal void
rb_vk_cmd_list_copy_memory(RB_CommandList cmd_list_h, RB_GpuRange src, RB_GpuRange dst)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList *, cmd_list_h);
    Assert(src.size <= dst.size, "copy_memory destination ({}) smaller than source ({})", fmt_mem_size(cast(u64)dst.size), fmt_mem_size(cast(u64)src.size));

    RB_VK_BackendCtx *backend = cmd->allocator->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    if(!backend->device.has_device_address_commands){
        VkDeviceSize src_offset = 0;
        VkDeviceSize dst_offset = 0;
        VkBuffer src_buffer = rb_vk_buffer_from_gpu_address(backend, src.gpu, &src_offset);
        VkBuffer dst_buffer = rb_vk_buffer_from_gpu_address(backend, dst.gpu, &dst_offset);

        VkBufferCopy2 buffer_region = {0};
        buffer_region.sType     = VK_STRUCTURE_TYPE_BUFFER_COPY_2;
        buffer_region.srcOffset = src_offset;
        buffer_region.dstOffset = dst_offset;
        buffer_region.size      = cast(u64)src.size;

        VkCopyBufferInfo2 buffer_copy_info = {0};
        buffer_copy_info.sType       = VK_STRUCTURE_TYPE_COPY_BUFFER_INFO_2;
        buffer_copy_info.srcBuffer   = src_buffer;
        buffer_copy_info.dstBuffer   = dst_buffer;
        buffer_copy_info.regionCount = 1;
        buffer_copy_info.pRegions    = &buffer_region;
        vk->vkCmdCopyBuffer2(cmd->vk_cmd, &buffer_copy_info);
        return;
    }

    VkDeviceMemoryCopyKHR region = {0};
    region.sType            = VK_STRUCTURE_TYPE_DEVICE_MEMORY_COPY_KHR;
    region.srcRange.address = src.gpu;
    region.srcRange.size    = cast(u64)src.size;
    region.srcFlags         = VK_ADDRESS_COMMAND_FULLY_BOUND_BIT_KHR;
    region.dstRange.address = dst.gpu;
    region.dstRange.size    = cast(u64)src.size;
    region.dstFlags         = VK_ADDRESS_COMMAND_FULLY_BOUND_BIT_KHR;

    VkCopyDeviceMemoryInfoKHR copy_info = {0};
    copy_info.sType       = VK_STRUCTURE_TYPE_COPY_DEVICE_MEMORY_INFO_KHR;
    copy_info.regionCount = 1;
    copy_info.pRegions    = &region;
    vk->vkCmdCopyMemoryKHR(cmd->vk_cmd, &copy_info);
}

internal VkDeviceMemoryImageCopyKHR
rb_vk_texture_copy_region(RB_VK_Texture *texture, RB_GpuRange memory, RB_TextureCopyDesc copy)
{
    u32 mip_w = DOT_MAX(1u, texture->vk_extent3d.width  >> copy.mip_level);
    u32 mip_h = DOT_MAX(1u, texture->vk_extent3d.height >> copy.mip_level);
    u32 mip_d = DOT_MAX(1u, texture->vk_extent3d.depth  >> copy.mip_level);

    VkDeviceMemoryImageCopyKHR region = {
        .sType                           = VK_STRUCTURE_TYPE_DEVICE_MEMORY_IMAGE_COPY_KHR,
        .addressRange.address            = memory.gpu,
        .addressRange.size               = cast(u64)memory.size,
        .addressFlags                    = VK_ADDRESS_COMMAND_FULLY_BOUND_BIT_KHR,
        .imageSubresource.aspectMask     = texture->vk_aspect,
        .imageSubresource.mipLevel       = copy.mip_level,
        .imageSubresource.baseArrayLayer = copy.slice,
        .imageSubresource.layerCount     = 1,
        .imageOffset = {copy.offset.x, copy.offset.y, copy.offset.z},
        .imageExtent = {
            copy.extent.x ? cast(u32)copy.extent.x : mip_w,
            copy.extent.y ? cast(u32)copy.extent.y : mip_h,
            copy.extent.z ? cast(u32)copy.extent.z : mip_d,
        },
    };
    return(region);
}

// (jd) Same region, expressed for the classic buffer <-> image copies.
internal VkBufferImageCopy2
rb_vk_texture_buffer_copy_region(VkDeviceMemoryImageCopyKHR *region, VkDeviceSize buffer_offset)
{
    VkBufferImageCopy2 buffer_region = {0};
    buffer_region.sType            = VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2;
    buffer_region.bufferOffset     = buffer_offset;
    buffer_region.imageSubresource = region->imageSubresource;
    buffer_region.imageOffset      = region->imageOffset;
    buffer_region.imageExtent      = region->imageExtent;
    return(buffer_region);
}

internal void
rb_vk_cmd_list_copy_memory_to_texture(RB_CommandList cmd_list_h, RB_GpuRange src, RB_Texture dst, RB_TextureCopyDesc copy)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Texture *texture = RB_HANDLE_UNPACK(RB_VK_Texture*, dst);

    VkDeviceMemoryImageCopyKHR region = rb_vk_texture_copy_region(texture, src, copy);
    region.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

    RB_VK_BackendCtx *backend = cmd->allocator->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    if(!backend->device.has_device_address_commands){
        VkDeviceSize offset = 0;
        VkBuffer vk_buffer = rb_vk_buffer_from_gpu_address(backend, src.gpu, &offset);
        VkBufferImageCopy2 buffer_region = rb_vk_texture_buffer_copy_region(&region, offset);

        VkCopyBufferToImageInfo2 buffer_copy_info = {0};
        buffer_copy_info.sType          = VK_STRUCTURE_TYPE_COPY_BUFFER_TO_IMAGE_INFO_2;
        buffer_copy_info.srcBuffer      = vk_buffer;
        buffer_copy_info.dstImage       = texture->vk_image;
        buffer_copy_info.dstImageLayout = VK_IMAGE_LAYOUT_GENERAL;
        buffer_copy_info.regionCount    = 1;
        buffer_copy_info.pRegions       = &buffer_region;
        vk->vkCmdCopyBufferToImage2(cmd->vk_cmd, &buffer_copy_info);
        return;
    }

    VkCopyDeviceMemoryImageInfoKHR copy_info = {0};
    copy_info.sType       = VK_STRUCTURE_TYPE_COPY_DEVICE_MEMORY_IMAGE_INFO_KHR;
    copy_info.image       = texture->vk_image;
    copy_info.regionCount = 1;
    copy_info.pRegions    = &region;
    vk->vkCmdCopyMemoryToImageKHR(cmd->vk_cmd, &copy_info);
}

internal void
rb_vk_cmd_list_copy_texture_to_memory(RB_CommandList cmd_list_h, RB_Texture src, RB_GpuRange dst, RB_TextureCopyDesc copy)
{
    RB_VK_CommandList *cmd = RB_HANDLE_UNPACK(RB_VK_CommandList*, cmd_list_h);
    RB_VK_Texture *texture = RB_HANDLE_UNPACK(RB_VK_Texture*, src);

    VkDeviceMemoryImageCopyKHR region = rb_vk_texture_copy_region(texture, dst, copy);
    region.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

    RB_VK_BackendCtx *backend = cmd->allocator->backend;
    RB_VK_Procedures *vk = &backend->procedures;
    if(!backend->device.has_device_address_commands){
        VkDeviceSize offset = 0;
        VkBuffer vk_buffer = rb_vk_buffer_from_gpu_address(backend, dst.gpu, &offset);
        VkBufferImageCopy2 buffer_region = rb_vk_texture_buffer_copy_region(&region, offset);

        VkCopyImageToBufferInfo2 buffer_copy_info = {0};
        buffer_copy_info.sType          = VK_STRUCTURE_TYPE_COPY_IMAGE_TO_BUFFER_INFO_2;
        buffer_copy_info.srcImage       = texture->vk_image;
        buffer_copy_info.srcImageLayout = VK_IMAGE_LAYOUT_GENERAL;
        buffer_copy_info.dstBuffer      = vk_buffer;
        buffer_copy_info.regionCount    = 1;
        buffer_copy_info.pRegions       = &buffer_region;
        vk->vkCmdCopyImageToBuffer2(cmd->vk_cmd, &buffer_copy_info);
        return;
    }

    VkCopyDeviceMemoryImageInfoKHR copy_info = {0};
    copy_info.sType       = VK_STRUCTURE_TYPE_COPY_DEVICE_MEMORY_IMAGE_INFO_KHR;
    copy_info.image       = texture->vk_image;
    copy_info.regionCount = 1;
    copy_info.pRegions    = &region;
    vk->vkCmdCopyImageToMemoryKHR(cmd->vk_cmd, &copy_info);
}

internal void
rb_vk_gpu_heap_destroy(RB_GpuHeap heap)
{
    if(!RB_HANDLE_VALID(heap)){return;}
    RB_VK_GpuHeap    *vk_gpu_heap = RB_HANDLE_UNPACK(RB_VK_GpuHeap*, heap);
    RB_VK_BackendCtx *backend     = vk_gpu_heap->backend;
    RB_VK_Procedures *vk          = &backend->procedures;

    rb_vk_descriptor_buffer_objects_destroy(vk_gpu_heap);
    rb_vk_heap_range_remove(vk_gpu_heap);

    if(vk_gpu_heap->memory.vk_buffer != VK_NULL_HANDLE){
        vk->vkDestroyBuffer(backend->device.vk_device, vk_gpu_heap->memory.vk_buffer, NULL);
    }
    vk->vkFreeMemory(backend->device.vk_device, vk_gpu_heap->memory.vk_memory, NULL); // (jd) implicitly unmaps

    SLL_STACK_PUSH(backend->head, vk_gpu_heap);
}
