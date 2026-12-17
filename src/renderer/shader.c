internal u64
rn_shader_cache_hash(const RN_ShaderDesc *desc)
{
    RN_ShaderCacheKey key = {
        .cache_version       = RN_SHADER_CACHE_VERSION,
        .stage_kind          = cast(u32)desc->stage_kind,
        .threadgroup_size_x  = desc->threadgroup_size.x,
        .threadgroup_size_y  = desc->threadgroup_size.y,
        .threadgroup_size_z  = desc->threadgroup_size.z,
        .optimization        = cast(u32)desc->options.optimization,
        .debug_info          = cast(u32)desc->options.debug_info,
        .floating_point_kind = cast(u32)desc->options.floating_point_kind,
        .compile_flags       = desc->options.compile_flags,
        .path_size           = cast(u32)desc->path.size,
        .entry_size          = cast(u32)desc->entry_point.size,
    };
    u64 hash = hash_xxh3_u64(&key, sizeof(key));
    hash = hash_xxh3_u64_seed(desc->path.str, cast(u64)desc->path.size, hash);
    hash = hash_xxh3_u64_seed(desc->entry_point.str, cast(u64)desc->entry_point.size, hash);
    return(hash);
}

internal RN_ShaderCachePaths
rn_shader_cache_paths_from_hash(Arena *arena, u64 hash)
{
    RN_ShaderCachePaths paths = {
        .spirv_path = str8_fmt(arena, DOT_COMPILED_SHADER_PATH "{0>16x}.spv", fmt_uint(hash)),
        .deps_path  = str8_fmt(arena, DOT_COMPILED_SHADER_PATH "{0>16x}.deps", fmt_uint(hash)),
    };
    return(paths);
}

internal b32
rn_shader_cache_is_stale(const RN_ShaderDesc *desc, const RN_ShaderCachePaths *paths)
{
    b32 source_newer = os_file_is_newer(desc->path, paths->spirv_path);
    b32 deps_missing = !os_file_exists(paths->deps_path);
    if(source_newer || deps_missing){
        return(true);
    }
    Scratch s = scratch_begin(0, 0);
    String8 deps = os_read_entire_file(s.arena, paths->deps_path);
    String8List dep_paths = str8_split(s.arena, deps, 1, (u8[]){'\n'});
    b32 stale = false;
    for(String8Node *node = dep_paths.first; node && !stale; node = node->next){
        String8 dep_path = str8_copy(s.arena, node->str);
        stale = os_file_is_newer(dep_path, paths->spirv_path);
    }
    scratch_end(s);
    return(stale);
}

internal u64
rn_shader_cache_sources_modified_ns(const RN_ShaderDesc *desc, const RN_ShaderCachePaths *paths)
{
    OS_FileProperties source = os_file_properties(desc->path);
    u64 modified_ns = source.modified_ns;
    if(!os_file_exists(paths->deps_path)){
        return(modified_ns);
    }
    Scratch s = scratch_begin(0,0);

    String8 deps = os_read_entire_file(s.arena, paths->deps_path);
    String8List dep_paths = str8_split(s.arena, deps, 1, (u8[]){'\n'});
    for EACH_NODE(String8Node, node, dep_paths.first){
        String8 dep_path = str8_copy(s.arena, node->str);
        OS_FileProperties dep = os_file_properties(dep_path);
        modified_ns = DOT_MAX(modified_ns, dep.modified_ns);
    }

    scratch_end(s);
    return(modified_ns);
}

internal b32
rn_shader_cache_deps_write(RN_Slang *slang, SlangCompileRequest *request, String8 deps_path)
{
    Scratch s = scratch_begin(0, 0);
    String8List lines = {0};
    int dep_count = slang->spGetDependencyFileCount(request);
    for(int i = 0; i < dep_count; ++i){
        str8_list_push_node(s.arena, &lines, str8_fmt(s.arena, "{}\n", fmt_cstr(slang->spGetDependencyFilePath(request, i))));
    }
    String8 deps = str8_list_join(s.arena, &lines);
    b32 result = os_write_entire_file(deps_path, deps.str, cast(u64)deps.size);
    scratch_end(s);
    return(result);
}

internal b32
rn_shader_module_is_initialized(RN_ShaderCachedData *shader_module)
{
    return shader_module->byte_code.size != 0;
}

///////////////////////////////////////////////////////////////////
// RB_ShaderStageKind
//

// (jd) didn't really need to do the hash thing but I wanted to test this for
// where it may matter MSVC doesn't fold string-literal indexing (used inside
// STATIC_FNV1A_N) into an integer constant expression, so these can't be switch
// case labels like they can under clang/gcc; compare at runtime instead.
RB_ShaderStageKind
rn_shader_stage_kind_from_ext(String8 ext)
{
    StaticAssert(RB_ShaderStageKind_Count == 15, "If this is changed, add ext_map entries and rb_shader_stage_from_ext");

    String8 match = {0};
    RB_ShaderStageKind shader_kind = RB_ShaderStageKind_None;

    u64 h = hash_fnv1a_u64(ext.str, cast(u64)ext.size);

    if(h == STATIC_FNV1A(RN_EXT_VERT)){       match = str8(RN_EXT_VERT);  shader_kind = RB_ShaderStageKind_Vertex; }
    else if(h == STATIC_FNV1A(RN_EXT_FRAG)){  match = str8(RN_EXT_FRAG);  shader_kind = RB_ShaderStageKind_Fragment; }
    else if(h == STATIC_FNV1A(RN_EXT_COMP)){  match = str8(RN_EXT_COMP);  shader_kind = RB_ShaderStageKind_Compute; }

    else if(h == STATIC_FNV1A(RN_EXT_RGEN)){  match = str8(RN_EXT_RGEN);  shader_kind = RB_ShaderStageKind_RayGen; }
    else if(h == STATIC_FNV1A(RN_EXT_RAHIT)){ match = str8(RN_EXT_RAHIT); shader_kind = RB_ShaderStageKind_RayHitAny; }
    else if(h == STATIC_FNV1A(RN_EXT_RCHIT)){ match = str8(RN_EXT_RCHIT); shader_kind = RB_ShaderStageKind_RayHitClosest; }
    else if(h == STATIC_FNV1A(RN_EXT_RMISS)){ match = str8(RN_EXT_RMISS); shader_kind = RB_ShaderStageKind_RayHitMiss; }
    else if(h == STATIC_FNV1A(RN_EXT_RINT)){  match = str8(RN_EXT_RINT);  shader_kind = RB_ShaderStageKind_RayHitIntersection; }
    else if(h == STATIC_FNV1A(RN_EXT_CALL)){  match = str8(RN_EXT_CALL);  shader_kind = RB_ShaderStageKind_Callable; }

    else if(h == STATIC_FNV1A(RN_EXT_MESH)){  match = str8(RN_EXT_MESH);  shader_kind = RB_ShaderStageKind_Mesh; }
    else if(h == STATIC_FNV1A(RN_EXT_TASK)){  match = str8(RN_EXT_TASK);  shader_kind = RB_ShaderStageKind_Task; }

    else if(h == STATIC_FNV1A(RN_EXT_TESC)){  match = str8(RN_EXT_TESC);  shader_kind = RB_ShaderStageKind_TesselationControl; }
    else if(h == STATIC_FNV1A(RN_EXT_TESE)){  match = str8(RN_EXT_TESE);  shader_kind = RB_ShaderStageKind_TesselationEvaluation; }
    else if(h == STATIC_FNV1A(RN_EXT_GEOM)){  match = str8(RN_EXT_GEOM);  shader_kind = RB_ShaderStageKind_Geometry; }

    if(RB_ShaderStageKind_None == shader_kind){
        log_warning("Ambiguous file extension name '{}', returning RB_ShaderStageKind_Fragment! Try specifying RB_ShaderStageKind", fmt_str8(ext));
        return(RB_ShaderStageKind_Fragment);
    }

    if(str8_equal(ext, match)){
        return(shader_kind);
    }
    FatalError("Hash collision for {}, consider using another hash function", fmt_str8(match));
}

internal SlangStage
rn_slang_stage_from_shader_stage_kind(RB_ShaderStageKind kind)
{
    partial_switch_begin(kind){
    default: Assert(false, "Invalid stage");    return SLANG_STAGE_COMPUTE;
    case RB_ShaderStageKind_Vertex:                 return SLANG_STAGE_VERTEX;
    case RB_ShaderStageKind_Fragment:               return SLANG_STAGE_FRAGMENT;
    case RB_ShaderStageKind_Compute:                return SLANG_STAGE_COMPUTE;

    case RB_ShaderStageKind_RayGen:                 return SLANG_STAGE_RAY_GENERATION;
    case RB_ShaderStageKind_RayHitAny:              return SLANG_STAGE_ANY_HIT;
    case RB_ShaderStageKind_RayHitClosest:          return SLANG_STAGE_CLOSEST_HIT;
    case RB_ShaderStageKind_RayHitMiss:             return SLANG_STAGE_MISS;
    case RB_ShaderStageKind_RayHitIntersection:     return SLANG_STAGE_INTERSECTION;
    case RB_ShaderStageKind_Callable:               return SLANG_STAGE_CALLABLE;

    case RB_ShaderStageKind_Mesh:                   return SLANG_STAGE_MESH;
    case RB_ShaderStageKind_Task:                   return SLANG_STAGE_AMPLIFICATION;

    case RB_ShaderStageKind_TesselationControl:     return SLANG_STAGE_HULL;
    case RB_ShaderStageKind_TesselationEvaluation:  return SLANG_STAGE_DOMAIN;
    case RB_ShaderStageKind_Geometry:               return SLANG_STAGE_GEOMETRY;
    }partial_switch_end;
}

global read_only SlangOptimizationLevel rn_slang_optimization_level_table[RN_ShaderOptimizationLevel_Count] = {
    [RN_ShaderOptimizationLevel_Default] = SLANG_OPTIMIZATION_LEVEL_DEFAULT,
    [RN_ShaderOptimizationLevel_None]    = SLANG_OPTIMIZATION_LEVEL_NONE,
    [RN_ShaderOptimizationLevel_High]    = SLANG_OPTIMIZATION_LEVEL_HIGH,
    [RN_ShaderOptimizationLevel_Maximal] = SLANG_OPTIMIZATION_LEVEL_MAXIMAL,
};

global read_only SlangDebugInfoLevel rn_slang_debug_info_level_table[RN_ShaderDebugInfoLevel_Count] = {
    [RN_ShaderDebugInfoLevel_None]     = SLANG_DEBUG_INFO_LEVEL_NONE,
    [RN_ShaderDebugInfoLevel_Minimal]  = SLANG_DEBUG_INFO_LEVEL_MINIMAL,
    [RN_ShaderDebugInfoLevel_Standard] = SLANG_DEBUG_INFO_LEVEL_STANDARD,
    [RN_ShaderDebugInfoLevel_Maximal]  = SLANG_DEBUG_INFO_LEVEL_MAXIMAL,
};

global read_only SlangFloatingPointMode rn_slang_floating_point_mode_table[RN_ShaderFloatingPointModeKind_Count] = {
    [RN_ShaderFloatingPointModeKind_Default] = SLANG_FLOATING_POINT_MODE_DEFAULT,
    [RN_ShaderFloatingPointModeKind_Fast]    = SLANG_FLOATING_POINT_MODE_FAST,
    [RN_ShaderFloatingPointModeKind_Precise] = SLANG_FLOATING_POINT_MODE_PRECISE,
};

internal b32
rn_slang_load(RN_Slang *slang)
{
    if(slang->session){
        return true;
    }
    slang->library = os_library_open(str8(DOT_SLANG_LIBRARY_PATH));
    if(!slang->library){
        return false;
    }
#define X(ret, name, params) \
    slang->name = cast(ret (*) params)os_library_symbol(slang->library, str8(#name)); \
    if(!slang->name){ \
        log_warning("Missing Slang symbol {}", fmt_cstr(#name)); \
        return false; \
    }
    RN_SlangProcedureXList(X)
#undef X
    slang->session = slang->spCreateSession(0);
    if(!slang->session){
        return false;
    }
    RN_SlangSetDownstreamCompilerPath *set_downstream_path = cast(RN_SlangSetDownstreamCompilerPath*)slang->session->vtable[RN_SLANG_GLOBAL_SESSION_SET_DOWNSTREAM_COMPILER_PATH];
    set_downstream_path(slang->session, SLANG_PASS_THROUGH_SPIRV_OPT, DOT_SLANG_LIBRARY_DIR);
    slang->descriptor_heap_capability = slang->spFindCapability(slang->session, "spvDescriptorHeapEXT");
    return true;
}

internal void
rn_slang_target_force_c_layout_set(SlangCompileRequest *request, int target_index, b8 value)
{
    RN_SlangSetTargetForceCLayout *set = cast(RN_SlangSetTargetForceCLayout*)request->vtable[RN_SLANG_COMPILE_REQUEST_SET_TARGET_FORCE_C_LAYOUT];
    set(request, target_index, value);
}

internal b32
rn_shader_compile_from_path(RN_Slang *slang, const RN_ShaderDesc *desc, const RN_ShaderCachePaths *paths)
{
    const RN_ShaderCompileOptions *options = &desc->options;
    String8 input_path  = desc->path;
    String8 entry_point = desc->entry_point;
    RB_ShaderStageKind stage = desc->stage_kind;
    Assert(options->optimization < RN_ShaderOptimizationLevel_Count);
    Assert(options->debug_info < RN_ShaderDebugInfoLevel_Count);
    Assert(options->floating_point_kind < RN_ShaderFloatingPointModeKind_Count);
    if(!rn_slang_load(slang)){
        return false;
    }

    if(stage == RB_ShaderStageKind_None){
        String8 ext = str8_file_extension(input_path);
        stage = rn_shader_stage_kind_from_ext(ext);
    }
    log_info("Compiling {} -> {}", fmt_str8(input_path), fmt_str8(paths->spirv_path));

    SlangCompileRequest *request = slang->spCreateCompileRequest(slang->session);
    int target = slang->spAddCodeGenTarget(request, SLANG_SPIRV);
    slang->spAddPreprocessorDefine(request, "DOT_SHADER_CODE", "1");

    const char *entry_name_args[] = { "-fvk-use-entrypoint-name" };
    if(slang->spProcessCommandLineArguments(request, entry_name_args, CountOfArray(entry_name_args)) < 0){
        log_warning("Slang rejected -fvk-use-entrypoint-name");
    }

    Scratch s = scratch_begin(0, 0);
    String8 threadgroup_size_x = str8_fmt(s.arena, "{}", fmt_uint(desc->threadgroup_size.x));
    String8 threadgroup_size_y = str8_fmt(s.arena, "{}", fmt_uint(desc->threadgroup_size.y));
    String8 threadgroup_size_z = str8_fmt(s.arena, "{}", fmt_uint(desc->threadgroup_size.z));
    slang->spAddPreprocessorDefine(request, "DOT_THREADGROUP_SIZE_X", threadgroup_size_x.cstr);
    slang->spAddPreprocessorDefine(request, "DOT_THREADGROUP_SIZE_Y", threadgroup_size_y.cstr);
    slang->spAddPreprocessorDefine(request, "DOT_THREADGROUP_SIZE_Z", threadgroup_size_z.cstr);

    if(options->compile_flags & RN_ShaderCompileBit_MutableDescriptorSet){
        const char *bindless_args[] = { "-bindless-space-index", DOT_STR(RN_BINDLESS_TEXTURE_SET) };
        if(slang->spProcessCommandLineArguments(request, bindless_args, CountOfArray(bindless_args)) < 0){
            log_warning("Slang rejected -bindless-space-index {}", fmt_cstr(DOT_STR(RN_BINDLESS_TEXTURE_SET)));
        }
        slang->spAddPreprocessorDefine(request, "DOT_MUTABLE_DESCRIPTOR_SET", "1");
    }else{
        slang->spAddTargetCapability(request, target, slang->descriptor_heap_capability);
        slang->spAddPreprocessorDefine(request, "DOT_MUTABLE_DESCRIPTOR_SET", "0");
    }
    rn_slang_target_force_c_layout_set(request, target, true);
    slang->spSetTargetFloatingPointMode(request, target, rn_slang_floating_point_mode_table[options->floating_point_kind]);
    slang->spSetOptimizationLevel(request, rn_slang_optimization_level_table[options->optimization]);
    slang->spSetDebugInfoLevel(request, rn_slang_debug_info_level_table[options->debug_info]);
    slang->spSetMatrixLayoutMode(request, SLANG_MATRIX_LAYOUT_COLUMN_MAJOR);
    slang->spAddSearchPath(request, DOT_SHADER_INCLUDE_PATH);
    if(options->compile_flags & RN_ShaderCompileBit_WarningsAsErrors){
        slang->spSetDiagnosticFlags(request, SLANG_DIAGNOSTIC_FLAG_TREAT_WARNINGS_AS_ERRORS);
    }

    int translation_unit = slang->spAddTranslationUnit(request, SLANG_SOURCE_LANGUAGE_SLANG, 0);
    slang->spAddTranslationUnitSourceFile(request, translation_unit, input_path.cstr);
    slang->spAddEntryPoint(request, translation_unit, entry_point.size ? entry_point.cstr : "main", rn_slang_stage_from_shader_stage_kind(stage));

    b32 result = slang->spCompile(request) >= 0;

    const char *diagnostics = slang->spGetDiagnosticOutput(request);
    if(diagnostics && diagnostics[0]){
        log_info("{}", fmt_cstr(diagnostics));
    }
    if(result){
        size_t size = 0;
        const void *code = slang->spGetEntryPointCode(request, 0, &size);
        result = code && os_write_entire_file(paths->spirv_path, code, size);
    }
    if(result){
        result = rn_shader_cache_deps_write(slang, request, paths->deps_path);
    }
    slang->spDestroyCompileRequest(request);
    scratch_end(s);
    return result;
}
