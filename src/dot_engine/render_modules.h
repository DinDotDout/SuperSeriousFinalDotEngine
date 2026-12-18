#ifndef DOT_RENDER_MODULES_H
#define DOT_RENDER_MODULES_H

// The game tunes each module's data, the passes registered on init and on every load build the graph every frame
typedef struct DOT_RenderModules
{
    RN_PassList    passes;
    RN_RenderGraph graph;

    RN_ShadowModule  shadow;
    RN_OpaqueModule  opaque;
    RN_CloudsModule  clouds;
    RN_TonemapModule tonemap;
}DOT_RenderModules;

internal void dot_render_modules_init(DOT_RenderModules *modules, RN_RenderCtx *renderer, DOT_UI *ui);
internal void dot_render_modules_shutdown(DOT_RenderModules *modules, RN_RenderCtx *renderer);
internal void dot_render_modules_record(DOT_RenderModules *modules, RN_RenderCtx *renderer, DOT_Scene *scene);

internal void dot_render_modules_reload(void);

#endif // !DOT_RENDER_MODULES_H
