#ifndef ENGINE_GRAPHICS_GRAPHICS_H
#define ENGINE_GRAPHICS_GRAPHICS_H

#include "asset.h"
#include "object.h"
#include "lighting.h"
#include <rlgl.h>

typedef struct {
    i32      texture_cap;
    i32      shader_cap;
    i32      material_cap;
    i32      mesh_cap;
    i32      object_cap;

    Camera3D camera;
    Vector4  ambient;
} GraphicsSysDesc;

#define GRAPHICS_SYS_DESC_DEFAULT ((GraphicsSysDesc){ \
    .texture_cap  = TEXTURE_CAP_DEFAULT,              \
    .shader_cap   = SHADER_CAP_DEFAULT,               \
    .material_cap = MATERIAL_CAP_DEFAULT,             \
    .mesh_cap     = MESH_CAP_DEFAULT,                 \
    .object_cap   = OBJECT_CAP_DEFAULT,               \
    .camera       = { 0 },                            \
    .ambient      = { 0.0f, 0.0f, 0.0f, 1.0f },       \
})

typedef struct {
    Camera3D camera;
    Vector4  ambient;
    Light    light_list[MAX_LIGHT_NUM];
} GraphicsSys;

GLOBAL GraphicsSys graphics_sys;

INTERNAL void graphics_sys_init(GraphicsSysDesc* desc) {
    graphics_asset_sys_init(desc->texture_cap, desc->shader_cap, desc->material_cap, desc->mesh_cap);
    object_sys_init(desc->object_cap);
    graphics_sys.camera  = desc->camera;
    graphics_sys.ambient = desc->ambient;

    checkpoint_register("graphics_sys", &graphics_sys, sizeof(GraphicsSys), sizeof(GraphicsSys), 0);
    checkpoint_register("light_rig",    &light_rig,    sizeof(LightRig),    sizeof(LightRig),    0);
}

INLINE void graphics_update_frame() { object_update_frame(); }
INLINE void graphics_update_tick()  { object_update_tick(); }

INTERNAL void graphics_draw() {
    light_rig_apply(&light_rig, &graphics_sys.light_list[0]);

    BeginMode3D(graphics_sys.camera); {
        i32 _pool_idx = 0;
        Object* iter_object;
        while (object_pool_iterate(&object_sys.object_pool, &_pool_idx, &iter_object, NULL)) {
            Mesh     mesh     = iter_object->mesh;
            Material material = iter_object->material;
            Shader   shader   = material.shader;

            shader.locs[SHADER_LOC_VECTOR_VIEW] = GetShaderLocation(shader, "viewPos");
            SetShaderValue(shader, shader.locs[SHADER_LOC_VECTOR_VIEW], &graphics_sys.camera.position, SHADER_UNIFORM_VEC3);

            int ambient_loc = GetShaderLocation(shader, "ambient");
            SetShaderValue(shader, ambient_loc, &graphics_sys.ambient, SHADER_UNIFORM_VEC4);

            for (i32 i = 0; i < MAX_LIGHT_NUM; i++) {
                int light_enabled_loc = GetShaderLocation(shader, TextFormat("lights[%i].enabled", i));
                int light_dir_loc     = GetShaderLocation(shader, TextFormat("lights[%i].dir", i));
                int light_color_loc   = GetShaderLocation(shader, TextFormat("lights[%i].color", i));

                SetShaderValue(shader, light_enabled_loc, &graphics_sys.light_list[i].enabled, SHADER_UNIFORM_INT);
                SetShaderValue(shader, light_dir_loc,     &graphics_sys.light_list[i].dir,     SHADER_UNIFORM_VEC3);
                SetShaderValue(shader, light_color_loc,   &graphics_sys.light_list[i].color,   SHADER_UNIFORM_VEC4);
            }

            Matrix mat_scale = MatrixScale(iter_object->scale.x, iter_object->scale.y, iter_object->scale.z);
            Matrix mat_rot   = QuaternionToMatrix(iter_object->frame_rot);
            Matrix mat_trans = MatrixTranslate(iter_object->frame_pos.x, iter_object->frame_pos.y, iter_object->frame_pos.z);
            Matrix transform = MatrixMultiply(MatrixMultiply(mat_scale, mat_rot), mat_trans);

            DrawMesh(mesh, material, transform);
        }
    } EndMode3D();
}

#endif
