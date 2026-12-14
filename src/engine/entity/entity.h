#ifndef ENGINE_ENTITY_ENTITY_H
#define ENGINE_ENTITY_ENTITY_H

#include "../graphics/object.h"
#include "def.h"
#include "action.h"
#include "effect.h"

#define ENTITY_CAP_DEFAULT  4096
#define ENTITY_DATA_U64_LEN 16

typedef struct Entity Entity;
typedef void (*EntityUpdateFunc)(Entity* entity);

typedef struct {
    ObjectKey   object_key;
    Vector3     local_pos;
    Quaternion  local_rot;
    Vector3     local_scale;
} AttachedObject;

typedef struct {
    EntityKey       owner_key;

    AttachedObject* list;
    i32             len;
    i32             cap;
} EntityAttachedObjectHolder;

struct Entity {
    i32                         idx;
    i8                          validate;

    bool                        is_already_destroyed;

    i32                         type;

    ObjectKey                   object_key;

    EffectHolder                effect_holder;
    EntityAttachedObjectHolder  attach_object_holder;

    Vector3                     pos;
    Quaternion                  rot;
    Vector3                     scale;

    Vector3                     last_tick_pos;
    Quaternion                  last_tick_rot;

    EntityUpdateFunc            func_update;

    // state
    i32                         state;
    i32                         last_state;
    bool                        manual_state_trigger;

    // data
    u64                         data[ENTITY_DATA_U64_LEN];
};

typedef struct {
    i32                 type;
    bool                has_object;
    ObjectDesc          object_desc;
    EntityUpdateFunc    func_update;
} EntityDesc;

typedef struct {
    Entity* data_buf;
    i32*    flag_buf;       // < 0: alive; >= 0: freelist next idx
    i8*     validate_buf;
    i32     cap;
    i32     len;
    i32     freelist_head;
    i32     max_idx;
} EntityPool;

typedef struct {
    EntityPool  entity_pool;
    i32         entity_num;
} EntitySys;

GLOBAL EntitySys entity_sys;

// pool
INTERNAL void entity_pool_init(EntityPool* pool, Arena* arena, i32 cap) {
    assert(pool != NULL);
    assert(arena != NULL);
    assert(cap > 1);

    pool->data_buf      = (Entity*)arena_alloc(arena, sizeof(Entity) * cap);
    pool->flag_buf      = (i32*)arena_alloc(arena, sizeof(i32) * cap);
    pool->validate_buf  = (i8*)arena_alloc(arena, sizeof(i8) * cap);
    pool->cap           = cap;
    pool->len           = 0;
    pool->freelist_head = 1;
    pool->max_idx       = 1;

    mem_zero(pool->data_buf,     sizeof(Entity) * cap);
    mem_zero(pool->validate_buf, sizeof(i8) * cap);

    // stub
    pool->flag_buf[0] = -1;
    for (i32 i = 1; i < cap - 1; i++) {
        pool->flag_buf[i] = i + 1;
    }
    pool->flag_buf[cap - 1] = 0;
}

INTERNAL EntityKey entity_pool_create(EntityPool* pool, Entity** out_instance) {
    if (pool->freelist_head == 0) {
        log_error("entity_pool_create: Pool is full (cap = %d)", pool->cap);
        if (out_instance != NULL) { *out_instance = &pool->data_buf[0]; }
        return ENTITY_STUB_KEY;
    }

    i32 idx = pool->freelist_head;
    pool->freelist_head = pool->flag_buf[idx];
    pool->flag_buf[idx] = -1;
    pool->validate_buf[idx]++;
    if (pool->validate_buf[idx] == 0) { pool->validate_buf[idx] = 1; }

    pool->len++;
    if (idx >= pool->max_idx) { pool->max_idx = idx + 1; }

    Entity* entity = &pool->data_buf[idx];
    mem_zero(entity, sizeof(Entity));
    entity->idx      = idx;
    entity->validate = pool->validate_buf[idx];

    if (out_instance != NULL) { *out_instance = entity; }
    return (EntityKey){ .idx = idx, .validate = entity->validate };
}

INTERNAL bool entity_pool_is_alive(EntityPool* pool, EntityKey key) {
    if (key.idx <= 0 || key.idx >= pool->cap) { return false; }
    if (pool->flag_buf[key.idx] >= 0)         { return false; }
    return pool->validate_buf[key.idx] == key.validate;
}

INTERNAL Entity* entity_pool_get(EntityPool* pool, EntityKey key) {
    if (!entity_pool_is_alive(pool, key)) {
        log_error("entity_pool_get: Invalid key [%d:%d] -> stub", key.idx, key.validate);
        return &pool->data_buf[0];
    }
    return &pool->data_buf[key.idx];
}

INTERNAL bool entity_pool_destroy(EntityPool* pool, EntityKey key) {
    if (!entity_pool_is_alive(pool, key)) {
        log_error("entity_pool_destroy: Invalid key [%d:%d]", key.idx, key.validate);
        return false;
    }

    pool->flag_buf[key.idx] = pool->freelist_head;
    pool->freelist_head     = key.idx;
    pool->len--;
    mem_zero(&pool->data_buf[key.idx], sizeof(Entity));
    return true;
}

INTERNAL bool entity_pool_iterate(EntityPool* pool, i32* iter_idx, Entity** r_instance, EntityKey* r_key) {
    assert(iter_idx != NULL);

    if (*iter_idx <= 0) { *iter_idx = 1; }
    while (*iter_idx < pool->max_idx) {
        i32 idx = *iter_idx;
        (*iter_idx)++;

        if (pool->flag_buf[idx] < 0) {
            if (r_instance != NULL) { *r_instance = &pool->data_buf[idx]; }
            if (r_key != NULL) {
                *r_key = (EntityKey){ .idx = idx, .validate = pool->validate_buf[idx] };
            }
            return true;
        }
    }
    return false;
}

// sys
INTERNAL void entity_sys_init(i32 entity_cap) {
    entity_pool_init(&entity_sys.entity_pool, &omni_arena, entity_cap);
    entity_sys.entity_num = 0;

    // only scalar pool state is checkpointed; buffers and pointers are rebuilt on init
    checkpoint_register("entity_len",      &entity_sys.entity_pool.len,           sizeof(i32), sizeof(i32), 0);
    checkpoint_register("entity_freelist", &entity_sys.entity_pool.freelist_head, sizeof(i32), sizeof(i32), 0);
    checkpoint_register("entity_max_idx",  &entity_sys.entity_pool.max_idx,       sizeof(i32), sizeof(i32), 0);
    checkpoint_register("entity_num",      &entity_sys.entity_num,                sizeof(i32), sizeof(i32), 0);
    checkpoint_register("entity_data",     entity_sys.entity_pool.data_buf,       sizeof(Entity) * entity_cap, sizeof(Entity), 0);
    checkpoint_register("entity_flag",     entity_sys.entity_pool.flag_buf,       sizeof(i32) * entity_cap,    sizeof(i32),    0);
    checkpoint_register("entity_validate", entity_sys.entity_pool.validate_buf,   sizeof(i8) * entity_cap,     sizeof(i8),     0);
}

INLINE Entity* entity_get(EntityKey key)      { return entity_pool_get(&entity_sys.entity_pool, key); }
INLINE bool    entity_is_alive(EntityKey key) { return entity_pool_is_alive(&entity_sys.entity_pool, key); }

// state
INLINE void entity_switch_state(Entity* entity, i32 state) {
    assert(entity != NULL);
    entity->state                = state;
    entity->manual_state_trigger = true;
}

INLINE bool entity_is_state_just_changed(const Entity* entity) {
    assert(entity != NULL);
    return entity->manual_state_trigger || (entity->state != entity->last_state);
}

INLINE bool entity_is_state_trigger(const Entity* entity, i32 state) {
    assert(entity != NULL);
    return entity->state == state && entity_is_state_just_changed(entity);
}

INLINE void entity_last_update_state(Entity* entity) {
    assert(entity != NULL);
    entity->manual_state_trigger = false;
    entity->last_state           = entity->state;
}

// attach object
INTERNAL void entity_attach_object_holder_init(EntityAttachedObjectHolder* holder, EntityKey owner_key) {
    assert(holder != NULL);

    mem_zero(holder, sizeof(EntityAttachedObjectHolder));
    holder->owner_key = owner_key;
}

INTERNAL AttachedObject* entity_attach_object_create(EntityAttachedObjectHolder* holder, ObjectDesc* desc) {
    assert(holder != NULL);
    assert(desc != NULL);

    if (holder->len >= holder->cap) {
        i32 new_cap = (holder->cap > 0) ? (holder->cap * 2) : 4;
        AttachedObject* new_list = (AttachedObject*)arena_alloc(tick_arena_ptr, sizeof(AttachedObject) * new_cap);
        if (holder->list != NULL && holder->len > 0) {
            mem_copy(new_list, holder->list, sizeof(AttachedObject) * holder->len);
        }
        holder->list = new_list;
        holder->cap  = new_cap;
    }

    ObjectKey obj_key = object_create(desc, NULL);
    i32 idx = holder->len;
    holder->list[idx] = (AttachedObject){
        .object_key  = obj_key,
        .local_pos   = Vector3Zero(),
        .local_rot   = QuaternionIdentity(),
        .local_scale = Vector3One(),
    };
    holder->len++;

    log_debug("Attached Object [%d:%d] to Entity [%d:%d]",
              obj_key.idx, obj_key.validate, holder->owner_key.idx, holder->owner_key.validate);

    return &holder->list[idx];
}

INTERNAL bool entity_attach_object_destroy(EntityAttachedObjectHolder* holder, ObjectKey object_key) {
    assert(holder != NULL);

    object_destroy(object_key);

    i32 idx = -1;
    for (i32 i = 0; i < holder->len; i++) {
        if (holder->list[i].object_key.raw == object_key.raw) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        log_error("entity_attach_object_destroy: Entity [%d:%d] does not have Object [%d:%d]",
                  holder->owner_key.idx, holder->owner_key.validate, object_key.idx, object_key.validate);
        return false;
    }

    for (i32 i = idx; i < holder->len - 1; i++) {
        holder->list[i] = holder->list[i + 1];
    }

    holder->len--;
    if (holder->len == 0) { holder->list = NULL; }

    log_debug("Destroyed Attached Object [%d:%d] of Entity [%d:%d]",
              object_key.idx, object_key.validate, holder->owner_key.idx, holder->owner_key.validate);

    return true;
}

INTERNAL void entity_attach_object_destroy_all(EntityAttachedObjectHolder* holder) {
    assert(holder != NULL);

    for (i32 i = 0; i < holder->len; i++) {
        object_destroy(holder->list[i].object_key);
    }

    holder->list = NULL;
    holder->cap  = 0;
    holder->len  = 0;
}

INTERNAL void entity_attach_object_holder_update(EntityAttachedObjectHolder* holder) {
    assert(holder != NULL);
    if (holder->list == NULL || holder->len == 0) { return; }

    // tick_arena_ptr is double-buffered and reset each tick; copy forward to keep list alive
    i32 new_cap = holder->len + 4;
    AttachedObject* new_list = (AttachedObject*)arena_alloc(tick_arena_ptr, sizeof(AttachedObject) * new_cap);
    mem_copy(new_list, holder->list, sizeof(AttachedObject) * holder->len);
    holder->list = new_list;
    holder->cap  = new_cap;

    Entity* owner = entity_get(holder->owner_key);
    for (i32 i = 0; i < holder->len; i++) {
        AttachedObject attached = holder->list[i];
        Object* obj = object_get(attached.object_key);
        obj->pos   = Vector3Add(owner->pos, attached.local_pos);
        obj->rot   = QuaternionMultiply(owner->rot, attached.local_rot);
        obj->scale = Vector3Multiply(owner->scale, attached.local_scale);
    }
}

INTERNAL bool _entity_attach_holder_list_valid(EntityAttachedObjectHolder* holder) {
    assert(holder != NULL);
    if (holder->list == NULL || holder->len == 0) { return true; }

    usize list_size = sizeof(AttachedObject) * (usize)holder->len;
    uptr  list_addr = (uptr)holder->list;
    for (i32 i = 0; i < 2; i++) {
        uptr start = (uptr)tick_arena_buf[i].buf;
        uptr end   = start + tick_arena_buf[i].size;
        if (list_addr >= start && list_addr + list_size <= end) { return true; }
    }
    return false;
}

INTERNAL void entity_sys_repair_holders(void) {
    i32 _pool_idx = 0;
    Entity* iter_entity;
    while (entity_pool_iterate(&entity_sys.entity_pool, &_pool_idx, &iter_entity, NULL)) {
        // attach lists live in the tick arena, a restored pointer is only valid in the same process
        if (!_entity_attach_holder_list_valid(&iter_entity->attach_object_holder)) {
            iter_entity->attach_object_holder.list = NULL;
            iter_entity->attach_object_holder.len  = 0;
            iter_entity->attach_object_holder.cap  = 0;
        }
    }
}

// entity
INTERNAL EntityKey entity_create(EntityDesc* desc, Entity** out_entity) {
    assert(desc != NULL);

    Entity* new_entity;
    EntityKey key = entity_pool_create(&entity_sys.entity_pool, &new_entity);
    if (key.idx == 0) {
        if (out_entity != NULL) { *out_entity = new_entity; }
        return key;
    }

    new_entity->type        = desc->type;
    new_entity->pos         = new_entity->last_tick_pos = desc->object_desc.pos;
    new_entity->rot         = new_entity->last_tick_rot = desc->object_desc.rot;
    new_entity->scale       = desc->object_desc.scale;
    new_entity->func_update = desc->func_update;

    if (desc->has_object) {
        new_entity->object_key = object_create(&desc->object_desc, NULL);
    } else {
        new_entity->object_key = OBJECT_STUB_KEY;
    }

    effect_holder_init(&new_entity->effect_holder, key);
    entity_attach_object_holder_init(&new_entity->attach_object_holder, key);

    entity_sys.entity_num++;

    if (out_entity != NULL) { *out_entity = new_entity; }

    log_debug("Created Entity [%d:%d]: type = [%d]; Object = [%d:%d]",
              key.idx, key.validate, desc->type,
              new_entity->object_key.idx, new_entity->object_key.validate);

    return key;
}

INTERNAL bool entity_destroy(EntityKey key) {
    if (!entity_is_alive(key)) {
        log_error("entity_destroy: Invalid key [%d:%d]", key.idx, key.validate);
        return false;
    }

    Entity* entity = entity_get(key);
    entity->is_already_destroyed = true;

    log_debug("Destroyed Entity [%d:%d]", key.idx, key.validate);
    return true;
}

// update
INTERNAL void entity_update_tick() {
    i32 _pool_idx = 0;
    Entity* iter_entity;
    while (entity_pool_iterate(&entity_sys.entity_pool, &_pool_idx, &iter_entity, NULL)) {
        iter_entity->last_tick_pos = iter_entity->pos;
        iter_entity->last_tick_rot = iter_entity->rot;
    }
}

INTERNAL void entity_update_frame() {
    i32 _pool_idx = 0;
    Entity* iter_entity;
    while (entity_pool_iterate(&entity_sys.entity_pool, &_pool_idx, &iter_entity, NULL)) {
        if (!object_is_alive(iter_entity->object_key)) { continue; }

        Object* obj = object_get(iter_entity->object_key);
        obj->pos   = iter_entity->pos;
        obj->rot   = iter_entity->rot;
        obj->scale = iter_entity->scale;

        if (engine_mode == ENGINE_MODE_PLAY) {
            obj->frame_pos = Vector3Lerp(iter_entity->last_tick_pos, iter_entity->pos, interpolate_alpha);
            obj->frame_rot = QuaternionSlerp(iter_entity->last_tick_rot, iter_entity->rot, interpolate_alpha);
        } else {
            obj->frame_pos = iter_entity->pos;
            obj->frame_rot = iter_entity->rot;
        }
    }
}

INTERNAL void entity_sys_update_tick() {
    i32 _pool_idx = 0;
    Entity* iter_entity;
    EntityKey key;
    while (entity_pool_iterate(&entity_sys.entity_pool, &_pool_idx, &iter_entity, &key)) {
        // actual destroy destroyed entity
        if (iter_entity->is_already_destroyed) {
            effect_holder_destroy_all(&iter_entity->effect_holder);
            entity_attach_object_destroy_all(&iter_entity->attach_object_holder);

            if (object_is_alive(iter_entity->object_key)) {
                object_destroy(iter_entity->object_key);
            }

            if (entity_pool_destroy(&entity_sys.entity_pool, key)) {
                entity_sys.entity_num--;
            }
            continue;
        }

        if (iter_entity->func_update != NULL) { iter_entity->func_update(iter_entity); }
        entity_last_update_state(iter_entity);

        entity_attach_object_holder_update(&iter_entity->attach_object_holder);

        if (object_is_alive(iter_entity->object_key)) {
            Object* obj = object_get(iter_entity->object_key);
            obj->pos   = iter_entity->pos;
            obj->rot   = iter_entity->rot;
            obj->scale = iter_entity->scale;
        }
    }
}

INTERNAL void effect_sys_update_tick() {
    i32 _pool_idx = 0;
    Effect* iter_effect;
    EffectKey key;
    while (effect_pool_iterate(&effect_sys.effect_pool, &_pool_idx, &iter_effect, &key)) {
        if (iter_effect->is_already_destroyed) {
            if (entity_is_alive(iter_effect->owner_key)) {
                Entity* owner = entity_get(iter_effect->owner_key);
                effect_holder_destroy(&owner->effect_holder, key);
            } else {
                effect_destroy_raw(key);
            }
            continue;
        }

        if (effect_sys.resolve_func != NULL) { effect_sys.resolve_func(iter_effect); }
    }
}

INTERNAL void action_sys_update_tick() {
    for (i32 i = 0; i < action_sys.action_len; i++) {
        Action* action = &action_sys.action_list[i];

        if (!entity_is_alive(action->to_key)) { continue; }
        Entity* to_entity = entity_get(action->to_key);
        if (to_entity->is_already_destroyed) { continue; }

        if (action_sys.resolve_func != NULL) { action_sys.resolve_func(action); }
    }

    action_sys.action_len = 0;
}

#endif
