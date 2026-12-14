#ifndef ENGINE_ENTITY_EFFECT_H
#define ENGINE_ENTITY_EFFECT_H

#include "def.h"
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
} EffectKey;

#define EFFECT_STUB_KEY     ((EffectKey){ .idx = 0, .validate = 0 })

#define EFFECT_CAP_DEFAULT  4096
#define EFFECT_BITMASK_NUM  4 // maximum = 128

typedef struct {
    i32         idx;
    i8          validate;

    bool        is_already_destroyed;

    i32         type;

    EntityKey   owner_key;
    EffectKey   next_in_holder;
    EffectKey   pre_in_holder;

    // data
    i64         data[8];
} Effect;

typedef struct {
    EntityKey   owner_key;

    EffectKey   head_key;
    i32         len;

    u32         type_contained_bitmask[EFFECT_BITMASK_NUM];          // maximum = 128
    u32         type_contained_multiple_bitmask[EFFECT_BITMASK_NUM]; // maximum = 128
} EffectHolder;

typedef struct {
    Effect* data_buf;
    i32*    flag_buf;       // < 0: alive; >= 0: freelist next idx
    i8*     validate_buf;
    i32     cap;
    i32     len;
    i32     freelist_head;
    i32     max_idx;
} EffectPool;

typedef void (*EffectResolveFunc)(Effect* effect);

typedef struct {
    EffectPool          effect_pool;
    i32                 effect_num;
    EffectResolveFunc   resolve_func;
} EffectSys;

GLOBAL EffectSys effect_sys;

// pool
INTERNAL void effect_pool_init(EffectPool* pool, Arena* arena, i32 cap) {
    assert(pool != NULL);
    assert(arena != NULL);
    assert(cap > 1);

    pool->data_buf      = (Effect*)arena_alloc(arena, sizeof(Effect) * cap);
    pool->flag_buf      = (i32*)arena_alloc(arena, sizeof(i32) * cap);
    pool->validate_buf  = (i8*)arena_alloc(arena, sizeof(i8) * cap);
    pool->cap           = cap;
    pool->len           = 0;
    pool->freelist_head = 1;
    pool->max_idx       = 1;

    mem_zero(pool->data_buf,     sizeof(Effect) * cap);
    mem_zero(pool->validate_buf, sizeof(i8) * cap);

    // stub
    pool->flag_buf[0] = -1;
    for (i32 i = 1; i < cap - 1; i++) {
        pool->flag_buf[i] = i + 1;
    }
    pool->flag_buf[cap - 1] = 0;
}

INTERNAL EffectKey effect_pool_create(EffectPool* pool, Effect** out_instance) {
    if (pool->freelist_head == 0) {
        log_error("effect_pool_create: Pool is full (cap = %d)", pool->cap);
        if (out_instance != NULL) { *out_instance = &pool->data_buf[0]; }
        return EFFECT_STUB_KEY;
    }

    i32 idx = pool->freelist_head;
    pool->freelist_head = pool->flag_buf[idx];
    pool->flag_buf[idx] = -1;
    pool->validate_buf[idx]++;
    if (pool->validate_buf[idx] == 0) { pool->validate_buf[idx] = 1; }

    pool->len++;
    if (idx >= pool->max_idx) { pool->max_idx = idx + 1; }

    Effect* effect = &pool->data_buf[idx];
    mem_zero(effect, sizeof(Effect));
    effect->idx      = idx;
    effect->validate = pool->validate_buf[idx];

    if (out_instance != NULL) { *out_instance = effect; }
    return (EffectKey){ .idx = idx, .validate = effect->validate };
}

INTERNAL bool effect_pool_is_alive(EffectPool* pool, EffectKey key) {
    if (key.idx <= 0 || key.idx >= pool->cap) { return false; }
    if (pool->flag_buf[key.idx] >= 0)         { return false; }
    return pool->validate_buf[key.idx] == key.validate;
}

INTERNAL Effect* effect_pool_get(EffectPool* pool, EffectKey key) {
    if (!effect_pool_is_alive(pool, key)) {
        log_error("effect_pool_get: Invalid key [%d:%d] -> stub", key.idx, key.validate);
        return &pool->data_buf[0];
    }
    return &pool->data_buf[key.idx];
}

INTERNAL bool effect_pool_destroy(EffectPool* pool, EffectKey key) {
    if (!effect_pool_is_alive(pool, key)) {
        log_error("effect_pool_destroy: Invalid key [%d:%d]", key.idx, key.validate);
        return false;
    }

    pool->flag_buf[key.idx] = pool->freelist_head;
    pool->freelist_head     = key.idx;
    pool->len--;
    mem_zero(&pool->data_buf[key.idx], sizeof(Effect));
    return true;
}

INTERNAL bool effect_pool_iterate(EffectPool* pool, i32* iter_idx, Effect** r_instance, EffectKey* r_key) {
    assert(iter_idx != NULL);

    if (*iter_idx <= 0) { *iter_idx = 1; }
    while (*iter_idx < pool->max_idx) {
        i32 idx = *iter_idx;
        (*iter_idx)++;

        if (pool->flag_buf[idx] < 0) {
            if (r_instance != NULL) { *r_instance = &pool->data_buf[idx]; }
            if (r_key != NULL) {
                *r_key = (EffectKey){ .idx = idx, .validate = pool->validate_buf[idx] };
            }
            return true;
        }
    }
    return false;
}

// helper
INTERNAL void _effect_set_bitmask(u32* bitmask, i32 i, i32 v) {
    assert(bitmask != NULL);
    if (i < 0) { return; }

    i32 idx = i / 32;
    i32 bit = i % 32;
    if (idx >= EFFECT_BITMASK_NUM) { return; }

    if (v != 0) {
        bitmask[idx] |= (1u << bit);
    } else {
        bitmask[idx] &= ~(1u << bit);
    }
}

INTERNAL i32 _effect_get_bitmask(const u32* bitmask, i32 i) {
    assert(bitmask != NULL);
    if (i < 0) { return 0; }

    i32 idx = i / 32;
    i32 bit = i % 32;
    if (idx >= EFFECT_BITMASK_NUM) { return 0; }

    return (i32)((bitmask[idx] >> bit) & 1u);
}

// sys
INTERNAL void effect_sys_init(i32 effect_cap) {
    effect_pool_init(&effect_sys.effect_pool, &omni_arena, effect_cap);
    effect_sys.effect_num   = 0;
    effect_sys.resolve_func = NULL;

    // only scalar pool state is checkpointed; buffers and pointers are rebuilt on init
    checkpoint_register("effect_len",      &effect_sys.effect_pool.len,           sizeof(i32), sizeof(i32), 0);
    checkpoint_register("effect_freelist", &effect_sys.effect_pool.freelist_head, sizeof(i32), sizeof(i32), 0);
    checkpoint_register("effect_max_idx",  &effect_sys.effect_pool.max_idx,       sizeof(i32), sizeof(i32), 0);
    checkpoint_register("effect_num",      &effect_sys.effect_num,                sizeof(i32), sizeof(i32), 0);
    checkpoint_register("effect_data",     effect_sys.effect_pool.data_buf,       sizeof(Effect) * effect_cap, sizeof(Effect), 0);
    checkpoint_register("effect_flag",     effect_sys.effect_pool.flag_buf,       sizeof(i32) * effect_cap,    sizeof(i32),    0);
    checkpoint_register("effect_validate", effect_sys.effect_pool.validate_buf,   sizeof(i8) * effect_cap,     sizeof(i8),     0);
}

INLINE void effect_sys_set_resolve_func(EffectResolveFunc resolve_func) {
    effect_sys.resolve_func = resolve_func;
}

INLINE Effect* effect_get(EffectKey key)      { return effect_pool_get(&effect_sys.effect_pool, key); }
INLINE bool    effect_is_alive(EffectKey key) { return effect_pool_is_alive(&effect_sys.effect_pool, key); }

INLINE bool effect_destroy_raw(EffectKey key) {
    bool res = effect_pool_destroy(&effect_sys.effect_pool, key);
    if (res) { effect_sys.effect_num--; }
    return res;
}

// holder
INTERNAL void effect_holder_init(EffectHolder* holder, EntityKey owner_key) {
    assert(holder != NULL);

    mem_zero(holder, sizeof(EffectHolder));
    holder->owner_key = owner_key;
}

INTERNAL EffectKey effect_holder_create(EffectHolder* holder, i32 type, Effect** out_effect) {
    assert(holder != NULL);

    Effect* new_effect;
    EffectKey key = effect_pool_create(&effect_sys.effect_pool, &new_effect);
    if (key.idx == 0) {
        if (out_effect != NULL) { *out_effect = new_effect; }
        return key;
    }

    new_effect->type           = type;
    new_effect->owner_key      = holder->owner_key;
    new_effect->next_in_holder = holder->head_key;

    if (effect_is_alive(holder->head_key)) {
        Effect* head_effect = effect_get(holder->head_key);
        head_effect->pre_in_holder = key;
    }

    holder->head_key = key;
    holder->len++;
    effect_sys.effect_num++;

    if (_effect_get_bitmask(holder->type_contained_bitmask, type) != 0) {
        _effect_set_bitmask(holder->type_contained_multiple_bitmask, type, 1);
    }
    _effect_set_bitmask(holder->type_contained_bitmask, type, 1);

    if (out_effect != NULL) { *out_effect = new_effect; }

    log_debug("Created Effect [%d:%d] on Entity [%d:%d]: type = [%d]",
              key.idx, key.validate, holder->owner_key.idx, holder->owner_key.validate, type);

    return key;
}

INTERNAL bool effect_holder_destroy(EffectHolder* holder, EffectKey key) {
    assert(holder != NULL);

    if (!effect_is_alive(key)) { return false; }

    Effect* effect = effect_get(key);
    i32 type = effect->type;

    if (effect_is_alive(effect->pre_in_holder)) {
        Effect* pre_effect = effect_get(effect->pre_in_holder);
        pre_effect->next_in_holder = effect->next_in_holder;
    }

    if (effect_is_alive(effect->next_in_holder)) {
        Effect* next_effect = effect_get(effect->next_in_holder);
        next_effect->pre_in_holder = effect->pre_in_holder;
    }

    if (key.raw == holder->head_key.raw) {
        holder->head_key = effect->next_in_holder;
    }

    holder->len--;

    // if got multiple effect, iterate then count to see how many left
    if (_effect_get_bitmask(holder->type_contained_multiple_bitmask, type) != 0) {
        i32 type_count = 0;
        EffectKey iter_key = holder->head_key;
        while (effect_is_alive(iter_key)) {
            Effect* iter_effect = effect_get(iter_key);
            if (iter_effect->type == type) { type_count++; }
            iter_key = iter_effect->next_in_holder;
        }

        if (type_count == 1) {
            _effect_set_bitmask(holder->type_contained_multiple_bitmask, type, 0);
        }
    } else {
        _effect_set_bitmask(holder->type_contained_bitmask, type, 0);
    }

    effect_destroy_raw(key);

    log_debug("Destroyed Effect [%d:%d] on Entity [%d:%d]: type = [%d]",
              key.idx, key.validate, holder->owner_key.idx, holder->owner_key.validate, type);

    return true;
}

INLINE bool effect_holder_contains_type(const EffectHolder* holder, i32 type) {
    assert(holder != NULL);
    return _effect_get_bitmask(holder->type_contained_bitmask, type) != 0;
}

INTERNAL void effect_holder_destroy_all(EffectHolder* holder) {
    assert(holder != NULL);

    EffectKey iter_key = holder->head_key;
    while (effect_is_alive(iter_key)) {
        Effect* iter_effect = effect_get(iter_key);
        EffectKey next_key = iter_effect->next_in_holder;
        effect_destroy_raw(iter_key);
        iter_key = next_key;
    }

    holder->head_key = EFFECT_STUB_KEY;
    holder->len      = 0;
    mem_zero(holder->type_contained_bitmask,          sizeof(holder->type_contained_bitmask));
    mem_zero(holder->type_contained_multiple_bitmask, sizeof(holder->type_contained_multiple_bitmask));
}

INTERNAL bool effect_holder_iterate(const EffectHolder* holder, EffectKey* iter_key, Effect** out_effect) {
    assert(holder != NULL);
    assert(iter_key != NULL);

    if (holder->len == 0) { return false; }

    if (iter_key->idx == 0) {
        *iter_key = holder->head_key;
    } else if (effect_is_alive(*iter_key)) {
        Effect* cur = effect_get(*iter_key);
        *iter_key = cur->next_in_holder;
    } else {
        return false;
    }

    if (!effect_is_alive(*iter_key)) { return false; }
    if (out_effect != NULL) { *out_effect = effect_get(*iter_key); }
    return true;
}

#endif
