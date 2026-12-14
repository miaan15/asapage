#ifndef ENGINE_EDITOR_CHECKPOINT_UI_H
#define ENGINE_EDITOR_CHECKPOINT_UI_H

#include "../core/input.h"
#include "../checkpoint/checkpoint.h"

#define CHECKPOINT_SAVE_KEY         KEY_F5
#define CHECKPOINT_UI_KEY           KEY_F6

#define CHECKPOINT_UI_LIST_CAP      128
#define CHECKPOINT_UI_ROW_HEIGHT    24
#define CHECKPOINT_UI_PANEL_WIDTH   520
#define CHECKPOINT_UI_PANEL_MARGIN  24
#define CHECKPOINT_UI_LIST_TOP      60
#define CHECKPOINT_UI_BUTTON_AREA   54
#define CHECKPOINT_UI_STATUS_TIME   3.0f

typedef struct {
    bool    open;
    i32     selection;
    i32     scroll;
    i32     name_num;
    char    names[CHECKPOINT_UI_LIST_CAP][CHECKPOINT_NAME_MAX_LEN];

    char    status[128];
    f32     status_until;
    bool    status_is_error;
} CheckpointUiSys;

GLOBAL CheckpointUiSys checkpoint_ui_sys;

INLINE bool checkpoint_ui_is_open() { return checkpoint_ui_sys.open; }
INLINE void checkpoint_ui_close()   { checkpoint_ui_sys.open = false; }

// helper
INTERNAL i32 _checkpoint_ui_name_compare(const char* a, const char* b) {
    usize i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) { return (a[i] < b[i]) ? -1 : 1; }
        i++;
    }
    if (a[i] == b[i]) { return 0; }
    return (a[i] == '\0') ? -1 : 1;
}

INTERNAL void _checkpoint_ui_set_status(const char* msg, bool is_error) {
    string_copy_raw(checkpoint_ui_sys.status, sizeof(checkpoint_ui_sys.status), string(msg));
    checkpoint_ui_sys.status_until    = time_realtime_cur + CHECKPOINT_UI_STATUS_TIME;
    checkpoint_ui_sys.status_is_error = is_error;
}

// layout
INTERNAL Rectangle _checkpoint_ui_panel_rect(void) {
    f32 width  = (f32)CHECKPOINT_UI_PANEL_WIDTH;
    f32 height = (f32)screen_height - 160.0f;

    if (width > (f32)screen_width - 48.0f) { width = (f32)screen_width - 48.0f; }
    if (height > 560.0f) { height = 560.0f; }
    if (height < 220.0f) { height = 220.0f; }

    return (Rectangle){
        .x      = (f32)screen_width - width - (f32)CHECKPOINT_UI_PANEL_MARGIN,
        .y      = 72.0f,
        .width  = width,
        .height = height,
    };
}

INTERNAL i32 _checkpoint_ui_visible_rows(void) {
    Rectangle panel = _checkpoint_ui_panel_rect();
    i32 rows = (i32)((panel.height - CHECKPOINT_UI_LIST_TOP - CHECKPOINT_UI_BUTTON_AREA) / CHECKPOINT_UI_ROW_HEIGHT);
    return rows > 0 ? rows : 1;
}

INTERNAL Rectangle _checkpoint_ui_row_rect(i32 visible_idx) {
    Rectangle panel = _checkpoint_ui_panel_rect();
    return (Rectangle){
        .x      = panel.x + 14.0f,
        .y      = panel.y + CHECKPOINT_UI_LIST_TOP + (f32)visible_idx * CHECKPOINT_UI_ROW_HEIGHT,
        .width  = panel.width - 28.0f,
        .height = (f32)CHECKPOINT_UI_ROW_HEIGHT,
    };
}

INTERNAL Rectangle _checkpoint_ui_button_rect(i32 slot) {
    Rectangle panel = _checkpoint_ui_panel_rect();
    f32 gap      = 8.0f;
    f32 width    = (panel.width - 28.0f - gap * 2.0f) / 3.0f;
    f32 height   = 30.0f;
    f32 x        = panel.x + 14.0f + (f32)slot * (width + gap);
    f32 y        = panel.y + panel.height - height - 12.0f;
    return (Rectangle){ x, y, width, height };
}

INTERNAL void _checkpoint_ui_clamp_scroll(void) {
    i32 visible    = _checkpoint_ui_visible_rows();
    i32 max_scroll = checkpoint_ui_sys.name_num - visible;
    if (max_scroll < 0) { max_scroll = 0; }

    if (checkpoint_ui_sys.name_num > 0) {
        if (checkpoint_ui_sys.selection < checkpoint_ui_sys.scroll) {
            checkpoint_ui_sys.scroll = checkpoint_ui_sys.selection;
        }
        if (checkpoint_ui_sys.selection >= checkpoint_ui_sys.scroll + visible) {
            checkpoint_ui_sys.scroll = checkpoint_ui_sys.selection - visible + 1;
        }
    }

    if (checkpoint_ui_sys.scroll < 0)          { checkpoint_ui_sys.scroll = 0; }
    if (checkpoint_ui_sys.scroll > max_scroll) { checkpoint_ui_sys.scroll = max_scroll; }
}

INTERNAL void _checkpoint_ui_refresh(void) {
    long mod_times[CHECKPOINT_UI_LIST_CAP];

    checkpoint_ui_sys.name_num = 0;
    if (!_checkpoint_ensure_dir()) { return; }

    FilePathList files = LoadDirectoryFiles(file_sys.checkpoint_dir);
    for (u32 i = 0; i < files.count; i++) {
        if (!IsPathFile(files.paths[i])) { continue; }
        if (checkpoint_ui_sys.name_num >= CHECKPOINT_UI_LIST_CAP) {
            log_warn("checkpoint: Too many files in checkpoint dir (max = %d)", CHECKPOINT_UI_LIST_CAP);
            break;
        }

        const char* file_name = GetFileName(files.paths[i]);
        i32 idx = checkpoint_ui_sys.name_num;
        string_copy_raw(
            checkpoint_ui_sys.names[idx],
            CHECKPOINT_NAME_MAX_LEN,
            string(file_name)
        );
        mod_times[idx] = GetFileModTime(files.paths[i]);
        checkpoint_ui_sys.name_num++;
    }
    UnloadDirectoryFiles(files);

    // newest first by file modification date
    for (i32 i = 1; i < checkpoint_ui_sys.name_num; i++) {
        char name_buf[CHECKPOINT_NAME_MAX_LEN];
        long mod_time = mod_times[i];
        string_copy_raw(name_buf, sizeof(name_buf), string(checkpoint_ui_sys.names[i]));

        i32 j = i - 1;
        while (j >= 0 && (mod_times[j] < mod_time ||
               (mod_times[j] == mod_time && _checkpoint_ui_name_compare(checkpoint_ui_sys.names[j], name_buf) < 0))) {
            string_copy_raw(
                checkpoint_ui_sys.names[j + 1],
                CHECKPOINT_NAME_MAX_LEN,
                string(checkpoint_ui_sys.names[j])
            );
            mod_times[j + 1] = mod_times[j];
            j--;
        }
        string_copy_raw(checkpoint_ui_sys.names[j + 1], CHECKPOINT_NAME_MAX_LEN, string(name_buf));
        mod_times[j + 1] = mod_time;
    }

    if (checkpoint_ui_sys.selection >= checkpoint_ui_sys.name_num) {
        checkpoint_ui_sys.selection = checkpoint_ui_sys.name_num - 1;
    }
    if (checkpoint_ui_sys.selection < 0) { checkpoint_ui_sys.selection = 0; }

    _checkpoint_ui_clamp_scroll();
}

// action
INTERNAL void _checkpoint_ui_save(void) {
    if (!checkpoint_save(NULL)) {
        _checkpoint_ui_set_status("Failed to save checkpoint", true);
        return;
    }

    _checkpoint_ui_set_status("Checkpoint saved", false);

    if (checkpoint_ui_sys.open) {
        _checkpoint_ui_refresh();
        checkpoint_ui_sys.selection = 0;
        checkpoint_ui_sys.scroll    = 0;
    }
}

INTERNAL void _checkpoint_ui_load_selected(void) {
    if (checkpoint_ui_sys.name_num <= 0) { return; }

    const char* name = checkpoint_ui_sys.names[checkpoint_ui_sys.selection];
    if (checkpoint_load(name)) {
        // restored object/entity slots hold process-local pointers; re-resolve them
        object_sys_rebind_assets();
        entity_sys_repair_holders();
        _checkpoint_ui_set_status("Checkpoint loaded", false);
    } else {
        _checkpoint_ui_set_status("Failed to load checkpoint", true);
    }
}

INTERNAL void _checkpoint_ui_delete_selected(void) {
    if (checkpoint_ui_sys.name_num <= 0) { return; }

    const char* name = checkpoint_ui_sys.names[checkpoint_ui_sys.selection];
    if (checkpoint_delete(name)) {
        _checkpoint_ui_set_status("Checkpoint deleted", false);
        _checkpoint_ui_refresh();
    } else {
        _checkpoint_ui_set_status("Failed to delete checkpoint", true);
    }
}

// update
INTERNAL void checkpoint_ui_update_frame(void) {
    if (input_is_key_down(CHECKPOINT_SAVE_KEY)) {
        _checkpoint_ui_save();
    }

    if (engine_mode != ENGINE_MODE_EDITOR) {
        checkpoint_ui_sys.open = false;
        return;
    }

    if (input_is_key_down(CHECKPOINT_UI_KEY)) {
        checkpoint_ui_sys.open = !checkpoint_ui_sys.open;
        if (checkpoint_ui_sys.open) {
            _checkpoint_ui_refresh();
            checkpoint_ui_sys.selection = 0;
            checkpoint_ui_sys.scroll    = 0;
        }
    }

    if (!checkpoint_ui_sys.open) { return; }

    if (checkpoint_ui_sys.name_num > 0) {
        if (input_is_key_down(KEY_DOWN)) {
            checkpoint_ui_sys.selection = (checkpoint_ui_sys.selection + 1) % checkpoint_ui_sys.name_num;
        }
        if (input_is_key_down(KEY_UP)) {
            checkpoint_ui_sys.selection =
                (checkpoint_ui_sys.selection - 1 + checkpoint_ui_sys.name_num) % checkpoint_ui_sys.name_num;
        }
    }

    Rectangle panel = _checkpoint_ui_panel_rect();
    Vector2   mouse = input_mouse_pos();
    f32       wheel = input_mouse_wheel();

    if (wheel != 0.0f && CheckCollisionPointRec(mouse, panel)) {
        checkpoint_ui_sys.scroll += (wheel > 0.0f) ? -1 : 1;
        _checkpoint_ui_clamp_scroll();
    }

    if (input_is_mouse_down(MOUSE_BUTTON_LEFT)) {
        if (CheckCollisionPointRec(mouse, _checkpoint_ui_button_rect(0))) {
            _checkpoint_ui_load_selected();
        } else if (CheckCollisionPointRec(mouse, _checkpoint_ui_button_rect(1))) {
            _checkpoint_ui_delete_selected();
        } else if (CheckCollisionPointRec(mouse, _checkpoint_ui_button_rect(2))) {
            checkpoint_ui_close();
            return;
        } else {
            i32 visible = _checkpoint_ui_visible_rows();
            for (i32 i = 0; i < visible; i++) {
                i32 idx = checkpoint_ui_sys.scroll + i;
                if (idx >= checkpoint_ui_sys.name_num) { break; }
                if (CheckCollisionPointRec(mouse, _checkpoint_ui_row_rect(i))) {
                    checkpoint_ui_sys.selection = idx;
                    break;
                }
            }
        }
    }

    if (checkpoint_ui_sys.name_num > 0) {
        if (input_is_key_down(KEY_ENTER) || input_is_key_down(KEY_KP_ENTER)) {
            _checkpoint_ui_load_selected();
        }
        if (input_is_key_down(KEY_DELETE)) {
            _checkpoint_ui_delete_selected();
        }
    }

    _checkpoint_ui_clamp_scroll();
}

// draw
INTERNAL void _checkpoint_ui_draw_button(Rectangle rect, const char* label, Vector2 mouse) {
    bool hover = CheckCollisionPointRec(mouse, rect);

    DrawRectangleRec(rect, hover ? Fade(ORANGE, 0.32f) : Fade(GRAY, 0.18f));
    DrawRectangleLinesEx(rect, 1.0f, hover ? ORANGE : Fade(WHITE, 0.22f));

    i32 text_width = MeasureText(label, 16);
    DrawText(label, (int)(rect.x + (rect.width - (f32)text_width) * 0.5f),
             (int)(rect.y + (rect.height - 16.0f) * 0.5f), 16, WHITE);
}

INTERNAL void checkpoint_ui_draw(void) {
    const char* hint = (engine_mode == ENGINE_MODE_EDITOR)
        ? "[F5] Save checkpoint    [F6] Checkpoints"
        : "[F5] Save checkpoint";
    DrawText(hint, 10, 32, 16, Fade(WHITE, 0.5f));

    if (checkpoint_ui_sys.status[0] != '\0' && time_realtime_cur < checkpoint_ui_sys.status_until) {
        Color color = checkpoint_ui_sys.status_is_error ? RED : LIME;
        i32 text_width = MeasureText(checkpoint_ui_sys.status, 18);
        DrawText(checkpoint_ui_sys.status, (screen_width - text_width) / 2, 56, 18, color);
    }

    if (engine_mode != ENGINE_MODE_EDITOR || !checkpoint_ui_sys.open) { return; }

    Rectangle panel = _checkpoint_ui_panel_rect();
    Vector2   mouse = input_mouse_pos();

    DrawRectangleRec(panel, Fade(BLACK, 0.8f));
    DrawRectangleLinesEx(panel, 1.0f, Fade(WHITE, 0.25f));

    DrawText("CHECKPOINTS", (int)panel.x + 14, (int)panel.y + 12, 20, WHITE);

    i32 visible = _checkpoint_ui_visible_rows();
    for (i32 i = 0; i < visible; i++) {
        i32 idx = checkpoint_ui_sys.scroll + i;
        if (idx >= checkpoint_ui_sys.name_num) { break; }

        Rectangle row = _checkpoint_ui_row_rect(i);
        if (idx == checkpoint_ui_sys.selection) {
            DrawRectangleRec(row, Fade(ORANGE, 0.28f));
        } else if (CheckCollisionPointRec(mouse, row)) {
            DrawRectangleRec(row, Fade(WHITE, 0.06f));
        }

        DrawText(
            checkpoint_ui_sys.names[idx],
            (int)row.x + 10,
            (int)row.y + 4,
            16,
            (idx == checkpoint_ui_sys.selection) ? ORANGE : WHITE
        );
    }

    if (checkpoint_ui_sys.name_num == 0) {
        DrawText("No checkpoints", (int)panel.x + 16, (int)panel.y + CHECKPOINT_UI_LIST_TOP + 4, 16, GRAY);
    }

    if (checkpoint_ui_sys.name_num > visible) {
        f32 scroll_t = (f32)checkpoint_ui_sys.scroll / (f32)(checkpoint_ui_sys.name_num - visible);
        f32 scroll_h = panel.height * (f32)visible / (f32)checkpoint_ui_sys.name_num;
        f32 scroll_y = panel.y + CHECKPOINT_UI_LIST_TOP +
                       scroll_t * (panel.height - CHECKPOINT_UI_LIST_TOP - CHECKPOINT_UI_BUTTON_AREA - scroll_h);
        DrawRectangle((int)(panel.x + panel.width - 8.0f), (int)scroll_y, 4, (int)scroll_h, Fade(WHITE, 0.25f));
    }

    _checkpoint_ui_draw_button(_checkpoint_ui_button_rect(0), "Load", mouse);
    _checkpoint_ui_draw_button(_checkpoint_ui_button_rect(1), "Delete", mouse);
    _checkpoint_ui_draw_button(_checkpoint_ui_button_rect(2), "Close", mouse);
}

#endif
