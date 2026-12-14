#ifndef ENGINE_EDITOR_H
#define ENGINE_EDITOR_H

#include "../core/input.h"
#include "../graphics/camera.h"
#include "checkpoint_ui.h"
#include "replay_timeline_ui.h"

#define EDITOR_CAMERA_MOVE_SPEED   10.0f
#define EDITOR_CAMERA_SENSITIVITY  0.005f

typedef struct {
    Camera3D*  camera;
    CameraRig* play_rig;
    CameraRig  free_rig;
} EditorSys;

GLOBAL EditorSys editor_sys;

INTERNAL void editor_register_camera(Camera3D* camera, CameraRig* play_rig) {
    assert(camera != NULL);
    assert(play_rig != NULL);

    editor_sys.camera   = camera;
    editor_sys.play_rig = play_rig;
    editor_sys.free_rig = *play_rig;
}

INTERNAL void editor_toggle_mode() {
    assert(editor_sys.camera != NULL);
    assert(editor_sys.play_rig != NULL);

    if (engine_mode == ENGINE_MODE_PLAY) {
        engine_mode = ENGINE_MODE_EDITOR;
        camera_rig_apply(&editor_sys.free_rig, editor_sys.camera);
        EnableCursor();
        log_debug("Editor: Mode changed to [EDITOR]");
    } else {
        engine_mode = ENGINE_MODE_PLAY;
        camera_rig_apply(editor_sys.play_rig, editor_sys.camera);
        DisableCursor();
        log_debug("Editor: Mode changed to [PLAY]");
    }
}

INTERNAL void editor_update_frame() {
    if (engine_mode != ENGINE_MODE_EDITOR) { return; }
    if (checkpoint_ui_is_open()) { return; }

    CameraRig* rig = &editor_sys.free_rig;
    if (input_is_mouse_on(MOUSE_BUTTON_RIGHT)) {
        camera_rig_rotate(rig, input_mouse_delta(), EDITOR_CAMERA_SENSITIVITY);

        Vector3 forward  = camera_rig_forward(rig);
        Vector3 right    = camera_rig_right(rig);
        Vector3 move_dir = { 0.0f, 0.0f, 0.0f };

        if (input_is_key_on(KEY_W)) { move_dir = Vector3Add(move_dir, forward); }
        if (input_is_key_on(KEY_S)) { move_dir = Vector3Subtract(move_dir, forward); }
        if (input_is_key_on(KEY_D)) { move_dir = Vector3Add(move_dir, right); }
        if (input_is_key_on(KEY_A)) { move_dir = Vector3Subtract(move_dir, right); }
        if (input_is_key_on(KEY_E)) { move_dir.y += 1.0f; }
        if (input_is_key_on(KEY_Q)) { move_dir.y -= 1.0f; }

        if (Vector3Length(move_dir) > 0.0f) {
            move_dir = Vector3Normalize(move_dir);
            rig->pos = Vector3Add(rig->pos, Vector3Scale(move_dir, EDITOR_CAMERA_MOVE_SPEED * time_realtime_delta));
        }
    }

    camera_rig_apply(rig, editor_sys.camera);

    editor_replay_timeline_update();
}

INTERNAL void editor_draw() {
    if (engine_mode != ENGINE_MODE_EDITOR) { return; }

    editor_replay_timeline_draw();
}

#endif
