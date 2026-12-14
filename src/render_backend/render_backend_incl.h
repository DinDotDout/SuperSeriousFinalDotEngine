#ifndef RENDER_BACKEND_INCL_H
#define RENDER_BACKEND_INCL_H

#define RB_BACKEND_KIND_AUTO 0
#define RB_BACKEND_KIND_VK   1
#define RB_BACKEND_KIND_DX12 2

#if !defined(RB_BACKEND_KIND)
#   define RB_BACKEND_KIND RB_BACKEND_KIND_AUTO
#endif

#if RB_BACKEND_KIND == RB_BACKEND_KIND_DX12 && !DOT_ENABLED(DOT_OS_WINDOWS)
#   error "DX12 backend is only available on Windows"
#endif

#if RB_BACKEND_KIND == RB_BACKEND_KIND_AUTO
#   define RB_BACKEND_NULL 1
#   define RB_BACKEND_VK   1
#   if !DOT_ENABLED(DOT_OS_WINDOWS)
// #       define RB_BACKEND_DX12 1
#   endif
#elif RB_BACKEND_KIND == RB_BACKEND_KIND_VK
#   define RB_BACKEND_VK   1
#elif RB_BACKEND_KIND == RB_BACKEND_KIND_DX12
#   define RB_BACKEND_DX12 1
#else
#   error "Unknown RB_BACKEND_KIND"
#endif

#include "base/base_include.h"

// .h
#include "render_backend.h"

#if DOT_ENABLED(RB_BACKEND_NULL)
#   include "render_backend_null.h"
#endif

#if DOT_ENABLED(RB_BACKEND_VK)
#   include "vulkan/render_backend_vk.h"
#endif

#if DOT_ENABLED(RB_BACKEND_DX12)
#   include "dx12/render_backend_dx12.h"
#endif

#if DOT_ENABLED(RENDER_BACKEND_UTILITY_INCLUDE)
#   include "render_backend_utility.h"
#endif

#endif // !RENDER_BACKEND_INCL_H
