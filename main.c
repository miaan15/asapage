#include <stdarg.h>
#if defined(_WIN32) || defined(_WIN64)
    #define WIN32_LEAN_AND_MEAN
    #define NOGDI
    #define NOUSER
#endif

#include "core.h"
#include "engine.h"

#include <math.h>

typedef enum {
    MESH_DEF_NONE = 0,
    MESH_DEF_BOAT,
    MESH_DEF_FISHING_ROD,
    MESH_DEF_COUNT,
} MESH_DEF;

GLOBAL const char* mesh_def_paths[] = {
    "",                 // MESH_DEF_NONE
    "boat.glb",         // MESH_DEF_BOAT
    "fishing_rod.glb",  // MESH_DEF_FISHING_ROD
};
GLOBAL MeshKey mesh_keys[MESH_DEF_COUNT];

typedef enum {
    CAMERA_MODE_FPS = 0,
    CAMERA_MODE_FREE,
} CAMERA_MODE;

GLOBAL Camera3D*   camera;
GLOBAL CAMERA_MODE camera_mode = CAMERA_MODE_FPS;

// Free camera state
GLOBAL Vector3 free_cam_pos   = { 0.0f, 5.0f, 8.0f };
GLOBAL f32     free_cam_yaw   = 0.0f;
GLOBAL f32     free_cam_pitch = -0.3f;

// Player & FPS camera state
GLOBAL Vector3 player_pos   = { 0.0f, 1.7f, 5.0f };
GLOBAL f32     player_yaw   = 0.0f;
GLOBAL f32     player_pitch = 0.0f;

GLOBAL ObjectKey boat_object_key;
GLOBAL ObjectKey rod_object_key;

#define PLAYER_MOVE_SPEED   8.0f
#define CAMERA_MOVE_SPEED   10.0f
#define CAMERA_SENSITIVITY  0.005f

INTERNAL void handle_load_models(void) {
    for (i32 i = 1; i < MESH_DEF_COUNT; i++) {
        ModelLoadResult res = model_load(file_asset_path(string(mesh_def_paths[i])), NULL);
        if (res.mesh_num > 0) {
            mesh_keys[i] = res.mesh_keys[0];
        }
    }
}

INTERNAL Quaternion quat_from_yaw_pitch(f32 yaw, f32 pitch) {
    Quaternion q_yaw   = { 0.0f, sinf(yaw * 0.5f), 0.0f, cosf(yaw * 0.5f) };
    Quaternion q_pitch = { sinf(pitch * 0.5f), 0.0f, 0.0f, cosf(pitch * 0.5f) };
    return QuaternionNormalize(QuaternionMultiply(q_yaw, q_pitch));
}

INTERNAL void update_fps_player_and_rod(void) {
    Vector3 forward_flat = Vector3Normalize((Vector3){ sinf(player_yaw), 0.0f, -cosf(player_yaw) });
    Vector3 right_flat   = Vector3Normalize(Vector3CrossProduct(forward_flat, (Vector3){ 0.0f, 1.0f, 0.0f }));

    Vector3 move_dir = { 0.0f, 0.0f, 0.0f };
    if (input_is_key_on_tick(KEY_W)) { move_dir = Vector3Add(move_dir, forward_flat); }
    if (input_is_key_on_tick(KEY_S)) { move_dir = Vector3Subtract(move_dir, forward_flat); }
    if (input_is_key_on_tick(KEY_D)) { move_dir = Vector3Add(move_dir, right_flat); }
    if (input_is_key_on_tick(KEY_A)) { move_dir = Vector3Subtract(move_dir, right_flat); }

    if (Vector3Length(move_dir) > 0.0f) {
        move_dir   = Vector3Normalize(move_dir);
        player_pos = Vector3Add(player_pos, Vector3Scale(move_dir, PLAYER_MOVE_SPEED * time_delta));
    }

    // Update fishing rod transform to stay in right hand
    Vector3 look_forward = Vector3Normalize((Vector3){
        sinf(player_yaw) * cosf(player_pitch),
        sinf(player_pitch),
        -cosf(player_yaw) * cosf(player_pitch),
    });
    Vector3 look_right = Vector3Normalize(Vector3CrossProduct(look_forward, (Vector3){ 0.0f, 1.0f, 0.0f }));
    Vector3 look_up    = Vector3CrossProduct(look_right, look_forward);

    Object* rod_obj = object_get(rod_object_key);
    rod_obj->pos = Vector3Add(
        Vector3Subtract(Vector3Add(player_pos, Vector3Scale(look_right, 0.45f)), Vector3Scale(look_up, 0.35f)),
        Vector3Scale(look_forward, 0.8f)
    );
    rod_obj->rot = quat_from_yaw_pitch(-player_yaw, player_pitch);
}

INTERNAL void handle_fps_camera(void) {
    Vector2 delta = input_mouse_delta();
    player_yaw   += delta.x * CAMERA_SENSITIVITY;
    player_pitch -= delta.y * CAMERA_SENSITIVITY;

    if (player_pitch >  PI / 2.0f - 0.01f) { player_pitch =  PI / 2.0f - 0.01f; }
    if (player_pitch < -PI / 2.0f + 0.01f) { player_pitch = -PI / 2.0f + 0.01f; }

    Vector3 forward = Vector3Normalize((Vector3){
        sinf(player_yaw) * cosf(player_pitch),
        sinf(player_pitch),
        -cosf(player_yaw) * cosf(player_pitch),
    });

    camera->position = player_pos;
    camera->target   = Vector3Add(player_pos, forward);
}

INTERNAL void handle_free_camera(void) {
    Vector3 forward = Vector3Normalize((Vector3){
        sinf(free_cam_yaw) * cosf(free_cam_pitch),
        sinf(free_cam_pitch),
        -cosf(free_cam_yaw) * cosf(free_cam_pitch),
    });
    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, (Vector3){ 0.0f, 1.0f, 0.0f }));

    if (input_is_mouse_on(MOUSE_BUTTON_RIGHT)) {
        Vector2 delta = input_mouse_delta();
        free_cam_yaw   += delta.x * CAMERA_SENSITIVITY;
        free_cam_pitch -= delta.y * CAMERA_SENSITIVITY;

        if (free_cam_pitch >  PI / 2.0f - 0.01f) { free_cam_pitch =  PI / 2.0f - 0.01f; }
        if (free_cam_pitch < -PI / 2.0f + 0.01f) { free_cam_pitch = -PI / 2.0f + 0.01f; }

        Vector3 move_dir = { 0.0f, 0.0f, 0.0f };
        if (input_is_key_on(KEY_W)) { move_dir = Vector3Add(move_dir, forward); }
        if (input_is_key_on(KEY_S)) { move_dir = Vector3Subtract(move_dir, forward); }
        if (input_is_key_on(KEY_D)) { move_dir = Vector3Add(move_dir, right); }
        if (input_is_key_on(KEY_A)) { move_dir = Vector3Subtract(move_dir, right); }
        if (input_is_key_on(KEY_E)) { move_dir.y += 1.0f; }
        if (input_is_key_on(KEY_Q)) { move_dir.y -= 1.0f; }

        if (Vector3Length(move_dir) > 0.0f) {
            move_dir     = Vector3Normalize(move_dir);
            free_cam_pos = Vector3Add(free_cam_pos, Vector3Scale(move_dir, CAMERA_MOVE_SPEED * time_realtime_delta));
        }
    }

    camera->position = free_cam_pos;
    camera->target   = Vector3Add(free_cam_pos, forward);
}

INTERNAL void handle_camera_control(void) {
    if (input_is_key_down(KEY_P)) {
        if (camera_mode == CAMERA_MODE_FPS) {
            camera_mode    = CAMERA_MODE_FREE;
            free_cam_pos   = player_pos;
            free_cam_yaw   = player_yaw;
            free_cam_pitch = player_pitch;
            EnableCursor();
        } else {
            camera_mode = CAMERA_MODE_FPS;
            DisableCursor();
        }
    }

    if (camera_mode == CAMERA_MODE_FPS) {
        handle_fps_camera();
    } else {
        handle_free_camera();
    }
}

int main(void) {
    EngineDesc engine_desc = ENGINE_DESC_DEFAULT;
    engine_desc.window_width  = 1600;
    engine_desc.window_height = 900;
    engine_init(&engine_desc);

    handle_load_models();

    TextureKey  wood_texture_key  = texture_create(file_asset_path(string("wood.jpg")), NULL);
    MaterialKey wood_material_key = material_create(SHADER_DEFAULT_KEY, wood_texture_key, NULL);

    // Boat placed in front of the player
    ObjectDesc boat_desc = {
        .mesh_key     = mesh_keys[MESH_DEF_BOAT],
        .material_key = wood_material_key,
        .pos          = { 0.0f, 0.0f, -2.0f },
        .rot          = QuaternionIdentity(),
        .scale        = { 1.0f, 1.0f, 1.0f },
    };
    boat_object_key = object_create(&boat_desc, NULL);

    // Fishing rod held in right hand
    ObjectDesc rod_desc = {
        .mesh_key     = mesh_keys[MESH_DEF_FISHING_ROD],
        .material_key = wood_material_key,
        .pos          = player_pos,
        .rot          = QuaternionIdentity(),
        .scale        = { 1.0f, 1.0f, 1.0f },
    };
    rod_object_key = object_create(&rod_desc, NULL);

    camera             = &graphics_sys.camera;
    camera->up         = (Vector3){ 0.0f, 1.0f, 0.0f };
    camera->fovy       = 60.0f;
    camera->projection = CAMERA_PERSPECTIVE;

    graphics_sys.ambient       = (Vector4){ 0.1f, 0.1f, 0.1f, 1.0f };
    graphics_sys.light_list[0] = (Light){ .enabled = 1, .dir = { 0.0f, -1.0f,  0.0f }, .color = { 0.3f, 0.3f, 0.3f, 1.0f } };
    graphics_sys.light_list[1] = (Light){ .enabled = 1, .dir = { 0.0f,  0.0f,  1.0f }, .color = { 1.0f, 1.0f, 0.5f, 1.0f } };
    graphics_sys.light_list[2] = (Light){ .enabled = 1, .dir = { 0.0f,  0.0f, -1.0f }, .color = { 0.3f, 0.3f, 0.1f, 1.0f } };

    DisableCursor();

    while (engine_on_frame()) {
        while (engine_on_tick()) {
            if (camera_mode == CAMERA_MODE_FPS) {
                update_fps_player_and_rod();
            }
        }

        handle_camera_control();
        engine_draw_begin();
        engine_draw_game();
        engine_draw_ui();
        engine_draw_end();
    }

    engine_destroy();
    return 0;
}
