#ifndef ENGINE_ENGINE_H
#define ENGINE_ENGINE_H

#include "core/internal.h"
#include "core/file.h"
#include "core/input.h"
#include "replay/replay.h"
#include "replay/checkpoint.h"
#include "graphics/lighting.h"
#include "graphics/graphics.h"
#include "graphics/camera.h"
#include "entity/entity.h"

#include <stdlib.h>

typedef struct {
    i32 tps;
} EngineConfigs;

GLOBAL EngineConfigs engine_configs = {
    .tps = 20,
};

#define WINDOW_WIDTH_DEFAULT        1280
#define WINDOW_HEIGHT_DEFAULT       720
#define OMNI_ARENA_SIZE_DEFAULT     MB(700)
#define TICK_ARENA_SIZE_DEFAULT     MB(100)
#define FRAME_ARENA_SIZE_DEFAULT    MB(100)
#define FILE_ARENA_SIZE_DEFAULT     MB(16)

typedef struct {
    ENGINE_MODE engine_mode;

    usize       core_omni_arena_size;
    i32         core_max_str_len;
    i32         core_str_cap;
    i32         core_max_log_msg_len;

    i32         window_width;
    i32         window_height;
    const char* window_name;

    usize       tick_arena_size;
    usize       frame_arena_size;
    usize       file_arena_size;

    i32         replay_region_cap;
    i32         replay_frame_cap;
    i32         replay_patch_cap;

    i32         entity_cap;
    i32         effect_cap;
    i32         action_cap;
} EngineDesc;

#define ENGINE_DESC_DEFAULT ((EngineDesc){ \
    .engine_mode          = ENGINE_MODE_PLAY,        \
    .core_omni_arena_size = OMNI_ARENA_SIZE_DEFAULT, \
    .core_max_str_len     = 2048,                    \
    .core_str_cap         = 1024,                    \
    .core_max_log_msg_len = 2048,                    \
    .window_width         = WINDOW_WIDTH_DEFAULT,    \
    .window_height        = WINDOW_HEIGHT_DEFAULT,   \
    .window_name          = "",                      \
    .tick_arena_size      = TICK_ARENA_SIZE_DEFAULT, \
    .frame_arena_size     = FRAME_ARENA_SIZE_DEFAULT,\
    .file_arena_size      = FILE_ARENA_SIZE_DEFAULT, \
    .replay_region_cap    = REPLAY_REGION_CAP_DEFAULT,\
    .replay_frame_cap     = REPLAY_FRAME_CAP_DEFAULT, \
    .replay_patch_cap     = REPLAY_PATCH_CAP_DEFAULT, \
    .entity_cap           = ENTITY_CAP_DEFAULT,       \
    .effect_cap           = EFFECT_CAP_DEFAULT,       \
    .action_cap           = ACTION_CAP_DEFAULT,       \
})

INTERNAL void engine_init(EngineDesc* desc) {
    engine_mode = desc->engine_mode;

    RuntimeDesc runtime_desc = {
        .omni_arena_size = desc->core_omni_arena_size,
        .max_str_len     = desc->core_max_str_len,
        .str_cap         = desc->core_str_cap,
        .max_log_msg_len = desc->core_max_log_msg_len,
    };
    runtime_init(&runtime_desc);
    SetTraceLogLevel(LOG_DEBUG);

    const char* window_name = (desc->window_name != NULL) ? desc->window_name : "";
    SetConfigFlags(FLAG_WINDOW_UNDECORATED);
    InitWindow(desc->window_width, desc->window_height, window_name);
    SetExitKey(KEY_NULL);

    // arena
    arena_init_over(&tick_arena_buf[0],  arena_alloc(&omni_arena, desc->tick_arena_size),  desc->tick_arena_size);
    arena_init_over(&tick_arena_buf[1],  arena_alloc(&omni_arena, desc->tick_arena_size),  desc->tick_arena_size);
    tick_arena_cur_idx = 0;

    arena_init_over(&frame_arena_buf[0], arena_alloc(&omni_arena, desc->frame_arena_size), desc->frame_arena_size);
    arena_init_over(&frame_arena_buf[1], arena_alloc(&omni_arena, desc->frame_arena_size), desc->frame_arena_size);
    frame_arena_cur_idx = 0;

    arena_init_over(&file_arena,         arena_alloc(&omni_arena, desc->file_arena_size),  desc->file_arena_size);

    tick_arena_ptr  = &tick_arena_buf[tick_arena_cur_idx];
    frame_arena_ptr = &frame_arena_buf[frame_arena_cur_idx];

    // screen
    screen_width  = GetScreenWidth();
    screen_height = GetScreenHeight();

    // time
    time_realtime_last_frame = (f32)GetTime();

    // sys
    file_sys_init();
    input_sys_init();

    ReplayDesc replay_desc = REPLAY_DESC_DEFAULT;
    replay_desc.region_cap = desc->replay_region_cap;
    replay_desc.frame_cap  = desc->replay_frame_cap;
    replay_desc.patch_cap  = desc->replay_patch_cap;
    replay_sys_init(&replay_desc);

    light_rig = LIGHT_RIG_DEFAULT;

    GraphicsSysDesc gfx_desc = GRAPHICS_SYS_DESC_DEFAULT;
    graphics_sys_init(&gfx_desc);

    camera_sys_init();
    effect_sys_init(desc->effect_cap);
    action_sys_init(desc->action_cap);
    entity_sys_init(desc->entity_cap);

    log_debug("Engine: Initialized; mode = [%S]; window = [%d x %d]; tps = [%d]",
              engine_mode == ENGINE_MODE_PLAY ? "PLAY" : "EDITOR",
              screen_width, screen_height, engine_configs.tps);
}

INTERNAL void engine_destroy() {
    checkpoint_save("exited_");

    log_debug("Engine: Destroyed");
    arena_destroy(&omni_arena);
}

INTERNAL bool engine_on_frame() {
    // arena swap
    frame_arena_cur_idx = 1 - frame_arena_cur_idx;
    frame_arena_ptr     = &frame_arena_buf[frame_arena_cur_idx];
    arena_reset(frame_arena_ptr);

    // update time
    time_realtime_cur        = (f32)GetTime();
    time_realtime_delta      = time_realtime_cur - time_realtime_last_frame;
    time_realtime_last_frame = time_realtime_cur;
    tick_accumulated_time   += time_realtime_delta;

    // cache input for tick
    input_update_frame();

    // screen
    if (IsWindowResized()) {
        screen_width  = GetScreenWidth();
        screen_height = GetScreenHeight();
    }

    bool should_close = WindowShouldClose();
    return !should_close;
}

INTERNAL bool engine_on_tick() {
    time_delta = 1.0f / (f32)engine_configs.tps;
    bool is_on_tick = tick_accumulated_time > time_delta;
    if (is_on_tick) {
        tick_accumulated_time -= time_delta;

        // arena swap
        tick_arena_cur_idx = 1 - tick_arena_cur_idx;
        tick_arena_ptr     = &tick_arena_buf[tick_arena_cur_idx];
        arena_reset(tick_arena_ptr);

        input_update_tick();
        graphics_update_tick();
        entity_update_tick();
        camera_update_tick();
    }
    return is_on_tick;
}

INTERNAL void engine_update_frame_late() {
    interpolate_alpha = tick_accumulated_time / time_delta;

    graphics_update_frame();
    entity_update_frame();
    if (engine_mode == ENGINE_MODE_PLAY) {
        camera_update_frame();
        camera_apply();
    }
}

INTERNAL void engine_draw_begin() {
    engine_update_frame_late();

    BeginDrawing();
    ClearBackground(BLACK);
}

INLINE void engine_draw_game() { graphics_draw(); }

INTERNAL void engine_draw_end() {
    DrawFPS(10, 10);
    EndDrawing();
}

INTERNAL void engine_hotreload() {
    const char* name = getenv("ASAPAGE_CHECKPOINT");
    if (name == NULL || name[0] == '\0') { return; }

    if (checkpoint_load(name)) {
        log_info("engine_hotreload: Loaded [%S]", name);
    } else {
        log_warn("engine_hotreload: Failed to load [%S]; starting fresh", name);
    }
}

INLINE isize engine_mem_offset(void* ptr) { return (char*)ptr - (char*)omni_arena.buf; }

#endif
