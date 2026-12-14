#ifndef ENGINE_CORE_INTERNAL_H
#define ENGINE_CORE_INTERNAL_H

#include "../../core.h"

#include <raylib.h>
#define RAYMATH_STATIC_INLINE
#include <raymath.h>

// arena
GLOBAL Arena    tick_arena_buf[2];
GLOBAL usize    tick_arena_cur_idx;

GLOBAL Arena    frame_arena_buf[2];
GLOBAL usize    frame_arena_cur_idx;

GLOBAL Arena    file_arena;

GLOBAL Arena*   tick_arena_ptr;
GLOBAL Arena*   frame_arena_ptr;

// time
GLOBAL f32      time_cur;
GLOBAL f32      time_delta;

GLOBAL f32      tick_accumulated_time;

GLOBAL f32      time_realtime_cur;
GLOBAL f32      time_realtime_delta;
GLOBAL f32      time_realtime_last_frame;

GLOBAL f32      interpolate_alpha;

// screen
GLOBAL i32      screen_width;
GLOBAL i32      screen_height;

//
typedef enum {
    ENGINE_MODE_PLAY,
    ENGINE_MODE_EDITOR,
} ENGINE_MODE;

GLOBAL ENGINE_MODE engine_mode;

#endif
