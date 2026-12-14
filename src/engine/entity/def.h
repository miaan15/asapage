#ifndef ENGINE_ENTITY_DEF_H
#define ENGINE_ENTITY_DEF_H

#include "../core/internal.h"

typedef struct {
    union {
        u64 raw;
        struct {
            i32 idx;
            i8  validate;
            u8  _reserve[3];
        };
    };
} EntityKey;

#define ENTITY_STUB_KEY ((EntityKey){ .idx = 0, .validate = 0 })

#endif
