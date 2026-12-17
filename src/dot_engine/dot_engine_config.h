#ifndef APPLICATION_CONFIG_H
#define APPLICATION_CONFIG_H

#define DOT_ENGINE_ASSET_PATH  "assets/"
#define DOT_ENGINE_CACHE_PATH  "cache/"
#define DOT_ENGINE_CONFIG_PATH "engine.cfg"
#define DOT_GAME_PATH          "src/game/"
#define DOT_GAME_SHADER_PATH   DOT_GAME_PATH"shaders/"

#define ShaderPathEngine(name) str8_lit(RN_SHADER_PATH name)
#define ShaderPathModule(name) str8_lit(RN_MODULE_SHADER_PATH name)
#define ShaderPathGame(name)   str8_lit(DOT_GAME_SHADER_PATH name)

#define DOT_MAKE_VERSION(major, minor, patch) ((((u32)(major)) << 22U) | (((u32)(minor)) << 12U) | ((u32)(patch)))
enum { DOT_ENGINE_VERSION = DOT_MAKE_VERSION(0,0,0) };

#endif // !APPLICATION_CONFIG_H
