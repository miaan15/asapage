#ifndef ENGINE_ENTITY_ACTION_H
#define ENGINE_ENTITY_ACTION_H

#include "def.h"
#include "../checkpoint/checkpoint.h"

#define ACTION_CAP_DEFAULT  1024
#define ACTION_DATA_I64_LEN 7

typedef struct {
    i32         type;

    EntityKey   from_key;
    EntityKey   to_key;

    i64         data_buf[ACTION_DATA_I64_LEN]; // 56 bytes
} Action;

typedef void (*ActionResolveFunc)(Action* action);

typedef struct {
    Action*             action_list;
    i32                 action_len;
    i32                 action_cap;
    ActionResolveFunc   resolve_func;
} ActionSys;

GLOBAL ActionSys action_sys;

INTERNAL void action_sys_init(i32 action_cap) {
    assert(action_cap > 0);

    action_sys.action_list  = (Action*)omni_arena_alloc(sizeof(Action) * action_cap);
    action_sys.action_cap   = action_cap;
    action_sys.action_len   = 0;
    action_sys.resolve_func = NULL;

    mem_zero(action_sys.action_list, sizeof(Action) * action_cap);

    checkpoint_register("action_sys",  &action_sys,            sizeof(ActionSys),           sizeof(ActionSys), 0);
    checkpoint_register("action_list", action_sys.action_list, sizeof(Action) * action_cap, sizeof(Action),    0);
}

INLINE void action_sys_set_resolve_func(ActionResolveFunc resolve_func) {
    action_sys.resolve_func = resolve_func;
}

INTERNAL void action_create(i32 type, EntityKey from_key, EntityKey to_key, const void* data, usize data_size) {
    if (action_sys.action_len >= action_sys.action_cap) {
        log_error("action_create: Out of capacity (%d/%d)", action_sys.action_len, action_sys.action_cap);
        return;
    }

    i32 idx = action_sys.action_len;
    Action* action = &action_sys.action_list[idx];
    mem_zero(action, sizeof(Action));
    action->type     = type;
    action->from_key = from_key;
    action->to_key   = to_key;

    if (data != NULL && data_size > 0) {
        usize copy_size = data_size;
        if (copy_size > sizeof(action->data_buf)) {
            copy_size = sizeof(action->data_buf);
        }
        mem_copy(&action->data_buf[0], data, copy_size);
    }

    action_sys.action_len++;

    log_debug("Created Action [%d]: type = [%d]; from = [%d:%d]; to = [%d:%d]",
              idx, type, from_key.idx, from_key.validate, to_key.idx, to_key.validate);
}

#endif
