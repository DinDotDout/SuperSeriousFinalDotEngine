#ifndef PLUGIN_H
#define PLUGIN_H

// NOTE: This is kind of magic but this will place whatever we tag as PLUGIN_SECTION in
// a section specifically created for "ONLY" Plugin structs.
// We can then iterate over the section and run all init plugins whenever we want

typedef struct Plugin Plugin;
typedef void (*PluginInitFn)();
typedef void (*PluginEndFn)();
internal inline void plugin_init_stub(){ }
internal inline void plugin_end_stub(){ }
internal const PluginInitFn plugin_init_stub_pfn    = plugin_init_stub;
internal const PluginEndFn plugin_end_stub_pfn      = plugin_end_stub;
struct alignas(16) Plugin{
    const char *name;
    SourceLocationField(location)
    void *user_data;
    PluginInitFn init;
    PluginEndFn end;
};
LINKER_SECTION_DECLARE(Plugin);

#define PLUGIN_REGISTER(n, ...) \
    LINKER_SECTION_ITEM(Plugin) const dot_g_plugin_##n = { \
        .name = #n, \
        SourceLocationInit(location) \
        .init = plugin_init_stub_pfn, \
        .end = plugin_end_stub_pfn, \
        __VA_ARGS__ \
    }

internal inline
void plugins_init(void) {
    for EACH_LINKER_SECTION_ITEM(Plugin, p){
        DOT_LOG_LOCATION(SourceLocationGet(p->location),"PLUGIN: %s->Init()", p->name);
        p->init();
    }
}

internal inline
void plugins_shutdown(){
    for EACH_LINKER_SECTION_ITEM(Plugin, p){
        DOT_LOG_LOCATION(SourceLocationGet(p->location),"PLUGIN: %s->End()", p->name);
        p->end();
    }
}
#endif // !PLUGIN_H
