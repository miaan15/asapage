#ifndef ENGINE_GRAPHICS_ASSET_H
#define ENGINE_GRAPHICS_ASSET_H

#include "../core/internal.h"
#include "../core/file.h"

typedef struct {
    union {
        u64 raw;
        struct {
            i32 idx;
            u32 _reserve;
        };
    };
} TextureKey;

typedef struct {
    union {
        u64 raw;
        struct {
            i32 idx;
            u32 _reserve;
        };
    };
} ShaderKey;

typedef struct {
    union {
        u64 raw;
        struct {
            i32 idx;
            u32 _reserve;
        };
    };
} MaterialKey;

typedef struct {
    union {
        u64 raw;
        struct {
            i32 idx;
            u32 _reserve;
        };
    };
} MeshKey;

#define TEXTURE_CAP_DEFAULT     512
#define SHADER_CAP_DEFAULT      128
#define MATERIAL_CAP_DEFAULT    512
#define MESH_CAP_DEFAULT        512
#define OBJECT_CAP_DEFAULT      100000

#define TEXTURE_STUB_KEY        ((TextureKey){ .idx = 0 })
#define SHADER_STUB_KEY         ((ShaderKey){ .idx = 0 })
#define MATERIAL_STUB_KEY       ((MaterialKey){ .idx = 0 })
#define MESH_STUB_KEY           ((MeshKey){ .idx = 0 })

#define TEXTURE_DEFAULT_KEY     ((TextureKey){ .idx = 1 })

#define SHADER_DEFAULT_KEY      ((ShaderKey){ .idx = 1 })
#define SHADER_VERTEX_DEFAULT_PATH      "shader/default.vs"
#define SHADER_FRAGMENT_DEFAULT_PATH    "shader/default.fs"

#define MATERIAL_DEFAULT_KEY    ((MaterialKey){ .idx = 1 })

#define MESH_CUBE_KEY           ((MeshKey){ .idx = 1 })
#define MESH_SPHERE_KEY         ((MeshKey){ .idx = 2 })
#define MESH_PLANE_KEY          ((MeshKey){ .idx = 3 })
#define MESH_CYLINDER_KEY       ((MeshKey){ .idx = 4 })
#define MESH_CONE_KEY           ((MeshKey){ .idx = 5 })
#define MESH_TORUS_KEY          ((MeshKey){ .idx = 6 })
#define MESH_HEMISPHERE_KEY     ((MeshKey){ .idx = 7 })

#define _RL_MAX_MATERIAL_MAPS   (MATERIAL_MAP_BRDF + 1)

typedef struct {
    Texture*    textures;
    i32         texture_len;
    i32         texture_cap;
    i32         texture_num;

    Shader*     shaders;
    i32         shader_len;
    i32         shader_cap;
    i32         shader_num;

    Material*   materials;
    i32         material_len;
    i32         material_cap;
    i32         material_num;

    Mesh*       meshes;
    i32         mesh_len;
    i32         mesh_cap;
    i32         mesh_num;
} GraphicsAssetSys;

GLOBAL GraphicsAssetSys graphics_asset_sys;

INTERNAL i32 _asset_alloc_slot(i32* len, i32 cap, const char* name) {
    if (*len >= cap) {
        log_error("%S: Out of capacity (%d/%d)", name, *len, cap);
        return 0;
    }
    i32 idx = *len;
    (*len)++;
    return idx;
}

INTERNAL Material _asset_make_rl_material(Shader shader, Texture texture, Color color) {
    MaterialMap* maps = (MaterialMap*)omni_arena_alloc(sizeof(MaterialMap) * _RL_MAX_MATERIAL_MAPS);
    mem_zero(maps, sizeof(MaterialMap) * _RL_MAX_MATERIAL_MAPS);

    maps[MATERIAL_MAP_DIFFUSE].texture  = texture;
    maps[MATERIAL_MAP_DIFFUSE].color    = color;

    Material mat = { 0 };
    mat.shader  = shader;
    mat.maps    = maps;
    return mat;
}

INTERNAL void graphics_asset_sys_init(i32 texture_cap, i32 shader_cap, i32 material_cap, i32 mesh_cap) {
    assert(texture_cap > 1);
    assert(shader_cap > 1);
    assert(material_cap > 1);
    assert(mesh_cap > 7);

    graphics_asset_sys.textures     = (Texture*)omni_arena_alloc(sizeof(Texture) * texture_cap);
    graphics_asset_sys.texture_cap  = texture_cap;
    graphics_asset_sys.texture_len  = 0;
    graphics_asset_sys.texture_num  = 0;

    graphics_asset_sys.shaders      = (Shader*)omni_arena_alloc(sizeof(Shader) * shader_cap);
    graphics_asset_sys.shader_cap   = shader_cap;
    graphics_asset_sys.shader_len   = 0;
    graphics_asset_sys.shader_num   = 0;

    graphics_asset_sys.materials    = (Material*)omni_arena_alloc(sizeof(Material) * material_cap);
    graphics_asset_sys.material_cap = material_cap;
    graphics_asset_sys.material_len = 0;
    graphics_asset_sys.material_num = 0;

    graphics_asset_sys.meshes       = (Mesh*)omni_arena_alloc(sizeof(Mesh) * mesh_cap);
    graphics_asset_sys.mesh_cap     = mesh_cap;
    graphics_asset_sys.mesh_len     = 0;
    graphics_asset_sys.mesh_num     = 0;

    // texture: 0 = stub, 1 = default
    {
        i32 stub_idx = _asset_alloc_slot(&graphics_asset_sys.texture_len, graphics_asset_sys.texture_cap, "texture");
        mem_zero(&graphics_asset_sys.textures[stub_idx], sizeof(Texture));

        i32 def_idx = _asset_alloc_slot(&graphics_asset_sys.texture_len, graphics_asset_sys.texture_cap, "texture");
        Image white_img = GenImageColor(1, 1, WHITE);
        graphics_asset_sys.textures[def_idx] = LoadTextureFromImage(white_img);
        UnloadImage(white_img);
        graphics_asset_sys.texture_num++;
    }

    // shader: 0 = stub, 1 = default
    {
        i32 stub_idx = _asset_alloc_slot(&graphics_asset_sys.shader_len, graphics_asset_sys.shader_cap, "shader");
        mem_zero(&graphics_asset_sys.shaders[stub_idx], sizeof(Shader));

        i32 def_idx = _asset_alloc_slot(&graphics_asset_sys.shader_len, graphics_asset_sys.shader_cap, "shader");
        String vs_path = file_source_path(string(SHADER_VERTEX_DEFAULT_PATH));
        String fs_path = file_source_path(string(SHADER_FRAGMENT_DEFAULT_PATH));
        graphics_asset_sys.shaders[def_idx] = LoadShader(vs_path.buf, fs_path.buf);
        graphics_asset_sys.shader_num++;
    }

    // material: 0 = stub, 1 = default
    {
        i32 stub_idx = _asset_alloc_slot(&graphics_asset_sys.material_len, graphics_asset_sys.material_cap, "material");
        graphics_asset_sys.materials[stub_idx] = _asset_make_rl_material(
            graphics_asset_sys.shaders[SHADER_STUB_KEY.idx],
            graphics_asset_sys.textures[TEXTURE_STUB_KEY.idx],
            WHITE
        );

        i32 def_idx = _asset_alloc_slot(&graphics_asset_sys.material_len, graphics_asset_sys.material_cap, "material");
        graphics_asset_sys.materials[def_idx] = _asset_make_rl_material(
            graphics_asset_sys.shaders[SHADER_DEFAULT_KEY.idx],
            graphics_asset_sys.textures[TEXTURE_DEFAULT_KEY.idx],
            WHITE
        );
        graphics_asset_sys.material_num++;
    }

    // mesh: 0 = stub, 1..7 = defaults
    {
        i32 stub_idx = _asset_alloc_slot(&graphics_asset_sys.mesh_len, graphics_asset_sys.mesh_cap, "mesh");
        mem_zero(&graphics_asset_sys.meshes[stub_idx], sizeof(Mesh));

        Mesh meshes[] = {
            GenMeshCube(1.0f, 1.0f, 1.0f),
            GenMeshSphere(0.5f, 16, 16),
            GenMeshPlane(1.0f, 1.0f, 1, 1),
            GenMeshCylinder(0.5f, 1.0f, 16),
            GenMeshCone(0.5f, 1.0f, 16),
            GenMeshTorus(0.25f, 1.0f, 16, 16),
            GenMeshHemiSphere(0.5f, 16, 16),
        };
        for (i32 i = 0; i < (i32)(sizeof(meshes) / sizeof(meshes[0])); i++) {
            i32 idx = _asset_alloc_slot(&graphics_asset_sys.mesh_len, graphics_asset_sys.mesh_cap, "mesh");
            graphics_asset_sys.meshes[idx] = meshes[i];
            graphics_asset_sys.mesh_num++;
        }
    }
}

INTERNAL TextureKey texture_create(String path, Texture** out_texture) {
    i32 idx = _asset_alloc_slot(&graphics_asset_sys.texture_len, graphics_asset_sys.texture_cap, "texture_create");
    if (idx == 0) {
        if (out_texture != NULL) { *out_texture = &graphics_asset_sys.textures[0]; }
        return TEXTURE_STUB_KEY;
    }

    Texture* new_texture = &graphics_asset_sys.textures[idx];
    *new_texture = LoadTexture(path.buf);
    graphics_asset_sys.texture_num++;

    if (out_texture != NULL) { *out_texture = new_texture; }

    log_debug("Created Texture [%d]: path = [%s]; size = [%d, %d]", idx, path, new_texture->width, new_texture->height);
    return (TextureKey){ .idx = idx };
}

INTERNAL ShaderKey shader_create(String vs_path, String fs_path, Shader** out_shader) {
    i32 idx = _asset_alloc_slot(&graphics_asset_sys.shader_len, graphics_asset_sys.shader_cap, "shader_create");
    if (idx == 0) {
        if (out_shader != NULL) { *out_shader = &graphics_asset_sys.shaders[0]; }
        return SHADER_STUB_KEY;
    }

    Shader* new_shader = &graphics_asset_sys.shaders[idx];
    *new_shader = LoadShader(vs_path.buf, fs_path.buf);
    graphics_asset_sys.shader_num++;

    if (out_shader != NULL) { *out_shader = new_shader; }

    log_debug("Created Shader [%d]: vertex_path = [%s]; fragment_path = [%s]", idx, vs_path, fs_path);
    return (ShaderKey){ .idx = idx };
}

INTERNAL MaterialKey material_create(ShaderKey shader_key, TextureKey texture_key, Material** out_material) {
    i32 idx = _asset_alloc_slot(&graphics_asset_sys.material_len, graphics_asset_sys.material_cap, "material_create");
    if (idx == 0) {
        if (out_material != NULL) { *out_material = &graphics_asset_sys.materials[0]; }
        return MATERIAL_STUB_KEY;
    }

    Shader  shader  = graphics_asset_sys.shaders[shader_key.idx];
    Texture texture = graphics_asset_sys.textures[texture_key.idx];

    Material* new_material = &graphics_asset_sys.materials[idx];
    *new_material = _asset_make_rl_material(shader, texture, WHITE);
    graphics_asset_sys.material_num++;

    if (out_material != NULL) { *out_material = new_material; }

    log_debug("Created Material [%d]: shader = [%d]", idx, shader_key.idx);
    return (MaterialKey){ .idx = idx };
}

typedef struct {
    MeshKey*    mesh_keys;
    Mesh**      meshes;
    i32         mesh_num;
} ModelLoadResult;

INTERNAL Mesh _asset_merge_model_meshes(Model* model, i32 mesh_num) {
    assert(model != NULL);
    assert(mesh_num > 0);

    i32 vertex_num   = 0;
    i32 triangle_num = 0;
    for (i32 i = 0; i < mesh_num; i++) {
        vertex_num   += model->meshes[i].vertexCount;
        triangle_num += model->meshes[i].triangleCount;
    }

    // raylib indices are 16-bit, a merge beyond that cannot be addressed
    if (vertex_num > 65535) {
        log_warn("_asset_merge_model_meshes: vertex count [%d] exceeds 16-bit indices; using first mesh", vertex_num);
        mesh_num = 1;
        vertex_num   = model->meshes[0].vertexCount;
        triangle_num = model->meshes[0].triangleCount;
    }

    Mesh merged = { 0 };
    if (vertex_num == 0) { return merged; }

    merged.vertexCount   = vertex_num;
    merged.triangleCount = triangle_num;
    merged.vertices      = (float*)omni_arena_alloc(sizeof(float) * 3 * vertex_num);
    merged.texcoords     = (float*)omni_arena_alloc(sizeof(float) * 2 * vertex_num);
    merged.normals       = (float*)omni_arena_alloc(sizeof(float) * 3 * vertex_num);
    if (triangle_num > 0) {
        merged.indices = (unsigned short*)omni_arena_alloc(sizeof(unsigned short) * 3 * triangle_num);
    }

    mem_zero(merged.vertices, sizeof(float) * 3 * vertex_num);
    mem_zero(merged.texcoords, sizeof(float) * 2 * vertex_num);
    mem_zero(merged.normals, sizeof(float) * 3 * vertex_num);
    if (merged.indices != NULL) {
        mem_zero(merged.indices, sizeof(unsigned short) * 3 * triangle_num);
    }

    i32 vertex_off = 0;
    i32 index_off  = 0;
    for (i32 i = 0; i < mesh_num; i++) {
        Mesh* src = &model->meshes[i];

        if (src->vertices != NULL) {
            mem_copy(&merged.vertices[vertex_off * 3], src->vertices, sizeof(float) * 3 * src->vertexCount);
        }
        if (src->texcoords != NULL) {
            mem_copy(&merged.texcoords[vertex_off * 2], src->texcoords, sizeof(float) * 2 * src->vertexCount);
        }
        if (src->normals != NULL) {
            mem_copy(&merged.normals[vertex_off * 3], src->normals, sizeof(float) * 3 * src->vertexCount);
        } else {
            for (i32 v = 0; v < src->vertexCount; v++) {
                merged.normals[(vertex_off + v) * 3 + 2] = 1.0f;
            }
        }
        if (merged.indices != NULL) {
            for (i32 t = 0; t < src->triangleCount * 3; t++) {
                unsigned short index = (src->indices != NULL) ? src->indices[t] : (unsigned short)t;
                merged.indices[index_off + t] = (unsigned short)(index + vertex_off);
            }
        }

        vertex_off += src->vertexCount;
        index_off  += src->triangleCount * 3;
    }

    if (vertex_num > 0) {
        UploadMesh(&merged, false);
    }

    return merged;
}

INTERNAL ModelLoadResult model_load(String path, Arena* arena) {
    if (arena == NULL) { arena = tick_arena_ptr; }

    Model model = LoadModel(path.buf);

    ModelLoadResult result = { 0 };

    if (model.meshCount > 0) {
        // one merged mesh per model file: one object per model entity
        result.mesh_num  = 1;
        result.mesh_keys = (MeshKey*)arena_alloc(arena, sizeof(MeshKey));
        result.meshes    = (Mesh**)arena_alloc(arena, sizeof(Mesh*));

        i32 idx = _asset_alloc_slot(&graphics_asset_sys.mesh_len, graphics_asset_sys.mesh_cap, "model_load");
        if (idx == 0) {
            result.mesh_keys[0] = MESH_STUB_KEY;
            result.meshes[0]    = &graphics_asset_sys.meshes[0];
        } else {
            Mesh* new_mesh = &graphics_asset_sys.meshes[idx];
            *new_mesh = _asset_merge_model_meshes(&model, model.meshCount);
            graphics_asset_sys.mesh_num++;

            log_debug(".Loaded Mesh [%d] from model: path = [%s]; src_mesh_num = [%d]; vertex_num = [%d]; triangle_num = [%d]",
                      idx, path, model.meshCount, new_mesh->vertexCount, new_mesh->triangleCount);

            result.mesh_keys[0] = (MeshKey){ .idx = idx };
            result.meshes[0]    = new_mesh;
        }
    }

    UnloadModel(model);

    log_debug("Loaded Model: path = [%s]; mesh_num = [%d]", path, result.mesh_num);
    return result;
}

INTERNAL Texture* texture_get(TextureKey key) {
    if (key.idx < 0 || key.idx >= graphics_asset_sys.texture_len) {
        log_error("texture_get(): key idx out of bounds -> stub: key = [%d]", key.idx);
        return &graphics_asset_sys.textures[0];
    }
    return &graphics_asset_sys.textures[key.idx];
}

INTERNAL Shader* shader_get(ShaderKey key) {
    if (key.idx < 0 || key.idx >= graphics_asset_sys.shader_len) {
        log_error("shader_get(): key idx out of bounds -> stub: key = [%d]", key.idx);
        return &graphics_asset_sys.shaders[0];
    }
    return &graphics_asset_sys.shaders[key.idx];
}

INTERNAL Material* material_get(MaterialKey key) {
    if (key.idx < 0 || key.idx >= graphics_asset_sys.material_len) {
        log_error("material_get(): key idx out of bounds -> stub: key = [%d]", key.idx);
        return &graphics_asset_sys.materials[0];
    }
    return &graphics_asset_sys.materials[key.idx];
}

INTERNAL Mesh* mesh_get(MeshKey key) {
    if (key.idx < 0 || key.idx >= graphics_asset_sys.mesh_len) {
        log_error("mesh_get(): key idx out of bounds -> stub: key = [%d]", key.idx);
        return &graphics_asset_sys.meshes[0];
    }
    return &graphics_asset_sys.meshes[key.idx];
}

INLINE Texture*  TEXTURE_STUB()      { return texture_get(TEXTURE_STUB_KEY); }
INLINE Texture*  TEXTURE_DEFAULT()   { return texture_get(TEXTURE_DEFAULT_KEY); }

INLINE Shader*   SHADER_STUB()       { return shader_get(SHADER_STUB_KEY); }
INLINE Shader*   SHADER_DEFAULT()    { return shader_get(SHADER_DEFAULT_KEY); }

INLINE Material* MATERIAL_STUB()     { return material_get(MATERIAL_STUB_KEY); }
INLINE Material* MATERIAL_DEFAULT()  { return material_get(MATERIAL_DEFAULT_KEY); }

INLINE Mesh*     MESH_STUB()         { return mesh_get(MESH_STUB_KEY); }
INLINE Mesh*     MESH_CUBE()         { return mesh_get(MESH_CUBE_KEY); }
INLINE Mesh*     MESH_SPHERE()       { return mesh_get(MESH_SPHERE_KEY); }
INLINE Mesh*     MESH_PLANE()        { return mesh_get(MESH_PLANE_KEY); }
INLINE Mesh*     MESH_CYLINDER()     { return mesh_get(MESH_CYLINDER_KEY); }
INLINE Mesh*     MESH_CONE()         { return mesh_get(MESH_CONE_KEY); }
INLINE Mesh*     MESH_TORUS()        { return mesh_get(MESH_TORUS_KEY); }
INLINE Mesh*     MESH_HEMISPHERE()   { return mesh_get(MESH_HEMISPHERE_KEY); }

#endif
