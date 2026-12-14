#include <stdarg.h>
#if defined(_WIN32) || defined(_WIN64)
    #define WIN32_LEAN_AND_MEAN
    #define NOGDI
    #define NOUSER
#endif

#include "src/core.h"
#include "src/engine.h"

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

GLOBAL Camera3D* camera;
GLOBAL CameraRig player_cam = {
    .pos   = { 0.0f, 1.7f, 5.0f },
    .yaw   = 0.0f,
    .pitch = 0.0f,
};

typedef enum {
    ENTITY_TYPE_NONE = 0,
    ENTITY_TYPE_BOAT,
    ENTITY_TYPE_FISHING_ROD,
    ENTITY_TYPE_COUNT,
} ENTITY_TYPE;

GLOBAL EntityKey boat_entity_key;
GLOBAL EntityKey rod_entity_key;

#define PLAYER_MOVE_SPEED   8.0f
#define CAMERA_SENSITIVITY  0.005f

INTERNAL void handle_load_models() {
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

INTERNAL void update_player() {
    Vector3 forward_flat = Vector3Normalize((Vector3){ sinf(player_cam.yaw), 0.0f, -cosf(player_cam.yaw) });
    Vector3 right_flat   = Vector3Normalize(Vector3CrossProduct(forward_flat, (Vector3){ 0.0f, 1.0f, 0.0f }));

    Vector3 move_dir = { 0.0f, 0.0f, 0.0f };
    if (input_is_key_on_tick(KEY_W)) { move_dir = Vector3Add(move_dir, forward_flat); }
    if (input_is_key_on_tick(KEY_S)) { move_dir = Vector3Subtract(move_dir, forward_flat); }
    if (input_is_key_on_tick(KEY_D)) { move_dir = Vector3Add(move_dir, right_flat); }
    if (input_is_key_on_tick(KEY_A)) { move_dir = Vector3Subtract(move_dir, right_flat); }

    if (Vector3Length(move_dir) > 0.0f) {
        move_dir       = Vector3Normalize(move_dir);
        player_cam.pos = Vector3Add(player_cam.pos, Vector3Scale(move_dir, PLAYER_MOVE_SPEED * time_delta));
    }

    Vector3 look_forward = camera_rig_forward(&player_cam);
    Vector3 look_right   = camera_rig_right(&player_cam);
    Vector3 look_up      = Vector3CrossProduct(look_right, look_forward);

    Entity* rod_entity = entity_get(rod_entity_key);
    rod_entity->pos = Vector3Add(
        Vector3Subtract(Vector3Add(player_cam.pos, Vector3Scale(look_right, 0.45f)), Vector3Scale(look_up, 0.35f)),
        Vector3Scale(look_forward, 0.8f)
    );
    rod_entity->rot = quat_from_yaw_pitch(-player_cam.yaw, player_cam.pitch);
}

INTERNAL void handle_fps_camera() {
    camera_rig_rotate(&player_cam, input_mouse_delta(), CAMERA_SENSITIVITY);
    camera_rig_apply(&player_cam, camera);
}

int main() {
    EngineDesc engine_desc = ENGINE_DESC_DEFAULT;
    engine_desc.window_width  = 1600;
    engine_desc.window_height = 900;
    engine_init(&engine_desc);

    handle_load_models();

    TextureKey  wood_texture_key  = texture_create(file_asset_path(string("wood.jpg")), NULL);
    MaterialKey wood_material_key = material_create(SHADER_DEFAULT_KEY, wood_texture_key, NULL);

    EntityDesc boat_desc = {
        .type        = ENTITY_TYPE_BOAT,
        .has_object  = true,
        .object_desc = {
            .mesh_key     = mesh_keys[MESH_DEF_BOAT],
            .material_key = wood_material_key,
            .pos          = { 0.0f, 0.0f, -2.0f },
            .rot          = QuaternionIdentity(),
            .scale        = { 1.0f, 1.0f, 1.0f },
        },
    };
    boat_entity_key = entity_create(&boat_desc, NULL);

    EntityDesc rod_desc = {
        .type        = ENTITY_TYPE_FISHING_ROD,
        .has_object  = true,
        .object_desc = {
            .mesh_key     = mesh_keys[MESH_DEF_FISHING_ROD],
            .material_key = wood_material_key,
            .pos          = player_cam.pos,
            .rot          = QuaternionIdentity(),
            .scale        = { 1.0f, 1.0f, 1.0f },
        },
    };
    rod_entity_key = entity_create(&rod_desc, NULL);

    replay_register("player_cam", &player_cam, sizeof(player_cam), sizeof(player_cam), 0);
    {
        Entity* rod_entity = entity_get(rod_entity_key);
        replay_register("rod_entity_pos", &rod_entity->pos, sizeof(Vector3), sizeof(Vector3), 0);
        replay_register("rod_entity_rot", &rod_entity->rot, sizeof(Quaternion), sizeof(Quaternion), 0);

        Object* rod_object = object_get(rod_entity->object_key);
        replay_register("rod_pos", &rod_object->pos, sizeof(Vector3), sizeof(Vector3), 0);
        replay_register("rod_rot", &rod_object->rot, sizeof(Quaternion), sizeof(Quaternion), 0);
    }

    camera             = &graphics_sys.camera;
    camera->up         = (Vector3){ 0.0f, 1.0f, 0.0f };
    camera->fovy       = 60.0f;
    camera->projection = CAMERA_PERSPECTIVE;
    editor_register_camera(camera, &player_cam);

    graphics_sys.ambient       = (Vector4){ 0.1f, 0.1f, 0.1f, 1.0f };
    graphics_sys.light_list[0] = (Light){ .enabled = 1, .dir = { 0.0f, -1.0f,  0.0f }, .color = { 0.3f, 0.3f, 0.3f, 1.0f } };
    graphics_sys.light_list[1] = (Light){ .enabled = 1, .dir = { 0.0f,  0.0f,  1.0f }, .color = { 1.0f, 1.0f, 0.5f, 1.0f } };
    graphics_sys.light_list[2] = (Light){ .enabled = 1, .dir = { 0.0f,  0.0f, -1.0f }, .color = { 0.3f, 0.3f, 0.1f, 1.0f } };

    engine_hotreload();

    DisableCursor();

    while (engine_on_frame()) {
        if (input_is_key_down(KEY_ESCAPE)) {
            if (checkpoint_ui_is_open()) {
                checkpoint_ui_close();
            } else {
                editor_toggle_mode();
            }
        }

        while (engine_on_tick()) {
            if (engine_mode == ENGINE_MODE_PLAY) {
                update_player();
                entity_sys_update_tick();
                effect_sys_update_tick();
                action_sys_update_tick();
                replay_watch();
            }
        }

        checkpoint_ui_update_frame();

        if (engine_mode == ENGINE_MODE_PLAY) {
            handle_fps_camera();
        } else {
            if (!checkpoint_ui_is_open()) {
                if (input_is_key_down(KEY_LEFT))  { replay_step_back(); }
                if (input_is_key_down(KEY_RIGHT)) { replay_step_forward(); }
            }

            editor_update_frame();
        }

        engine_draw_begin(); {

            engine_draw_game();

            editor_draw();

            checkpoint_ui_draw();

        } engine_draw_end();
    }

    engine_destroy();
    return 0;
}
