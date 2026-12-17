////////////////////////////////////////////////////////////////
/// DOT_SCENE_FUNCTIONS

DOT_EntityId
dot_scene_model_spawn(DOT_Scene *scene, DOT_Model *model, f32x4x4 world_from_model)
{
    Assert(scene->entity_count < DOT_SCENE_ENTITIES_MAX, "Too many scene entities ({})", fmt_int(DOT_SCENE_ENTITIES_MAX));
    i64 index = scene->entity_count;
    scene->entities[index] = (DOT_SceneEntity){
        .model            = model,
        .world_from_model = world_from_model,
    };
    scene->entity_count += 1;
    DOT_EntityId entity = { .h = cast(u64)index + 1 };
    return(entity);
}

void
dot_scene_entity_transform_set(DOT_Scene *scene, DOT_EntityId entity, f32x4x4 world_from_model)
{
    Assert(entity.h > 0 && entity.h <= cast(u64)scene->entity_count, "Invalid scene entity {}", fmt_uint(entity.h));
    scene->entities[entity.h - 1].world_from_model = world_from_model;
}

void
dot_scene_camera_set(DOT_Scene *scene, const DOT_SceneCamera *camera)
{
    scene->camera = *camera;
}

f32x3
dot_camera_forward(const DOT_Camera *camera)
{
    f32x3 forward = v3(
        sinf(camera->yaw) * cosf(camera->pitch),
        sinf(camera->pitch),
        -cosf(camera->yaw) * cosf(camera->pitch));
    return(forward);
}

internal RN_FrameView
dot_scene_frame_view(DOT_Scene *scene, i32x2 extent)
{
    DOT_SceneCamera *camera = &scene->camera;

    RN_FrameView view = {0};
    view.position = camera->position;
    view.forward  = camera->forward;
    f32x3 right_unnormalized = f32x3_cross(camera->forward, f32x3_up);
    view.right    = f32x3_normalize(right_unnormalized);
    view.up       = f32x3_cross(view.right, camera->forward);
    view.fov_y    = camera->fov_y;
    view.aspect   = cast(f32)extent.x / cast(f32)extent.y;
    view.z_near   = camera->z_near;
    view.z_far    = camera->z_far;

    f32x3 target = f32x3_add(camera->position, camera->forward);
    view.view_from_world = f32x4x4_look_at(camera->position, target, f32x3_up);
    view.clip_from_view  = f32x4x4_perspective(view.fov_y, view.aspect, view.z_near, view.z_far);
    view.clip_from_world = f32x4x4_mul(view.clip_from_view, view.view_from_world);
    return(view);
}

internal RN_MeshDraw *
dot_scene_mesh_draws(Arena *arena, DOT_Scene *scene, i64 *out_count)
{
    i64 count = 0;
    for(i64 i = 0; i < scene->entity_count; ++i){
        count += scene->entities[i].model->submesh_count;
    }

    RN_MeshDraw *draws = push_array(arena, RN_MeshDraw, cast(u64)count);
    i64 draw_index = 0;
    for(i64 i = 0; i < scene->entity_count; ++i){
        DOT_SceneEntity *entity = &scene->entities[i];
        DOT_Model       *model  = entity->model;
        for EACH_INDEX(k, model->submesh_count){
            DOT_Submesh *submesh = &model->submeshes[k];
            draws[draw_index++] = (RN_MeshDraw){
                .world_from_model = f32x4x4_mul(entity->world_from_model, submesh->transform),
                .indices          = submesh->indices,
                .index_count      = submesh->index_count,
                .positions        = submesh->positions,
                .normals          = submesh->normals,
                .texcoords        = submesh->texcoords,
                .material         = submesh->material,
            };
        }
    }
    *out_count = count;
    return(draws);
}
