#ifndef ENGINE_EDITOR_UI_H
#define ENGINE_EDITOR_UI_H

#include "../input.h"
#include "../lighting.h"
#include "../graphics/graphics.h"
#include "transform_gizmo.h"

#include <external/glad.h>

#define UI_LIGHT_ROTATE_SPEED     1.5f
#define UI_LIGHT_INTENSITY_SPEED  1.5f

typedef struct {
    i32       select_object_cap;

    GizmoDesc gizmo;

    f32       select_dragbox_threshold;
    f32       select_circle_radius;
} UISysDesc;

#define UI_SYS_DESC_DEFAULT ((UISysDesc){ \
    .select_object_cap        = OBJECT_CAP_DEFAULT, \
    .gizmo                    = GIZMO_DESC_DEFAULT, \
    .select_dragbox_threshold = 6.0f,               \
    .select_circle_radius     = 12.0f,              \
})

typedef enum {
    UI_SELECT_MODE_RESET = 0,
    UI_SELECT_MODE_ADD,
    UI_SELECT_MODE_SUB,
} UI_SELECT_MODE;

typedef struct {
    ObjectKey*  buf;
    i32         len;
    i32         cap;
} ObjectKeyList;

typedef struct {
    ObjectKeyList   selected_object_key_list;

    f32             select_dragbox_threshold;
    f32             select_circle_radius;

    UI_SELECT_MODE  select_mode;
    bool            is_selecting;
    bool            is_dragbox;
    Vector2         select_dragbox_begin;
} UISys;

GLOBAL UISys ui_sys;

INTERNAL void object_key_list_init(ObjectKeyList* list, Arena* arena, i32 cap) {
    assert(list != NULL);
    assert(arena != NULL);
    assert(cap > 0);

    list->buf = (ObjectKey*)arena_alloc(arena, sizeof(ObjectKey) * cap);
    list->len = 0;
    list->cap = cap;
}

INLINE void object_key_list_reset(ObjectKeyList* list) {
    list->len = 0;
}

INTERNAL void object_key_list_add(ObjectKeyList* list, ObjectKey key) {
    if (list->len >= list->cap) {
        log_error("object_key_list_add: Out of capacity (%d/%d)", list->len, list->cap);
        return;
    }
    list->buf[list->len++] = key;
}

INTERNAL void object_key_list_remove_swap(ObjectKeyList* list, i32 idx) {
    assert(0 <= idx && idx < list->len);
    list->len--;
    if (idx < list->len) {
        list->buf[idx] = list->buf[list->len];
    }
}

INTERNAL void ui_sys_init(UISysDesc* desc) {
    assert(desc != NULL);

    object_key_list_init(&ui_sys.selected_object_key_list, &omni_arena, desc->select_object_cap);

    gizmo_init(&desc->gizmo);

    ui_sys.select_dragbox_threshold = desc->select_dragbox_threshold;
    ui_sys.select_circle_radius     = desc->select_circle_radius;

    ui_sys.select_mode = UI_SELECT_MODE_RESET;
}

INTERNAL bool _ui_raycast_object(Vector2 screen_pos, ObjectKey* out_key) {
    assert(out_key != NULL);

    Ray ray = GetScreenToWorldRay(screen_pos, graphics_sys.camera);

    f32  closest_dist = FLT_MAX;
    bool has_hit      = false;

    i32 _pool_idx = 0;
    Object* iter_object = NULL;
    ObjectKey key;
    while (object_pool_iterate(&object_sys.object_pool, &_pool_idx, &iter_object, &key)) {
        Matrix mat_scale = MatrixScale(iter_object->scale.x, iter_object->scale.y, iter_object->scale.z);
        Matrix mat_rot   = QuaternionToMatrix(iter_object->frame_rot);
        Matrix mat_trans = MatrixTranslate(iter_object->frame_pos.x, iter_object->frame_pos.y, iter_object->frame_pos.z);
        Matrix transform = MatrixMultiply(MatrixMultiply(mat_scale, mat_rot), mat_trans);

        RayCollision collision = GetRayCollisionMesh(ray, iter_object->mesh, transform);
        if (collision.hit && collision.distance < closest_dist) {
            closest_dist = collision.distance;
            *out_key     = key;
            has_hit      = true;
        }
    }

    return has_hit;
}

INTERNAL void _ui_dragbox_select_object(Vector2 begin_pos, Vector2 end_pos, ObjectKey** out_list_buf, i32* out_list_len) {
    assert(out_list_buf != NULL);
    assert(out_list_len != NULL);

    Vector2 min_pos = { fminf(begin_pos.x, end_pos.x), fminf(begin_pos.y, end_pos.y) };
    Vector2 max_pos = { fmaxf(begin_pos.x, end_pos.x), fmaxf(begin_pos.y, end_pos.y) };

    ObjectKey* list_buf = NULL;
    i32 list_len = 0;
    i32 list_cap = 0;

    Vector3 cam_forward = Vector3Normalize(Vector3Subtract(graphics_sys.camera.target, graphics_sys.camera.position));

    i32 _pool_idx = 0;
    Object* iter_object = NULL;
    ObjectKey key;
    while (object_pool_iterate(&object_sys.object_pool, &_pool_idx, &iter_object, &key)) {
        Vector3 world_pos = iter_object->frame_pos;
        if (Vector3DotProduct(Vector3Subtract(world_pos, graphics_sys.camera.position), cam_forward) <= 0.0f) { continue; }

        Vector2 screen_pos = GetWorldToScreen(world_pos, graphics_sys.camera);
        if (screen_pos.x >= min_pos.x && screen_pos.x <= max_pos.x &&
            screen_pos.y >= min_pos.y && screen_pos.y <= max_pos.y) {
            if (list_len >= list_cap) {
                list_cap = (list_cap == 0) ? 2 : (list_cap * 2);
                ObjectKey* new_list_buf = (ObjectKey*)arena_alloc(frame_arena_ptr, sizeof(ObjectKey) * list_cap);
                if (list_buf != NULL) { mem_copy(new_list_buf, list_buf, sizeof(ObjectKey) * list_len); }
                list_buf = new_list_buf;
            }
            list_buf[list_len++] = key;
        }
    }

    *out_list_buf = list_buf;
    *out_list_len = list_len;
}

INTERNAL void _ui_update_light(void) {
    Vector2 rotate_delta = { 0.0f, 0.0f };
    if (input_is_key_down(KEY_LEFT))  { rotate_delta.x -= 1.0f; }
    if (input_is_key_down(KEY_RIGHT)) { rotate_delta.x += 1.0f; }
    if (input_is_key_down(KEY_UP))    { rotate_delta.y -= 1.0f; }
    if (input_is_key_down(KEY_DOWN))  { rotate_delta.y += 1.0f; }

    if (rotate_delta.x != 0.0f || rotate_delta.y != 0.0f) {
        light_rig_rotate(&light_rig, rotate_delta, UI_LIGHT_ROTATE_SPEED * time_realtime_delta);
    }

    f32 intensity_delta = 0.0f;
    if (input_is_key_down(KEY_MINUS)) { intensity_delta -= 1.0f; }
    if (input_is_key_down(KEY_EQUAL)) { intensity_delta += 1.0f; }

    if (intensity_delta != 0.0f) {
        light_rig_add_intensity(&light_rig, intensity_delta * UI_LIGHT_INTENSITY_SPEED * time_realtime_delta);
    }
}

INTERNAL void ui_update_frame(void) {
    if (engine_mode != ENGINE_MODE_EDITOR) {
        ui_sys.is_selecting = false;
        ui_sys.is_dragbox   = false;
        gizmo_reset();
        return;
    }

    ui_sys.select_mode = UI_SELECT_MODE_RESET;
    if (input_is_key_on(KEY_LEFT_SHIFT)) { ui_sys.select_mode = UI_SELECT_MODE_ADD; }
    if (input_is_key_on(KEY_LEFT_ALT))   { ui_sys.select_mode = UI_SELECT_MODE_SUB; }

    if (gizmo_sys.is_dragging) {
        gizmo_drag_update(ui_sys.selected_object_key_list.buf, ui_sys.selected_object_key_list.len);
        return;
    }

    if (input_is_key_down(KEY_ONE))   { gizmo_sys.mode = GIZMO_MODE_TRANSLATE; }
    if (input_is_key_down(KEY_TWO))   { gizmo_sys.mode = GIZMO_MODE_ROTATE; }
    if (input_is_key_down(KEY_THREE)) { gizmo_sys.mode = GIZMO_MODE_SCALE; }

    _ui_update_light();

    GIZMO_AXIS hover_axis = GIZMO_AXIS_NONE;
    ObjectKey  hover_key  = OBJECT_STUB_KEY;
    if (gizmo_pick(ui_sys.selected_object_key_list.buf, ui_sys.selected_object_key_list.len, &hover_axis, &hover_key)) {
        gizmo_sys.axis      = hover_axis;
        gizmo_sys.hover_key = hover_key;
    } else {
        gizmo_sys.axis      = GIZMO_AXIS_NONE;
        gizmo_sys.hover_key = OBJECT_STUB_KEY;
    }

    Vector2 mouse_pos = input_mouse_pos();

    if (input_is_mouse_down(MOUSE_BUTTON_LEFT)) {
        if (gizmo_sys.axis != GIZMO_AXIS_NONE &&
            gizmo_drag_begin(gizmo_sys.hover_key, gizmo_sys.axis)) {
            return;
        }

        ui_sys.is_selecting         = true;
        ui_sys.is_dragbox           = false;
        ui_sys.select_dragbox_begin = mouse_pos;
    }

    if (ui_sys.is_selecting && !ui_sys.is_dragbox) {
        if (Vector2DistanceSqr(mouse_pos, ui_sys.select_dragbox_begin) >=
            (ui_sys.select_dragbox_threshold * ui_sys.select_dragbox_threshold)) {
            ui_sys.is_dragbox = true;
        }
    }

    if (input_is_mouse_up(MOUSE_BUTTON_LEFT) && ui_sys.is_selecting) {
        ObjectKey* selecting_list_buf = NULL;
        i32        selecting_list_len = 0;

        if (ui_sys.is_dragbox) {
            _ui_dragbox_select_object(ui_sys.select_dragbox_begin, mouse_pos, &selecting_list_buf, &selecting_list_len);
        } else {
            ObjectKey hit_key = { 0 };
            if (_ui_raycast_object(mouse_pos, &hit_key)) {
                selecting_list_buf    = (ObjectKey*)arena_alloc(frame_arena_ptr, sizeof(ObjectKey));
                selecting_list_buf[0] = hit_key;
                selecting_list_len    = 1;
            }
        }

        if (ui_sys.select_mode == UI_SELECT_MODE_RESET) {
            object_key_list_reset(&ui_sys.selected_object_key_list);
            assert(selecting_list_len <= ui_sys.selected_object_key_list.cap);
            if (selecting_list_len > 0) {
                mem_copy(ui_sys.selected_object_key_list.buf,
                         selecting_list_buf,
                         sizeof(ObjectKey) * selecting_list_len);
                ui_sys.selected_object_key_list.len = selecting_list_len;
            }
        } else {
            for (i32 i = 0; i < selecting_list_len; i++) {
                ObjectKey selecting = selecting_list_buf[i];
                assert(object_is_alive(selecting));

                i32 found_idx = -1;
                for (i32 j = 0; j < ui_sys.selected_object_key_list.len; j++) {
                    if (selecting.raw == ui_sys.selected_object_key_list.buf[j].raw) {
                        found_idx = j;
                        break;
                    }
                }

                if (ui_sys.select_mode == UI_SELECT_MODE_ADD && found_idx < 0) {
                    object_key_list_add(&ui_sys.selected_object_key_list, selecting);
                } else if (ui_sys.select_mode == UI_SELECT_MODE_SUB && found_idx >= 0) {
                    object_key_list_remove_swap(&ui_sys.selected_object_key_list, found_idx);
                }
            }
        }

        ui_sys.is_selecting = false;
        ui_sys.is_dragbox   = false;
    }
}

INTERNAL void _ui_draw_editor_info(void) {
    LOCAL_PERSIST const char* gizmo_mode_names[] = { "TRANSLATE", "ROTATE", "SCALE" };

    bool has_selected = ui_sys.selected_object_key_list.len > 0;

    i32 font_size   = 18;
    i32 line_height = 22;
    i32 padding     = 8;

    i32 line_num = 8;
    if (has_selected) { line_num += 3; }

    i32 panel_x = 8;
    i32 panel_y = 30;
    i32 panel_w = 360;
    i32 panel_h = line_num * line_height + padding * 2;

    DrawRectangle(panel_x, panel_y, panel_w, panel_h, (Color){ 0, 0, 0, 150 });

    i32 x = panel_x + padding;
    i32 y = panel_y + padding;
    Color text_color = RAYWHITE;
    Color hint_color = (Color){ 160, 160, 160, 255 };

    DrawText("EDITOR", x, y, font_size, text_color);
    y += line_height;

    String text = string_format("Gizmo: %S", gizmo_mode_names[(i32)gizmo_sys.mode]);
    DrawText(text.buf, x, y, font_size, text_color);
    y += line_height;

    text = string_format("Selected: %d", ui_sys.selected_object_key_list.len);
    DrawText(text.buf, x, y, font_size, text_color);
    y += line_height;

    if (has_selected) {
        Object* obj = object_get(ui_sys.selected_object_key_list.buf[0]);
        Vector3 rot_deg = Vector3Scale(QuaternionToEuler(obj->rot), RAD2DEG);

        text = string_format("Pos: %v", (const f32*)&obj->pos);
        DrawText(text.buf, x, y, font_size, text_color);
        y += line_height;

        text = string_format("Rot: %v", (const f32*)&rot_deg);
        DrawText(text.buf, x, y, font_size, text_color);
        y += line_height;

        text = string_format("Scale: %v", (const f32*)&obj->scale);
        DrawText(text.buf, x, y, font_size, text_color);
        y += line_height;
    }

    Vector3 light_dir = light_rig_dir(&light_rig);

    text = string_format("Light Dir: %v", (const f32*)&light_dir);
    DrawText(text.buf, x, y, font_size, text_color);
    y += line_height;

    text = string_format("Light Color: %v", (const f32*)&light_rig.color);
    DrawText(text.buf, x, y, font_size, text_color);
    y += line_height;

    DrawText("1/2/3: gizmo  Shift: add  Alt: sub", x, y, font_size, hint_color);
    y += line_height;
    DrawText("Arrows: light  -/=: power", x, y, font_size, hint_color);
    y += line_height;
    DrawText("Esc: play mode", x, y, font_size, hint_color);
}

INTERNAL void ui_draw(void) {
    if (engine_mode != ENGINE_MODE_EDITOR) { return; }

    if (ui_sys.is_selecting && ui_sys.is_dragbox) {
        Vector2 mouse_pos = input_mouse_pos();
        Vector2 min_pos = {
            fminf(ui_sys.select_dragbox_begin.x, mouse_pos.x),
            fminf(ui_sys.select_dragbox_begin.y, mouse_pos.y),
        };
        Vector2 max_pos = {
            fmaxf(ui_sys.select_dragbox_begin.x, mouse_pos.x),
            fmaxf(ui_sys.select_dragbox_begin.y, mouse_pos.y),
        };

        Rectangle rect = {
            .x      = min_pos.x,
            .y      = min_pos.y,
            .width  = max_pos.x - min_pos.x,
            .height = max_pos.y - min_pos.y,
        };

        DrawRectangleRec(rect, (Color){ 80, 160, 255, 50 });
        DrawRectangleLinesEx(rect, 1.0f, (Color){ 80, 160, 255, 220 });
    }

    if (ui_sys.selected_object_key_list.len > 0) {
        BeginMode3D(graphics_sys.camera); {
            glClear(GL_DEPTH_BUFFER_BIT);
            for (i32 i = 0; i < ui_sys.selected_object_key_list.len; i++) {
                gizmo_draw(ui_sys.selected_object_key_list.buf[i]);
            }
        } EndMode3D();
    }

    _ui_draw_editor_info();
}

#endif
