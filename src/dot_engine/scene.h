#ifndef DOT_SCENE_H
#define DOT_SCENE_H

enum
{
    DOT_SCENE_ENTITIES_MAX = 256,
};

Reflect(DOT_Camera, {
    f32x3 position;
    f32   yaw;
    f32   pitch;
    f32   fov_y;
});

typedef struct DOT_SceneCamera
{
    f32x3 position;
    f32x3 forward;
    f32   fov_y;
    f32   z_near;
    f32   z_far;
}DOT_SceneCamera;

typedef struct DOT_SceneEntity
{
    DOT_Model *model;
    f32x4x4    world_from_model;
}DOT_SceneEntity;

// Index + 1 into the scene's entities
typedef struct DOT_EntityId
{
    u64 h;
}DOT_EntityId;

// Placeholder: what the engine hands to the render passes each frame
typedef struct DOT_Scene
{
    DOT_SceneCamera camera;
    RN_SunLight     sun;

    DOT_SceneEntity entities[DOT_SCENE_ENTITIES_MAX];
    i64             entity_count;
}DOT_Scene;

DOT_ENGINE_API DOT_EntityId dot_scene_model_spawn(DOT_Scene *scene, DOT_Model *model, f32x4x4 world_from_model);
DOT_ENGINE_API void         dot_scene_entity_transform_set(DOT_Scene *scene, DOT_EntityId entity, f32x4x4 world_from_model);
DOT_ENGINE_API void         dot_scene_camera_set(DOT_Scene *scene, const DOT_SceneCamera *camera);

DOT_ENGINE_API f32x3        dot_camera_forward(const DOT_Camera *camera);

internal RN_FrameView dot_scene_frame_view(DOT_Scene *scene, i32x2 extent);
internal RN_MeshDraw *dot_scene_mesh_draws(Arena *arena, DOT_Scene *scene, i64 *out_count);

#endif // !DOT_SCENE_H
