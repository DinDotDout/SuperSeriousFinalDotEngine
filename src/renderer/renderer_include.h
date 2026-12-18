#ifndef RENDERER_INCLUDE_H
#define RENDERER_INCLUDE_H

#include "base/base_include.h"

// (jd) TODO: Should eventually move defining those flags to nob.c build config
// #define RB_BACKEND_KIND RB_BACKEND_KIND_VK
#define RENDER_BACKEND_UTILITY_INCLUDE
#include "render_backend/render_backend_incl.h"
#include "shaders/shader_shared.h"
#include "shader.h"
#include "renderer.h"
#include "shaders/bc7_encode_shared.h"
#include "shaders/bc5_encode_shared.h"
#include "shaders/mip_downsample_shared.h"
#include "modules/shaders/sun_shared.h"
#include "render_graph.h"
#include "passes.h"
#include "modules/shaders/model_shared.h"
#include "modules/shaders/clouds_shared.h"
#include "modules/shaders/tonemap_shared.h"
#include "modules/shadow.h"
#include "modules/opaque.h"
#include "modules/clouds.h"
#include "modules/tonemap.h"

#endif // !RENDERER_INCLUDE_H
