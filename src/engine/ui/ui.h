#ifndef ENGINE_UI_UI_H
#define ENGINE_UI_UI_H

#include "../input.h"
#include "../graphics/graphics.h"

typedef struct {
    i32 select_object_cap;
} UISysDesc;

#define UI_SYS_DESC_DEFAULT ((UISysDesc){ \
    .select_object_cap = OBJECT_CAP_DEFAULT, \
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
    object_key_list_init(&ui_sys.selected_object_key_list, &omni_arena, desc->select_object_cap);
    ui_sys.select_mode = UI_SELECT_MODE_RESET;
}

// hidden cursor (FPS mode) has no usable mouse position -> use screen center (crosshair)
INLINE Vector2 _ui_select_pos(void) {
    if (IsCursorHidden()) {
        return (Vector2){ (f32)screen_width * 0.5f, (f32)screen_height * 0.5f };
    }
    return input_mouse_pos();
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
        Vector3 to_obj    = Vector3Subtract(world_pos, graphics_sys.camera.position);
        if (Vector3DotProduct(to_obj, cam_forward) <= 0.0f) { continue; }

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

INTERNAL void ui_update_frame(void) {
    ui_sys.select_mode = UI_SELECT_MODE_RESET;
    if (input_is_key_on(KEY_LEFT_SHIFT)) { ui_sys.select_mode = UI_SELECT_MODE_ADD; }
    if (input_is_key_on(KEY_LEFT_ALT))   { ui_sys.select_mode = UI_SELECT_MODE_SUB; }

    if (input_is_mouse_down(MOUSE_BUTTON_LEFT)) {
        ui_sys.is_selecting         = true;
        ui_sys.is_dragbox           = false;
        ui_sys.select_dragbox_begin = _ui_select_pos();
    }

    if (ui_sys.is_selecting && !ui_sys.is_dragbox) {
        const f32 DRAGBOX_THRESHOLD = 6.0f;
        Vector2 mouse_pos = _ui_select_pos();
        f32 dx = mouse_pos.x - ui_sys.select_dragbox_begin.x;
        f32 dy = mouse_pos.y - ui_sys.select_dragbox_begin.y;
        if ((dx * dx + dy * dy) >= (DRAGBOX_THRESHOLD * DRAGBOX_THRESHOLD)) {
            ui_sys.is_dragbox = true;
        }
    }

    if (input_is_mouse_up(MOUSE_BUTTON_LEFT) && ui_sys.is_selecting) {
        Vector2    mouse_pos          = _ui_select_pos();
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

                if (ui_sys.select_mode == UI_SELECT_MODE_ADD) {
                    bool already_selected = false;
                    for (i32 j = 0; j < ui_sys.selected_object_key_list.len; j++) {
                        if (selecting.raw == ui_sys.selected_object_key_list.buf[j].raw) {
                            already_selected = true;
                            break;
                        }
                    }
                    if (!already_selected) {
                        object_key_list_add(&ui_sys.selected_object_key_list, selecting);
                    }
                } else if (ui_sys.select_mode == UI_SELECT_MODE_SUB) {
                    for (i32 j = 0; j < ui_sys.selected_object_key_list.len; j++) {
                        if (selecting.raw == ui_sys.selected_object_key_list.buf[j].raw) {
                            object_key_list_remove_swap(&ui_sys.selected_object_key_list, j);
                            break;
                        }
                    }
                }
            }
        }

        ui_sys.is_selecting = false;
        ui_sys.is_dragbox   = false;
    }
}

INTERNAL void ui_draw(void) {
    if (ui_sys.is_selecting && ui_sys.is_dragbox) {
        Vector2 mouse_pos = _ui_select_pos();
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

    for (i32 i = 0; i < ui_sys.selected_object_key_list.len; i++) {
        Object* obj = object_get(ui_sys.selected_object_key_list.buf[i]);
        Vector2 screen_pos = GetWorldToScreen(obj->frame_pos, graphics_sys.camera);
        DrawCircleLines((i32)screen_pos.x, (i32)screen_pos.y, 12, RED);
    }
}

#endif
