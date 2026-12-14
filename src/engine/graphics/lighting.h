#ifndef ENGINE_GRAPHICS_LIGHTING_H
#define ENGINE_GRAPHICS_LIGHTING_H

#include "../core/internal.h"

#define MAX_LIGHT_NUM 3

typedef struct {
    i32     enabled;
    Vector3 dir;
    Vector4 color;
} Light;

typedef struct {
    f32     yaw;
    f32     pitch;
    Vector4 color;
} LightRig;

#define LIGHT_RIG_DEFAULT ((LightRig){      \
    .yaw   = 0.0f,                          \
    .pitch = -PI * 0.25f,                   \
    .color = { 1.0f, 1.0f, 1.0f, 1.0f },    \
})

GLOBAL LightRig light_rig;

INLINE Vector3 light_rig_dir(LightRig* rig) {
    return Vector3Normalize((Vector3){
        sinf(rig->yaw) * cosf(rig->pitch),
        sinf(rig->pitch),
        -cosf(rig->yaw) * cosf(rig->pitch),
    });
}

INLINE void light_rig_rotate(LightRig* rig, Vector2 delta, f32 sensitivity) {
    rig->yaw   += delta.x * sensitivity;
    rig->pitch -= delta.y * sensitivity;
    rig->pitch  = Clamp(rig->pitch, -PI * 0.5f + 0.01f, PI * 0.5f - 0.01f);
}

INLINE void light_rig_add_intensity(LightRig* rig, f32 delta) {
    rig->color.x = Clamp(rig->color.x + delta, 0.0f, 2.0f);
    rig->color.y = Clamp(rig->color.y + delta, 0.0f, 2.0f);
    rig->color.z = Clamp(rig->color.z + delta, 0.0f, 2.0f);
}

INLINE void light_rig_apply(LightRig* rig, Light* light) {
    light->enabled = 1;
    light->dir     = light_rig_dir(rig);
    light->color   = rig->color;
}

#endif
