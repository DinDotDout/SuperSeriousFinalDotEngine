#define NOB_IMPLEMENTATION
#define NOB_NO_ECHO
#include "../src/third_party/nob.h/nob.h"

Nob_Log_Level nob_minimal_log_level = NOB_INFO;

#include "nob_ext.c"

#define OUTPUT_FOLDER           "build/"
#define OBJ_FOLDER              "build/obj/"

#define WAYLAND_GEN_FOLDER      "src/gen-wayland/"
#define WAYLAND_XML_FOLDER      "src/third_party/RGFW/wayland/"

#define TRACY_FOLDER            "src/third_party/tracy/"
#define TRACY_VIEWER_FOLDER     TRACY_FOLDER "viewer/"
#if defined(_WIN32)
#   define TRACY_VIEWER_ZIP     "windows-0.14.1.zip"
#   define TRACY_VIEWER_EXE     "tracy-profiler.exe"
#else
#   define TRACY_VIEWER_ZIP     "linux-0.14.1.zip"
#   define TRACY_VIEWER_EXE     "tracy-profiler-x86_64.AppImage"
#endif

static Target g_target;
static b32    g_unity_build;
static b32    g_no_assets;
static b32    g_profile;
static b32    g_build_cpp_deps;
static b32    g_gen_wayland;
static b32    g_hot_reload;
static b32    g_engine_module_only;

static const FlagEntry g_flag_table[] = {
    { "-log_error",      "Log None",                                      .writes = { {&nob_minimal_log_level, NOB_ERROR} } },
    { "-log_warn",       "Log Warn",                                      .writes = { {&nob_minimal_log_level, NOB_WARNING} } },
    { "-windows",        "Build for Windows",                             .writes = { {&g_target.os, OsKind_Windows} } },

    { "-clang",          "Use Clang compiler",                            .writes = { {&g_target.compiler, CompilerKind_Clang} } },
    { "-cl",             "Use MSVC compiler",                             .writes = { {&g_target.compiler, CompilerKind_Msvc} } },

    { "-debug",          "Debug build with sanitizers",                   .writes = { {&g_target.opt, OptimizationLevelKind_Debug} } },
    { "-release",        "Release build with debug info",                 .writes = { {&g_target.opt, OptimizationLevelKind_Release} } },
    { "-final",          "Optimized final build",                         .writes = { {&g_target.opt, OptimizationLevelKind_Final} } },

    { "-asan",           "Use asan",                                      .writes = { {&g_target.asan, true} } },
    { "-unity",          "Build third party in the same TU",              .writes = { {&g_unity_build, true} } },
    { "-no_assets",      "Skip downloading assets",                       .writes = { {&g_no_assets, true} } },
    { "-analyze",        "MSVC static analysis (/analyze)",               .writes = { {&g_target.analyze, true} } },
    { "-profile",        "Link the vendored Tracy client",                .writes = { {&g_profile, true} } },
    { "-build_cpp_deps", "Rebuild the vendored C++ libraries, then exit", .writes = { {&g_build_cpp_deps, true} } },
    { "-gen_wayland",    "Regenerate the Wayland protocol code, then exit", .writes = { {&g_gen_wayland, true} } },
    { "-hot_reload",     "Build the engine and game as a reloadable module behind a host exe (not with -final)", .writes = { {&g_hot_reload, true} } },
    { "-engine_module_only",    "With -hot_reload: rebuild only the engine module",  .writes = { {&g_engine_module_only, true} } },
};

static const Download downloads[] = {
    { .url = "https://github.com/KhronosGroup/glTF-Sample-Assets", .rev = "edc7c9e67c639d230715049ee31f9a96a6babbbe", .dir = "assets" },
};

static const Download tracy_source = {
    .url = "https://github.com/wolfpld/tracy", .rev = "30997d5ca6bb632cc10807a1da8a6d3de0aeeb3c", .dir = "src/third_party/tracy",
};

static const Download tracy_viewer = {
    .url = "https://github.com/wolfpld/tracy/releases/download/v0.14.1/" TRACY_VIEWER_ZIP, .dir = "src/third_party/tracy/viewer",
};

static const Prebuilt tracy = {
    .name            = "Tracy client 0.14.1",
    .lib             = "TracyClient",
    .dirs            = {
        [OsKind_Linux]   = TRACY_FOLDER "linux-x86_64/",
        [OsKind_Windows] = TRACY_FOLDER "windows-x86_64/",
    },
    .includes        = {{TRACY_FOLDER "tracy/public"}},
    .defines         = {{"TRACY_ENABLE"}},
    .os              = {
        [OsKind_Windows] = { .defines = {{"TRACY_IMPORTS"}} },
    },
    .missing_hint    = "Build it once with ./scripts/nob -build_cpp_deps (add -windows -clang for the Windows build). "
                       "This needs a C++ compiler; commit the result so nobody else has to",
};

static const CppRecipe tracy_recipe = {
    .src_dir      = TRACY_FOLDER "tracy/",
    .obj_dir      = OUTPUT_FOLDER,
    .sources      = {{"public/TracyClient.cpp"}},
    .defines      = {{"TRACY_ENABLE", "TRACY_EXPORTS"}},
    .os           = {
        [OsKind_Linux]   = { .libs = {{"pthread", "dl"}} },
        [OsKind_Windows] = { .libs = {{"ws2_32", "dbghelp", "advapi32", "user32"}} },
    },
    .output       = &tracy,
};

static bool
tracy_viewer_fetch(void)
{
    if(!download_all(&tracy_viewer, 1)) return(false);
    const char *viewer = TRACY_VIEWER_FOLDER TRACY_VIEWER_EXE;
    if(!nob_file_exists(viewer)){
        if(!extract_zip_member(TRACY_VIEWER_FOLDER TRACY_VIEWER_ZIP, TRACY_VIEWER_EXE, TRACY_VIEWER_FOLDER)) return(false);
#if !defined(_WIN32)
        if(chmod(viewer, 0755) != 0){
            nob_log(NOB_ERROR, "Could not make %s executable", viewer);
            return(false);
        }
#endif
    }
    nob_log(NOB_INFO, "Tracy viewer: %s", viewer);
    return(true);
}

static const char *g_wayland_protocols[] = {
    "xdg-shell",
    "xdg-decoration-unstable-v1",
    "xdg-toplevel-icon-v1",
    "relative-pointer-unstable-v1",
    "pointer-constraints-unstable-v1",
    "xdg-output-unstable-v1",
    "pointer-warp-v1",
};

int
main(int argc, char **argv)
{
    NOB_GO_REBUILD_URSELF_PLUS(argc, argv, "scripts/nob_ext.c");
    g_target = target_host();
    if(!parse_flags(argc, argv, g_flag_table, NOB_ARRAY_LEN(g_flag_table))) return 1;
    if(!target_check(&g_target)) return 1;

    if(g_gen_wayland){
        return(wayland_protocols_generate(WAYLAND_XML_FOLDER, WAYLAND_GEN_FOLDER, g_wayland_protocols, NOB_ARRAY_LEN(g_wayland_protocols)) ? 0 : 1);
    }

    if(g_profile || g_build_cpp_deps){
        if(!download_all(&tracy_source, 1)) return 1;
    }
    if(g_build_cpp_deps){
        return(cpp_recipe_build(&g_target, &tracy_recipe) ? 0 : 1);
    }
    if(g_profile && !tracy_viewer_fetch()){
        return 1;
    }

    if(!g_no_assets){
        download_all(downloads, NOB_ARRAY_LEN(downloads));
    }

    if(g_target.opt == OptimizationLevelKind_Final){
        g_unity_build = true;
        if(g_hot_reload){
            nob_log(NOB_WARNING, "-hot_reload is ignored in -final builds, the engine is the exe");
            g_hot_reload = false;
        }
    }
    if(g_engine_module_only && !g_hot_reload){
        nob_log(NOB_ERROR, "-engine_module_only needs -hot_reload");
        return 1;
    }

    Exe exe = {
        .name     = "dot_engine",
        .out_dir  = OUTPUT_FOLDER,
        .obj_dir  = OBJ_FOLDER,
        .sources  = {
            { .path = "src/dot_engine/dot_engine.c", .quiet = false },
        },
        .includes = {{"src/", "src/third_party/vulkan-headers/include"}},
        .os       = {
            [OsKind_Linux] = {
                .defines = {{"RGFW_WAYLAND", "RGFW_X11", "RGFW_USE_XDL", "RGFW_OPENGL"}},
                .libs    = {{"m", "pthread", "dl", "wayland-cursor", "wayland-client", "wayland-egl", "xkbcommon"}},
            },
            [OsKind_Windows] = {
                .defines = {{
                    "_CRT_SECURE_NO_WARNINGS", // allow fopen/sprintf/... without the "use _s variant" deprecation warnings
                }},
                .libs    = {{"dbghelp"}},
            },
        },
        .compiler = {
            [CompilerKind_Clang] = {
                .flags      = {{
                    "-std=c11",
                    "-fvisibility=hidden", // symbols are not exported unless marked DOT_ENGINE_API
                }},
                .warnings   = {{
                    "-Wall", "-Wextra", "-Wno-override-init", "-Wno-incompatible-pointer-types-discards-qualifiers",
                    "-Wdiv-by-zero", "-Wno-unused-function", "-Werror=vla", "-Werror=implicit-fallthrough", "-Werror=switch-enum",
                    "-Werror=conversion", "-Werror=implicit-int-conversion",
                }},
            },
            [CompilerKind_Msvc] = {
                .flags      = {{
                    "/std:c11", // also enables the conforming preprocessor
                    "/wd4116",  // unnamed type definition in parentheses
                    "/wd4324",  // structure was padded due to alignment specifier
                }},
                .warnings   = {{"/W4"}},
                .link_flags = {{
                    "/INCREMENTAL:NO", // incremental linking pads the LINKER_SECTION_DECLARE "$a/$m/$z" sections and breaks iteration
                }},
            },
        },
    };

    if(!g_unity_build || g_hot_reload){
        str_list_push(&exe.defines, "DOT_SPLIT_THIRD_PARTY=1");
    }
    if(!g_unity_build && !g_hot_reload){
        exe_add_source(&exe, "src/dot_engine/third_party.c", true);
    }

    if(g_profile){
        exe.prebuilts[0] = &tracy;
    }

    const char *wayland_missing_hint = "Regenerate them with ./scripts/nob -gen_wayland (needs wayland-scanner) and commit the result";
    if(!g_hot_reload){
        if(g_target.os == OsKind_Linux && !wayland_protocols_add(&exe, WAYLAND_GEN_FOLDER, g_wayland_protocols, NOB_ARRAY_LEN(g_wayland_protocols), wayland_missing_hint)) return 1;
        return(exe_build(&g_target, &exe) ? 0 : 1);
    }

    // Third party libraries are built into the host and exported to the module, so their state survives a reload
    Exe host = exe;
    host.obj_dir = OBJ_FOLDER "host/"; // same source names as the module
    exe_add_source(&host, "src/dot_engine/third_party.c", true);
    str_list_push(&host.defines, "DOT_HOT_RELOAD_HOST=1");
    str_list_push(&host.defines, "DOT_THIRD_PARTY_EXPORT=1");
    if(g_target.os == OsKind_Linux){
        if(!wayland_protocols_add(&host, WAYLAND_GEN_FOLDER, g_wayland_protocols, NOB_ARRAY_LEN(g_wayland_protocols), wayland_missing_hint)) return 1;
        str_list_push(&host.compiler[CompilerKind_Clang].link_flags, "-rdynamic"); // export the third party symbols to the module
    }

    Exe engine = exe;
    engine.kind = ExeKind_SharedLib;
    engine.import_lib = OUTPUT_FOLDER "dot_engine.lib";
    engine.os[OsKind_Linux].libs = (StrList){{"m", "pthread", "dl"}};
    str_list_push(&engine.defines, "DOT_HOT_RELOAD_MODULE=1");
    str_list_push(&engine.defines, "DOT_THIRD_PARTY_IMPORT=1");

    if(!g_engine_module_only && !exe_build(&g_target, &host)) return 1;
    return(exe_build(&g_target, &engine) ? 0 : 1);
}
