#ifndef ENGINE_GRAPHICS_OBJECT_H
#define ENGINE_GRAPHICS_OBJECT_H

#include "asset.h"
#include "../checkpoint/checkpoint.h"

typedef struct {
    union {
        u64 raw;
        struct {
            i32 idx;
            i8  validate;
            u8  _reserve[3];
        };
    };
} ObjectKey;

#define OBJECT_STUB_KEY ((ObjectKey){ .idx = 0, .validate = 0 })

typedef struct {
    i32         idx;
    i8          validate;

    MeshKey     mesh_key;
    MaterialKey material_key;

    Mesh        mesh;
    Material    material;

    Vector3     pos;
    Quaternion  rot;
    Vector3     scale;

    Vector3     last_tick_pos;
    Quaternion  last_tick_rot;

    Vector3     frame_pos;
    Quaternion  frame_rot;
} Object;

typedef struct {
    MeshKey     mesh_key;
    MaterialKey material_key;
    Vector3     pos;
    Quaternion  rot;
    Vector3     scale;
} ObjectDesc;

typedef struct {
    Object* data_buf;
    i32*    flag_buf;       // < 0: alive; >= 0: freelist next idx
    i8*     validate_buf;
    i32     cap;
    i32     len;
    i32     freelist_head;
    i32     max_idx;
} ObjectPool;

typedef struct {
    ObjectPool  object_pool;
    i32         object_num;
} ObjectSys;

GLOBAL ObjectSys object_sys;

INTERNAL void object_pool_init(ObjectPool* pool, Arena* arena, i32 cap) {
    assert(pool != NULL);
    assert(arena != NULL);
    assert(cap > 1);

    pool->data_buf      = (Object*)arena_alloc(arena, sizeof(Object) * cap);
    pool->flag_buf      = (i32*)arena_alloc(arena, sizeof(i32) * cap);
    pool->validate_buf  = (i8*)arena_alloc(arena, sizeof(i8) * cap);
    pool->cap           = cap;
    pool->len           = 0;
    pool->freelist_head = 1;
    pool->max_idx       = 1;

    mem_zero(pool->data_buf,     sizeof(Object) * cap);
    mem_zero(pool->validate_buf, sizeof(i8) * cap);

    // stub
    pool->flag_buf[0] = -1;
    for (i32 i = 1; i < cap - 1; i++) {
        pool->flag_buf[i] = i + 1;
    }
    pool->flag_buf[cap - 1] = 0;
}

INTERNAL ObjectKey object_pool_create(ObjectPool* pool, Object** out_instance) {
    if (pool->freelist_head == 0) {
        log_error("object_pool_create: Pool is full (cap = %d)", pool->cap);
        if (out_instance != NULL) { *out_instance = &pool->data_buf[0]; }
        return OBJECT_STUB_KEY;
    }

    i32 idx = pool->freelist_head;
    pool->freelist_head = pool->flag_buf[idx];
    pool->flag_buf[idx] = -1;
    pool->validate_buf[idx]++;
    if (pool->validate_buf[idx] == 0) { pool->validate_buf[idx] = 1; }

    pool->len++;
    if (idx >= pool->max_idx) { pool->max_idx = idx + 1; }

    Object* obj = &pool->data_buf[idx];
    mem_zero(obj, sizeof(Object));
    obj->idx      = idx;
    obj->validate = pool->validate_buf[idx];

    if (out_instance != NULL) { *out_instance = obj; }
    return (ObjectKey){ .idx = idx, .validate = obj->validate };
}

INTERNAL bool object_pool_is_alive(ObjectPool* pool, ObjectKey key) {
    if (key.idx <= 0 || key.idx >= pool->cap) { return false; }
    if (pool->flag_buf[key.idx] >= 0)         { return false; }
    return pool->validate_buf[key.idx] == key.validate;
}

INTERNAL Object* object_pool_get(ObjectPool* pool, ObjectKey key) {
    if (!object_pool_is_alive(pool, key)) {
        log_error("object_pool_get: Invalid key [%d:%d] -> stub", key.idx, key.validate);
        return &pool->data_buf[0];
    }
    return &pool->data_buf[key.idx];
}

INTERNAL bool object_pool_destroy(ObjectPool* pool, ObjectKey key) {
    if (!object_pool_is_alive(pool, key)) {
        log_error("object_pool_destroy: Invalid key [%d:%d]", key.idx, key.validate);
        return false;
    }

    pool->flag_buf[key.idx] = pool->freelist_head;
    pool->freelist_head     = key.idx;
    pool->len--;
    mem_zero(&pool->data_buf[key.idx], sizeof(Object));
    return true;
}

INTERNAL bool object_pool_iterate(ObjectPool* pool, i32* iter_idx, Object** r_instance, ObjectKey* r_key) {
    assert(iter_idx != NULL);

    if (*iter_idx <= 0) { *iter_idx = 1; }
    while (*iter_idx < pool->max_idx) {
        i32 idx = *iter_idx;
        (*iter_idx)++;

        if (pool->flag_buf[idx] < 0) {
            if (r_instance != NULL) { *r_instance = &pool->data_buf[idx]; }
            if (r_key != NULL) {
                *r_key = (ObjectKey){ .idx = idx, .validate = pool->validate_buf[idx] };
            }
            return true;
        }
    }
    return false;
}

INTERNAL void object_sys_init(i32 object_cap) {
    object_pool_init(&object_sys.object_pool, &omni_arena, object_cap);
    object_sys.object_num = 0;

    // only scalar pool state is checkpointed; buffers and pointers are rebuilt on init
    checkpoint_register("object_len",      &object_sys.object_pool.len,           sizeof(i32), sizeof(i32), 0);
    checkpoint_register("object_freelist", &object_sys.object_pool.freelist_head, sizeof(i32), sizeof(i32), 0);
    checkpoint_register("object_max_idx",  &object_sys.object_pool.max_idx,       sizeof(i32), sizeof(i32), 0);
    checkpoint_register("object_num",      &object_sys.object_num,                sizeof(i32), sizeof(i32), 0);
    checkpoint_register("object_data",     object_sys.object_pool.data_buf,       sizeof(Object) * object_cap, sizeof(Object), 0);
    checkpoint_register("object_flag",     object_sys.object_pool.flag_buf,       sizeof(i32) * object_cap,    sizeof(i32),    0);
    checkpoint_register("object_validate", object_sys.object_pool.validate_buf,   sizeof(i8) * object_cap,     sizeof(i8),     0);
}

INTERNAL ObjectKey object_create(ObjectDesc* desc, Object** out_object) {
    Object* new_object;
    ObjectKey key = object_pool_create(&object_sys.object_pool, &new_object);
    if (key.idx == 0) {
        if (out_object != NULL) { *out_object = new_object; }
        return key;
    }

    new_object->mesh_key      = desc->mesh_key;
    new_object->material_key  = desc->material_key;
    new_object->mesh          = *mesh_get(desc->mesh_key);
    new_object->material      = *material_get(desc->material_key);
    new_object->pos           = new_object->last_tick_pos = new_object->frame_pos = desc->pos;
    new_object->rot           = new_object->last_tick_rot = new_object->frame_rot = desc->rot;
    new_object->scale         = desc->scale;

    object_sys.object_num++;

    if (out_object != NULL) { *out_object = new_object; }

    log_debug("Created Object [%d:%d]: mesh_key = [%d]; material_key = [%d]; pos = [%v]; rot = [%q]; scale = [%v]",
              key.idx, key.validate,
              desc->mesh_key.idx, desc->material_key.idx,
              &new_object->pos, &new_object->rot, &new_object->scale);

    return key;
}

INLINE bool object_destroy(ObjectKey key) {
    bool res = object_pool_destroy(&object_sys.object_pool, key);
    if (res) { object_sys.object_num--; }
    return res;
}

INLINE Object* object_get(ObjectKey key)      { return object_pool_get(&object_sys.object_pool, key); }
INLINE bool    object_is_alive(ObjectKey key) { return object_pool_is_alive(&object_sys.object_pool, key); }

INTERNAL void object_sys_rebind_assets(void) {
    i32 _pool_idx = 0;
    Object* iter_object;
    while (object_pool_iterate(&object_sys.object_pool, &_pool_idx, &iter_object, NULL)) {
        // GPU ids and asset pointers are process-local, re-resolve them from the saved keys
        iter_object->mesh     = *mesh_get(iter_object->mesh_key);
        iter_object->material = *material_get(iter_object->material_key);
    }
}

INTERNAL void object_update_frame() {
    i32 _pool_idx = 0;
    Object* iter_object;
    while (object_pool_iterate(&object_sys.object_pool, &_pool_idx, &iter_object, NULL)) {
        iter_object->frame_pos = Vector3Lerp(iter_object->last_tick_pos, iter_object->pos, interpolate_alpha);
        iter_object->frame_rot = QuaternionSlerp(iter_object->last_tick_rot, iter_object->rot, interpolate_alpha);
    }
}

INTERNAL void object_update_tick() {
    i32 _pool_idx = 0;
    Object* iter_object;
    while (object_pool_iterate(&object_sys.object_pool, &_pool_idx, &iter_object, NULL)) {
        iter_object->last_tick_pos = iter_object->pos;
        iter_object->last_tick_rot = iter_object->rot;
    }
}

#endif
