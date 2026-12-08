#ifndef CORE_RUNTIME_IMPL_H
#define CORE_RUNTIME_IMPL_H

#include "runtime.h"

INTERNAL void runtime_init(RuntimeDesc* desc) {
    string_sys.str_size = desc->max_str_len + 1;        // 1 extra byte for null-terminator
    log_sys.msg_size    = desc->max_log_msg_len + 1;    // 1 extra byte for null-terminator

    //
    usize total_omni_arena_size = 0;

    total_omni_arena_size = align_up(total_omni_arena_size, MAX_ALIGN);
    total_omni_arena_size += desc->str_cap * string_sys.str_size;

    total_omni_arena_size = align_up(total_omni_arena_size, MAX_ALIGN);
    total_omni_arena_size += desc->log_cache_cap * log_sys.msg_size;

    total_omni_arena_size = align_up(total_omni_arena_size, MAX_ALIGN);
    total_omni_arena_size += desc->log_cache_cap * sizeof(LOG_LEVEL);

    total_omni_arena_size = align_up(total_omni_arena_size, MAX_ALIGN);
    total_omni_arena_size += desc->omni_arena_size;

    // arena
    arena_init(&omni_arena, total_omni_arena_size);

    // string sys
    string_sys.buf          = omni_arena_alloc(desc->str_cap * string_sys.str_size);
    string_sys.ring_cap     = desc->str_cap;
    string_sys.ring_head    = 0;

    // log sys
    log_sys.msgs_buf        = omni_arena_alloc(desc->log_cache_cap * log_sys.msg_size);
    log_sys.levels_buf      = omni_arena_alloc(desc->log_cache_cap * sizeof(LOG_LEVEL));
    log_sys.cache_cap       = desc->log_cache_cap;
    log_sys.cache_len       = 0;
}

#endif
