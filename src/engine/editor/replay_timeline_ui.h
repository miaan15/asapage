#ifndef ENGINE_EDITOR_REPLAY_TIMELINE_UI_H
#define ENGINE_EDITOR_REPLAY_TIMELINE_UI_H

#include "../replay/replay.h"
#include "../core/input.h"

#define REPLAY_TIMELINE_MARGIN      40
#define REPLAY_TIMELINE_HEIGHT      24
#define REPLAY_TIMELINE_BOTTOM      36

INTERNAL Rectangle editor_replay_timeline_rect() {
    return (Rectangle){
        .x      = (f32)REPLAY_TIMELINE_MARGIN,
        .y      = (f32)(screen_height - REPLAY_TIMELINE_BOTTOM - REPLAY_TIMELINE_HEIGHT),
        .width  = (f32)(screen_width - REPLAY_TIMELINE_MARGIN * 2),
        .height = (f32)REPLAY_TIMELINE_HEIGHT,
    };
}

INTERNAL void editor_replay_timeline_update() {
    if (replay_frame_num() <= 0) { return; }

    Rectangle rect  = editor_replay_timeline_rect();
    Vector2   mouse = input_mouse_pos();

    LOCAL_PERSIST bool is_scrubbing = false;
    if (input_is_mouse_down(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, rect)) {
        is_scrubbing = true;
    }
    if (!input_is_mouse_on(MOUSE_BUTTON_LEFT)) { is_scrubbing = false; }
    if (!is_scrubbing) { return; }

    i32 min_offset = replay_timeline_min_offset();
    if (min_offset >= 0) { return; }

    f32 t = (mouse.x - rect.x) / rect.width;
    t = Clamp(t, 0.0f, 1.0f);

    i32 offset = (i32)roundf((1.0f - t) * (f32)min_offset);
    replay_jump(offset);
}

INTERNAL void editor_replay_timeline_draw() {
    Rectangle rect = editor_replay_timeline_rect();

    DrawRectangleRec(rect, Fade(GRAY, 0.35f));
    DrawRectangleLinesEx(rect, 1.0f, GRAY);

    i32 min_offset = replay_timeline_min_offset();
    if (min_offset < 0) {
        f32 t        = (f32)(replay_timeline_offset() - min_offset) / (f32)(-min_offset);
        f32 marker_x = rect.x + t * rect.width;
        DrawRectangle((int)marker_x - 1, (int)rect.y - 4, 3, (int)rect.height + 8, ORANGE);
    }

    DrawText(TextFormat("%d", replay_timeline_offset()), (int)rect.x, (int)rect.y - 22, 20, WHITE);
}

#endif
