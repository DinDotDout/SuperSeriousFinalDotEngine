#ifndef THIRD_PARTY_H
#define THIRD_PARTY_H

#if DOT_THIRD_PARTY_EXPORT
#   if defined(_WIN32)
#       define DOT_THIRD_PARTY_API __declspec(dllexport)
#   else
#       define DOT_THIRD_PARTY_API __attribute__((visibility("default")))
#   endif
#elif DOT_THIRD_PARTY_IMPORT
#   if defined(_WIN32)
#       define DOT_THIRD_PARTY_API __declspec(dllimport)
#   endif
#endif

#define RGFW_NO_INCLUDE_VULKAN
#if defined(DOT_THIRD_PARTY_API)
#   define RGFWDEF DOT_THIRD_PARTY_API
#else
#   define RGFWDEF
#endif
#include "third_party/RGFW/RGFW.h"

#define NK_INCLUDE_FONT_BAKING  // STB_TRUETYPE_IMPLEMENTATION, STB_RECT_PACK_IMPLEMENTATION
#if defined(DOT_THIRD_PARTY_API)
#   define NK_API DOT_THIRD_PARTY_API
#endif
#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_DEFAULT_FONT
#define NK_INCLUDE_DEFAULT_ALLOCATOR // TODO: We want to eventually use our own allocator
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_MAX_FLOAT_PRECISION 9
#include "third_party/Nuklear/nuklear.h"

#if defined(DOT_THIRD_PARTY_API)
#   define CGLTF_API DOT_THIRD_PARTY_API
#   define STBIDEF   DOT_THIRD_PARTY_API
#endif
#include "third_party/cgltf/cgltf.h"
#include "third_party/stb/stb_image.h"

#endif // !THIRD_PARTY_H
