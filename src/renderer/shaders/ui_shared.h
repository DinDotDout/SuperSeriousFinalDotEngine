#ifndef UI_SHARED_H
#define UI_SHARED_H

Reflect(UI_RenderRoot, {
    f32x2          scale;
    f32x2          translate;
    RB_GpuPtr(u32) vertices;

    RN_TextureSlot texture_slot;
    RN_SamplerSlot sampler_slot;
});

#endif // !UI_SHARED_H
