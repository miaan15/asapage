#ifndef CORE_RUNTIME_H
#define CORE_RUNTIME_H

#include "def.h"
#include "arena.h"

// runtime stuff is that require some kind of memory on runtime

typedef struct {
    usize   omni_arena_size;

    i32     max_str_len;
    i32     str_cap;

    i32     max_log_msg_len;
    i32     log_cache_cap;
} RuntimeDesc;

// omni_arena should be responsible for all the memory (beside the global/static one)
GLOBAL Arena omni_arena;

#define omni_arena_alloc(size) arena_alloc(&omni_arena, size);

INTERNAL void runtime_init(RuntimeDesc* desc);

#endif
