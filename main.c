#include "src/core.h"
#include "src/engine.h"

#include <math.h>

typedef enum {
    MESH_DEF_NONE = 0,
    MESH_DEF_CHICKEN,
    MESH_DEF_CAR,
    MESH_DEF_COUNT,
} MESH_DEF;

GLOBAL const char* mesh_def_paths[] = {
    "",             // MESH_DEF_NONE
    "chicken.glb",  // MESH_DEF_CHICKEN
    "car.glb",      // MESH_DEF_CAR
};
#define MAX_MODEL_MESHES    16

typedef struct {
    MeshKey mesh_keys[MAX_MODEL_MESHES];
    i32     mesh_num;
} ModelAsset;

GLOBAL ModelAsset model_assets[MESH_DEF_COUNT];

typedef enum {
    ENTITY_TYPE_NONE = 0,
    ENTITY_TYPE_CHICKEN,
    ENTITY_TYPE_CAR,
} ENTITY_TYPE;

typedef enum {
    LINE_TYPE_GRASS = 0,
    LINE_TYPE_ROAD,
} LINE_TYPE;

#define LINE_SPACING        1.5f
#define LINE_BUFFER_CAP     48
#define LINE_START_IDX      (-6)
#define LINE_BEHIND_NUM     8
#define MAX_COL             7
#define ROAD_WIDTH          36.0f
#define CAR_WRAP_HALF       (ROAD_WIDTH * 0.5f)
#define CAR_HALF_LEN        1.5f
#define MAX_CARS_PER_LINE   4

#define GRASS_OFFSET_Y      0.15f
#define CAM_OFFSET_X        3.5f
#define CAM_OFFSET_Y        11.0f
#define CAM_OFFSET_Z        9.0f
#define CAM_LOOK_AHEAD_Z    (-2.0f)

typedef struct {
    i32         line_idx;
    LINE_TYPE   type;
    f32         car_speed;
    i32         car_num;
    EntityKey   car_keys[MAX_CARS_PER_LINE];
    ObjectKey   ground_key;
} RoadLine;

typedef struct {
    EntityKey   chicken_key;
    i32         chicken_line;
    i32         chicken_col;
    f32         chicken_yaw;
    i32         max_line;
    i32         score;

    RoadLine    lines[LINE_BUFFER_CAP];
    i32         head_slot;
    i32         top_line_idx;

    MaterialKey model_material_key;
    MaterialKey grass_material_key;
    MaterialKey road_material_key;

    f32         cam_yaw;
    f32         cam_pitch;
} GameState;

GLOBAL GameState game;

INTERNAL void handle_load_models(void) {
    for (i32 i = 1; i < MESH_DEF_COUNT; i++) {
        ModelLoadResult res = model_load(file_asset_path(string(mesh_def_paths[i])), NULL);
        i32 count = (res.mesh_num < MAX_MODEL_MESHES) ? res.mesh_num : MAX_MODEL_MESHES;
        model_assets[i].mesh_num = count;
        for (i32 m = 0; m < count; m++) {
            model_assets[i].mesh_keys[m] = res.mesh_keys[m];
        }
    }
}

INTERNAL EntityKey _create_model_entity(i32 type, MESH_DEF model_def, MaterialKey mat_key, Vector3 pos, Quaternion rot, Vector3 scale) {
    ModelAsset* asset = &model_assets[model_def];
    MeshKey base_mesh = (asset->mesh_num > 0) ? asset->mesh_keys[0] : MESH_STUB_KEY;

    EntityDesc desc = {
        .type        = type,
        .has_object  = true,
        .object_desc = {
            .mesh_key     = base_mesh,
            .material_key = mat_key,
            .pos          = pos,
            .rot          = rot,
            .scale        = scale,
        },
    };
    Entity* entity = NULL;
    EntityKey key = entity_create(&desc, &entity);

    for (i32 m = 1; m < asset->mesh_num; m++) {
        ObjectDesc sub_desc = {
            .mesh_key     = asset->mesh_keys[m],
            .material_key = mat_key,
            .pos          = pos,
            .rot          = rot,
            .scale        = scale,
        };
        entity_attach_object_create(&entity->attach_object_holder, &sub_desc);
    }

    return key;
}

INTERNAL void _sync_entity_interp(Entity* entity) {
    assert(entity != NULL);
    entity->last_tick_pos = entity->pos;
    entity->last_tick_rot = entity->rot;

    if (object_is_alive(entity->object_key)) {
        Object* obj = object_get(entity->object_key);
        obj->pos           = obj->last_tick_pos = obj->frame_pos = entity->pos;
        obj->rot           = obj->last_tick_rot = obj->frame_rot = entity->rot;
        obj->scale         = entity->scale;
    }

    for (i32 i = 0; i < entity->attach_object_holder.len; i++) {
        ObjectKey att_key = entity->attach_object_holder.list[i].object_key;
        if (object_is_alive(att_key)) {
            Object* obj = object_get(att_key);
            obj->pos           = obj->last_tick_pos = obj->frame_pos = entity->pos;
            obj->rot           = obj->last_tick_rot = obj->frame_rot = entity->rot;
            obj->scale         = entity->scale;
        }
    }
}

INTERNAL f32 _line_surface_y(i32 line_idx) {
    i32 slot = ((line_idx - game.lines[game.head_slot].line_idx) + game.head_slot) % LINE_BUFFER_CAP;
    if (slot < 0) { slot += LINE_BUFFER_CAP; }
    return (game.lines[slot].type == LINE_TYPE_GRASS) ? GRASS_OFFSET_Y : 0.0f;
}

INTERNAL void _setup_line(RoadLine* line, i32 line_idx) {
    assert(line != NULL);

    line->line_idx = line_idx;
    if (line_idx <= 1) {
        line->type = LINE_TYPE_GRASS;
    } else {
        line->type = (GetRandomValue(0, 99) < 65) ? LINE_TYPE_ROAD : LINE_TYPE_GRASS;
    }

    f32 z = -line_idx * LINE_SPACING;
    f32 ground_y = (line->type == LINE_TYPE_GRASS) ? (-0.5f + GRASS_OFFSET_Y) : -0.5f;

    Object* ground        = object_get(line->ground_key);
    ground->material_key  = (line->type == LINE_TYPE_GRASS) ? game.grass_material_key : game.road_material_key;
    ground->material      = *material_get(ground->material_key);
    ground->pos           = (Vector3){ 0.0f, ground_y, z };
    ground->last_tick_pos = ground->pos;
    ground->frame_pos     = ground->pos;

    if (line->type == LINE_TYPE_GRASS) {
        line->car_num   = 0;
        line->car_speed = 0.0f;
    } else {
        i32 dir   = (GetRandomValue(0, 1) == 0) ? 1 : -1;
        f32 speed = (f32)GetRandomValue(35, 85) * 0.1f;
        line->car_speed = dir * speed;
        line->car_num   = GetRandomValue(2, 3);

        f32        spacing = ROAD_WIDTH / (f32)line->car_num;
        f32        phase   = (f32)GetRandomValue(0, 100) * 0.01f * spacing;
        Quaternion car_rot = QuaternionFromAxisAngle((Vector3){ 0.0f, 1.0f, 0.0f }, (dir > 0) ? (PI * 0.5f) : (-PI * 0.5f));

        for (i32 i = 0; i < line->car_num; i++) {
            f32 x = -CAR_WRAP_HALF + phase + (f32)i * spacing;
            if (x > CAR_WRAP_HALF) { x -= ROAD_WIDTH; }

            Entity* car = entity_get(line->car_keys[i]);
            car->pos = (Vector3){ x, 0.0f, z };
            car->rot = car_rot;
            _sync_entity_interp(car);
        }
    }

    for (i32 i = line->car_num; i < MAX_CARS_PER_LINE; i++) {
        Entity* car = entity_get(line->car_keys[i]);
        car->pos = (Vector3){ 0.0f, -100.0f, 0.0f };
        car->rot = QuaternionIdentity();
        _sync_entity_interp(car);
    }
}

INTERNAL void game_reset(void) {
    game.chicken_line = 0;
    game.chicken_col  = 0;
    game.chicken_yaw  = 0.0f;
    game.max_line     = 0;
    game.score        = 0;

    game.head_slot    = 0;
    game.top_line_idx = LINE_START_IDX + LINE_BUFFER_CAP - 1;
    for (i32 i = 0; i < LINE_BUFFER_CAP; i++) {
        _setup_line(&game.lines[i], LINE_START_IDX + i);
    }

    Entity* chicken = entity_get(game.chicken_key);
    chicken->pos = (Vector3){ 0.0f, _line_surface_y(0), 0.0f };
    chicken->rot = QuaternionFromAxisAngle((Vector3){ 0.0f, 1.0f, 0.0f }, game.chicken_yaw);
    _sync_entity_interp(chicken);

    camera_set_pos((Vector3){ CAM_OFFSET_X, CAM_OFFSET_Y, CAM_OFFSET_Z });
    camera_set_angles(game.cam_yaw, game.cam_pitch);
    camera_sync_interp();
}

INTERNAL void game_init_world(void) {
    TextureKey color_tex_key = texture_create(file_asset_path(string("color.png")), NULL);
    game.model_material_key  = material_create(SHADER_DEFAULT_KEY, color_tex_key, NULL);

    Material* grass_mat = NULL;
    game.grass_material_key = material_create(SHADER_DEFAULT_KEY, TEXTURE_DEFAULT_KEY, &grass_mat);
    grass_mat->maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 72, 175, 72, 255 };

    Material* road_mat = NULL;
    game.road_material_key = material_create(SHADER_DEFAULT_KEY, TEXTURE_DEFAULT_KEY, &road_mat);
    road_mat->maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 48, 48, 54, 255 };

    game.chicken_key = _create_model_entity(
        ENTITY_TYPE_CHICKEN,
        MESH_DEF_CHICKEN,
        game.model_material_key,
        (Vector3){ 0.0f, 0.0f, 0.0f },
        QuaternionIdentity(),
        (Vector3){ 1.0f, 1.0f, 1.0f }
    );

    for (i32 i = 0; i < LINE_BUFFER_CAP; i++) {
        ObjectDesc ground_desc = {
            .mesh_key     = MESH_CUBE_KEY,
            .material_key = game.grass_material_key,
            .pos          = { 0.0f, -0.5f, 0.0f },
            .rot          = QuaternionIdentity(),
            .scale        = { ROAD_WIDTH, 1.0f, LINE_SPACING },
        };
        game.lines[i].ground_key = object_create(&ground_desc, NULL);

        for (i32 c = 0; c < MAX_CARS_PER_LINE; c++) {
            game.lines[i].car_keys[c] = _create_model_entity(
                ENTITY_TYPE_CAR,
                MESH_DEF_CAR,
                game.model_material_key,
                (Vector3){ 0.0f, -100.0f, 0.0f },
                QuaternionIdentity(),
                (Vector3){ 1.0f, 1.0f, 1.0f }
            );
        }
    }

    f32 dx    = -CAM_OFFSET_X;
    f32 dy    = -CAM_OFFSET_Y;
    f32 dz    = CAM_LOOK_AHEAD_Z - CAM_OFFSET_Z;
    f32 horiz = sqrtf(dx * dx + dz * dz);
    game.cam_yaw   = atan2f(dx, -dz);
    game.cam_pitch = atan2f(dy, horiz);

    camera_set_mode(CAMERA_RIG_MODE_GAMEPLAY);
    game_reset();
}

INTERNAL void update_game_tick(void) {
    i32 next_line = game.chicken_line;
    i32 next_col  = game.chicken_col;
    f32 next_yaw  = game.chicken_yaw;
    bool moved    = false;

    if (input_is_key_down_tick(KEY_W) || input_is_key_down_tick(KEY_UP)) {
        next_line++;
        next_yaw = 0.0f;
        moved    = true;
    } else if (input_is_key_down_tick(KEY_S) || input_is_key_down_tick(KEY_DOWN)) {
        if (next_line > game.max_line - 6 && next_line > -3) {
            next_line--;
            next_yaw = PI;
            moved    = true;
        }
    } else if (input_is_key_down_tick(KEY_A) || input_is_key_down_tick(KEY_LEFT)) {
        if (next_col > -MAX_COL) {
            next_col--;
            next_yaw = PI * 0.5f;
            moved    = true;
        }
    } else if (input_is_key_down_tick(KEY_D) || input_is_key_down_tick(KEY_RIGHT)) {
        if (next_col < MAX_COL) {
            next_col++;
            next_yaw = -PI * 0.5f;
            moved    = true;
        }
    }

    if (moved) {
        game.chicken_line = next_line;
        game.chicken_col  = next_col;
        game.chicken_yaw  = next_yaw;

        if (game.chicken_line > game.max_line) {
            game.max_line = game.chicken_line;
            game.score    = game.max_line;
        }

        Entity* chicken = entity_get(game.chicken_key);
        chicken->pos = (Vector3){ (f32)game.chicken_col * LINE_SPACING, _line_surface_y(game.chicken_line), -(f32)game.chicken_line * LINE_SPACING };
        chicken->rot = QuaternionFromAxisAngle((Vector3){ 0.0f, 1.0f, 0.0f }, game.chicken_yaw);
    }

    while (game.lines[game.head_slot].line_idx < game.chicken_line - LINE_BEHIND_NUM) {
        i32 new_line_idx = game.top_line_idx + 1;
        _setup_line(&game.lines[game.head_slot], new_line_idx);
        game.top_line_idx = new_line_idx;
        game.head_slot    = (game.head_slot + 1) % LINE_BUFFER_CAP;
    }

    f32  chicken_x = (f32)game.chicken_col * LINE_SPACING;
    bool is_dead   = false;

    for (i32 i = 0; i < LINE_BUFFER_CAP; i++) {
        RoadLine* line = &game.lines[i];
        if (line->type != LINE_TYPE_ROAD) { continue; }

        for (i32 c = 0; c < line->car_num; c++) {
            Entity* car = entity_get(line->car_keys[c]);
            car->pos.x += line->car_speed * time_delta;

            if (car->pos.x > CAR_WRAP_HALF) {
                car->pos.x          -= ROAD_WIDTH;
                car->last_tick_pos.x = car->pos.x;
                object_get(car->object_key)->last_tick_pos.x = car->pos.x;
                for (i32 a = 0; a < car->attach_object_holder.len; a++) {
                    object_get(car->attach_object_holder.list[a].object_key)->last_tick_pos.x = car->pos.x;
                }
            } else if (car->pos.x < -CAR_WRAP_HALF) {
                car->pos.x          += ROAD_WIDTH;
                car->last_tick_pos.x = car->pos.x;
                object_get(car->object_key)->last_tick_pos.x = car->pos.x;
                for (i32 a = 0; a < car->attach_object_holder.len; a++) {
                    object_get(car->attach_object_holder.list[a].object_key)->last_tick_pos.x = car->pos.x;
                }
            }

            if (line->line_idx == game.chicken_line && fabsf(car->pos.x - chicken_x) < CAR_HALF_LEN) {
                is_dead = true;
            }
        }
    }

    if (is_dead) {
        game_reset();
        return;
    }

    Vector3 desired_cam = {
        chicken_x * 0.5f + CAM_OFFSET_X,
        CAM_OFFSET_Y,
        -(f32)game.chicken_line * LINE_SPACING + CAM_OFFSET_Z,
    };
    camera_set_pos(Vector3Lerp(camera_get_pos(), desired_cam, 0.25f));
}

int main(int argc, char** argv) {
    EngineDesc engine_desc = ENGINE_DESC_DEFAULT;
    engine_desc.window_width  = 1600;
    engine_desc.window_height = 900;
    engine_init(&engine_desc);

    handle_load_models();

    graphics_sys.ambient       = (Vector4){ 0.35f, 0.35f, 0.35f, 1.0f };
    graphics_sys.light_list[0] = (Light){ .enabled = 1, .dir = { -0.3f, -1.0f, -0.4f }, .color = { 0.9f, 0.9f, 0.85f, 1.0f } };
    graphics_sys.light_list[1] = (Light){ .enabled = 1, .dir = {  0.4f, -0.5f,  0.6f }, .color = { 0.3f, 0.3f, 0.35f, 1.0f } };

    game_init_world();

    // asset keys are process-local and rebuilt by handle_load_models(), only gameplay state is checkpointed
    checkpoint_register("game_state", &game, sizeof(game), sizeof(GameState), 0);

    engine_hotreload(argc, argv);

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
                update_game_tick();
                entity_sys_update_tick();
                effect_sys_update_tick();
                action_sys_update_tick();
            }
        }

        checkpoint_ui_update_frame();

        if (engine_mode != ENGINE_MODE_PLAY) {
            editor_update_frame();
        }

        engine_draw_begin(); {

            engine_draw_game();

            if (engine_mode == ENGINE_MODE_PLAY) {
                DrawText(TextFormat("%d", game.score), 32, 24, 48, WHITE);
            }

            editor_draw();

            checkpoint_ui_draw();

        } engine_draw_end();
    }

    engine_destroy();
    return 0;
}
