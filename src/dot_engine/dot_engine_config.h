#ifndef APPLICATION_CONFIG_H
#define APPLICATION_CONFIG_H

#define DOT_ENGINE_VERSION DOT_MAKE_VERSION(0,0,0)

/// Base (base/base_config.h)
#define DOT_APP_MAIN                        1
#define DOT_WORKING_DIRECTORY_PROJECT_ROOT  1
#define DOT_CRASH_HANDLERS                  1
#define DOT_HOT_RELOAD_MODULE_NAME          "dot_engine"
#define THREAD_CTX_TEMP_ARENA_SIZE          DOT_MB(128)

/// Engine
#define DOT_ENGINE_ASSET_PATH  "assets/"
#define DOT_ENGINE_CACHE_PATH  "cache/"
#define DOT_ENGINE_CONFIG_PATH "engine.cfg"
#define DOT_GAME_PATH          "src/game/"
#define DOT_GAME_SHADER_PATH   DOT_GAME_PATH"shaders/"

#define ShaderPathEngine(name) str8_lit(RN_SHADER_PATH name)
#define ShaderPathModule(name) str8_lit(RN_MODULE_SHADER_PATH name)
#define ShaderPathGame(name)   str8_lit(DOT_GAME_SHADER_PATH name)

#define DOT_MAKE_VERSION(major, minor, patch) ((((u32)(major)) << 22U) | (((u32)(minor)) << 12U) | ((u32)(patch)))

#endif // !APPLICATION_CONFIG_H
