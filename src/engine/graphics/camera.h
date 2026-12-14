#ifndef ENGINE_GRAPHICS_CAMERA_H
#define ENGINE_GRAPHICS_CAMERA_H

#include "graphics.h"

typedef enum {
    CAMERA_RIG_MODE_RAW = 0,
    CAMERA_RIG_MODE_GAMEPLAY,
} CAMERA_RIG_MODE;

typedef struct {
    CAMERA_RIG_MODE mode;

    Vector3         pos;
    f32             yaw;
    f32             pitch;

    Vector3         last_tick_pos;
    f32             last_tick_yaw;
    f32             last_tick_pitch;

    Vector3         frame_pos;
    f32             frame_yaw;
    f32             frame_pitch;
} CameraRig;

#define CAMERA_RIG_DEFAULT ((CameraRig){    \
    .mode  = CAMERA_RIG_MODE_RAW,           \
    .pos   = { 0.0f, 0.0f, 0.0f },          \
    .yaw   = 0.0f,                          \
    .pitch = 0.0f,                          \
})

GLOBAL CameraRig _camera_rig;

// helper
INLINE Vector3 _camera_rig_forward_angles(f32 yaw, f32 pitch) {
    return Vector3Normalize((Vector3){
        sinf(yaw) * cosf(pitch),
        sinf(pitch),
        -cosf(yaw) * cosf(pitch),
    });
}

INLINE Vector3 camera_rig_forward(CameraRig* rig) {
    assert(rig != NULL);
    return _camera_rig_forward_angles(rig->yaw, rig->pitch);
}

INLINE Vector3 camera_rig_right(CameraRig* rig) {
    assert(rig != NULL);
    return Vector3Normalize(Vector3CrossProduct(camera_rig_forward(rig), (Vector3){ 0.0f, 1.0f, 0.0f }));
}

INLINE void camera_rig_rotate(CameraRig* rig, Vector2 delta, f32 sensitivity) {
    assert(rig != NULL);
    rig->yaw   += delta.x * sensitivity;
    rig->pitch -= delta.y * sensitivity;
    rig->pitch  = Clamp(rig->pitch, -PI * 0.5f + 0.01f, PI * 0.5f - 0.01f);

    // keep frame-driven mouse look unlagged when gameplay mode interpolates pos
    rig->last_tick_yaw   = rig->yaw;
    rig->last_tick_pitch = rig->pitch;
    rig->frame_yaw       = rig->yaw;
    rig->frame_pitch     = rig->pitch;
}

INLINE void camera_rig_sync_interp(CameraRig* rig) {
    assert(rig != NULL);
    rig->last_tick_pos   = rig->frame_pos   = rig->pos;
    rig->last_tick_yaw   = rig->frame_yaw   = rig->yaw;
    rig->last_tick_pitch = rig->frame_pitch = rig->pitch;
}

INLINE void camera_rig_update_tick(CameraRig* rig) {
    assert(rig != NULL);
    if (rig->mode != CAMERA_RIG_MODE_GAMEPLAY) { return; }

    rig->last_tick_pos   = rig->pos;
    rig->last_tick_yaw   = rig->yaw;
    rig->last_tick_pitch = rig->pitch;
}

INLINE void camera_rig_update_frame(CameraRig* rig) {
    assert(rig != NULL);
    if (rig->mode == CAMERA_RIG_MODE_GAMEPLAY) {
        rig->frame_pos   = Vector3Lerp(rig->last_tick_pos, rig->pos, interpolate_alpha);
        rig->frame_yaw   = Lerp(rig->last_tick_yaw, rig->yaw, interpolate_alpha);
        rig->frame_pitch = Lerp(rig->last_tick_pitch, rig->pitch, interpolate_alpha);
    } else {
        rig->frame_pos   = rig->pos;
        rig->frame_yaw   = rig->yaw;
        rig->frame_pitch = rig->pitch;
    }
}

INLINE void camera_rig_apply(CameraRig* rig, Camera3D* cam) {
    assert(rig != NULL);
    assert(cam != NULL);

    if (rig->mode == CAMERA_RIG_MODE_GAMEPLAY && engine_mode == ENGINE_MODE_PLAY) {
        cam->position = rig->frame_pos;
        cam->target   = Vector3Add(rig->frame_pos, _camera_rig_forward_angles(rig->frame_yaw, rig->frame_pitch));
    } else {
        cam->position = rig->pos;
        cam->target   = Vector3Add(rig->pos, camera_rig_forward(rig));
    }
}

// sys
INTERNAL void camera_sys_init() {
    _camera_rig = CAMERA_RIG_DEFAULT;
    camera_rig_sync_interp(&_camera_rig);

    graphics_sys.camera.up         = (Vector3){ 0.0f, 1.0f, 0.0f };
    graphics_sys.camera.fovy       = 60.0f;
    graphics_sys.camera.projection = CAMERA_PERSPECTIVE;

    checkpoint_register("camera_rig", &_camera_rig, sizeof(CameraRig), sizeof(CameraRig), 0);
}

INLINE void            camera_set_mode(CAMERA_RIG_MODE mode) { _camera_rig.mode = mode; }
INLINE CAMERA_RIG_MODE camera_get_mode()                     { return _camera_rig.mode; }

INLINE void    camera_set_pos(Vector3 pos) { _camera_rig.pos = pos; }
INLINE Vector3 camera_get_pos()            { return _camera_rig.pos; }

INLINE void camera_set_angles(f32 yaw, f32 pitch) {
    _camera_rig.yaw   = yaw;
    _camera_rig.pitch = Clamp(pitch, -PI * 0.5f + 0.01f, PI * 0.5f - 0.01f);
}

INLINE f32 camera_get_yaw()   { return _camera_rig.yaw; }
INLINE f32 camera_get_pitch() { return _camera_rig.pitch; }

INLINE void camera_set_config(Vector3 up, f32 fovy, i32 projection) {
    graphics_sys.camera.up         = up;
    graphics_sys.camera.fovy       = fovy;
    graphics_sys.camera.projection = projection;
}

INLINE void camera_sync_interp() { camera_rig_sync_interp(&_camera_rig); }

INLINE void camera_rotate(Vector2 delta, f32 sensitivity) {
    camera_rig_rotate(&_camera_rig, delta, sensitivity);
}

INLINE Vector3 camera_forward() { return camera_rig_forward(&_camera_rig); }
INLINE Vector3 camera_right()   { return camera_rig_right(&_camera_rig); }

INLINE void camera_update_tick()  { camera_rig_update_tick(&_camera_rig); }
INLINE void camera_update_frame() { camera_rig_update_frame(&_camera_rig); }
INLINE void camera_apply()        { camera_rig_apply(&_camera_rig, &graphics_sys.camera); }

#endif
