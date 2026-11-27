#include "render_backend.c"
#if DOT_ENABLED(RB_BACKEND_VK)
#   include "vulkan/render_backend_vk.c"
#endif
#if DOT_ENABLED(RENDER_BACKEND_UTILITY_INCLUDE)
#   include "render_backend_utility.c"
#endif
