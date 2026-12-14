#ifndef ENGINE_GRAPHICS_CAMERA_H
#define ENGINE_GRAPHICS_CAMERA_H

#include "graphics.h"

typedef struct {
    Vector3 pos;
    f32     yaw;
    f32     pitch;
} CameraRig;

INLINE Vector3 camera_rig_forward(CameraRig* rig) {
    return Vector3Normalize((Vector3){
        sinf(rig->yaw) * cosf(rig->pitch),
        sinf(rig->pitch),
        -cosf(rig->yaw) * cosf(rig->pitch),
    });
}

INLINE Vector3 camera_rig_right(CameraRig* rig) {
    return Vector3Normalize(Vector3CrossProduct(camera_rig_forward(rig), (Vector3){ 0.0f, 1.0f, 0.0f }));
}

INLINE void camera_rig_rotate(CameraRig* rig, Vector2 delta, f32 sensitivity) {
    rig->yaw   += delta.x * sensitivity;
    rig->pitch -= delta.y * sensitivity;
    rig->pitch  = Clamp(rig->pitch, -PI * 0.5f + 0.01f, PI * 0.5f - 0.01f);
}

INLINE void camera_rig_apply(CameraRig* rig, Camera3D* cam) {
    cam->position = rig->pos;
    cam->target   = Vector3Add(rig->pos, camera_rig_forward(rig));
}

#endif
