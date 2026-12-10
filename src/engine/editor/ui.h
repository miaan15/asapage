#ifndef ENGINE_EDITOR_UI_H
#define ENGINE_EDITOR_UI_H

#include "../input.h"
#include "../graphics/graphics.h"

#include <external/glad.h>

typedef struct {
    i32 select_object_cap;

    f32 gizmo_arrow_len;
    f32 gizmo_ring_radius;
    f32 gizmo_ring_radius_step;
    i32 gizmo_ring_seg_num;
    f32 gizmo_pick_dist;
    f32 gizmo_arrow_head_px;
    f32 gizmo_arrow_width;
    f32 gizmo_ring_width;
    f32 gizmo_scale_cap_px;

    f32 select_dragbox_threshold;
    f32 select_circle_radius;
} UISysDesc;

#define UI_SYS_DESC_DEFAULT ((UISysDesc){ \
    .select_object_cap        = OBJECT_CAP_DEFAULT, \
    .gizmo_arrow_len          = 1.5f,               \
    .gizmo_ring_radius        = 1.9f,               \
    .gizmo_ring_radius_step   = 0.25f,              \
    .gizmo_ring_seg_num       = 48,                 \
    .gizmo_pick_dist          = 8.0f,               \
    .gizmo_arrow_head_px      = 18.0f,              \
    .gizmo_arrow_width        = 15.0f,              \
    .gizmo_ring_width         = 9.0f,               \
    .gizmo_scale_cap_px       = 14.0f,              \
    .select_dragbox_threshold = 6.0f,               \
    .select_circle_radius     = 12.0f,              \
})

typedef enum {
    UI_SELECT_MODE_RESET = 0,
    UI_SELECT_MODE_ADD,
    UI_SELECT_MODE_SUB,
} UI_SELECT_MODE;

typedef enum {
    UI_GIZMO_MODE_TRANSLATE = 0,
    UI_GIZMO_MODE_ROTATE,
    UI_GIZMO_MODE_SCALE,
} UI_GIZMO_MODE;

typedef enum {
    UI_GIZMO_AXIS_NONE = 0,
    UI_GIZMO_AXIS_X,
    UI_GIZMO_AXIS_Y,
    UI_GIZMO_AXIS_Z,
} UI_GIZMO_AXIS;

typedef struct {
    ObjectKey*  buf;
    i32         len;
    i32         cap;
} ObjectKeyList;

typedef struct {
    ObjectKeyList   selected_object_key_list;

    f32             gizmo_arrow_len;
    f32             gizmo_ring_radius;
    f32             gizmo_ring_radius_step;
    i32             gizmo_ring_seg_num;
    f32             gizmo_pick_dist;
    f32             gizmo_arrow_head_px;
    f32             gizmo_arrow_width;
    f32             gizmo_ring_width;
    f32             gizmo_scale_cap_px;

    f32             select_dragbox_threshold;
    f32             select_circle_radius;

    UI_SELECT_MODE  select_mode;
    bool            is_selecting;
    bool            is_dragbox;
    Vector2         select_dragbox_begin;

    UI_GIZMO_MODE   gizmo_mode;
    UI_GIZMO_AXIS   gizmo_axis;
    ObjectKey       gizmo_hover_key;
    bool            gizmo_is_dragging;
    Vector3         gizmo_pivot;
    Vector3         gizmo_axis_dir;
    f32             gizmo_last_value;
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

    ui_sys.gizmo_arrow_len          = desc->gizmo_arrow_len;
    ui_sys.gizmo_ring_radius        = desc->gizmo_ring_radius;
    ui_sys.gizmo_ring_radius_step   = desc->gizmo_ring_radius_step;
    ui_sys.gizmo_ring_seg_num       = desc->gizmo_ring_seg_num;
    ui_sys.gizmo_pick_dist          = desc->gizmo_pick_dist;
    ui_sys.gizmo_arrow_head_px      = desc->gizmo_arrow_head_px;
    ui_sys.gizmo_arrow_width        = desc->gizmo_arrow_width;
    ui_sys.gizmo_ring_width         = desc->gizmo_ring_width;
    ui_sys.gizmo_scale_cap_px       = desc->gizmo_scale_cap_px;

    ui_sys.select_dragbox_threshold = desc->select_dragbox_threshold;
    ui_sys.select_circle_radius     = desc->select_circle_radius;

    ui_sys.select_mode = UI_SELECT_MODE_RESET;
    ui_sys.gizmo_mode  = UI_GIZMO_MODE_TRANSLATE;
}

INTERNAL Vector3 _ui_gizmo_axis_dir(UI_GIZMO_AXIS axis) {
    switch (axis) {
    case UI_GIZMO_AXIS_X: { return (Vector3){ 1.0f, 0.0f, 0.0f }; } break;
    case UI_GIZMO_AXIS_Y: { return (Vector3){ 0.0f, 1.0f, 0.0f }; } break;
    case UI_GIZMO_AXIS_Z: { return (Vector3){ 0.0f, 0.0f, 1.0f }; } break;
    default:              { return (Vector3){ 0.0f, 0.0f, 0.0f }; } break;
    }
}

INTERNAL Color _ui_gizmo_axis_color(UI_GIZMO_AXIS axis) {
    switch (axis) {
    case UI_GIZMO_AXIS_X: { return RED; }   break;
    case UI_GIZMO_AXIS_Y: { return GREEN; } break;
    case UI_GIZMO_AXIS_Z: { return BLUE; }  break;
    default:              { return WHITE; } break;
    }
}

INLINE f32 _ui_gizmo_ring_radius(UI_GIZMO_AXIS axis) {
    return ui_sys.gizmo_ring_radius + (f32)(axis - UI_GIZMO_AXIS_X) * ui_sys.gizmo_ring_radius_step;
}

INTERNAL f32 _ui_gizmo_world_per_px(Vector3 pivot) {
    if (graphics_sys.camera.projection == CAMERA_ORTHOGRAPHIC) {
        return graphics_sys.camera.fovy / (f32)screen_height;
    }

    f32 dist = Vector3Distance(pivot, graphics_sys.camera.position);
    return 2.0f * tanf(graphics_sys.camera.fovy * 0.5f * DEG2RAD) * dist / (f32)screen_height;
}

INLINE void _ui_gizmo_axis_basis(Vector3 axis, Vector3* out_u, Vector3* out_v) {
    assert(out_u != NULL);
    assert(out_v != NULL);

    Vector3 helper = (fabsf(axis.y) > 0.9f) ? (Vector3){ 1.0f, 0.0f, 0.0f } : (Vector3){ 0.0f, 1.0f, 0.0f };
    *out_u = Vector3Normalize(Vector3CrossProduct(helper, axis));
    *out_v = Vector3CrossProduct(axis, *out_u);
}

INTERNAL f32 _ui_dist_point_segment(Vector2 p, Vector2 a, Vector2 b) {
    Vector2 ab = Vector2Subtract(b, a);
    f32 len_sq = Vector2DotProduct(ab, ab);
    if (len_sq <= 0.0001f) { return Vector2Distance(p, a); }

    f32 t = Clamp(Vector2DotProduct(Vector2Subtract(p, a), ab) / len_sq, 0.0f, 1.0f);
    return Vector2Distance(p, Vector2Add(a, Vector2Scale(ab, t)));
}

INTERNAL bool _ui_ray_plane_point(Vector2 screen_pos, Vector3 plane_point, Vector3 plane_normal, Vector3* out_point) {
    assert(out_point != NULL);

    Ray ray = GetScreenToWorldRay(screen_pos, graphics_sys.camera);
    f32 denom = Vector3DotProduct(ray.direction, plane_normal);
    if (fabsf(denom) < 0.0001f) { return false; }

    f32 t = Vector3DotProduct(Vector3Subtract(plane_point, ray.position), plane_normal) / denom;
    if (t <= 0.0f) { return false; }

    *out_point = Vector3Add(ray.position, Vector3Scale(ray.direction, t));
    return true;
}

INLINE Vector3 _ui_gizmo_plane_normal(UI_GIZMO_MODE mode, Vector3 axis_dir) {
    if (mode == UI_GIZMO_MODE_ROTATE) {
        return axis_dir;
    }
    return Vector3Normalize(Vector3Subtract(graphics_sys.camera.target, graphics_sys.camera.position));
}

INLINE f32 _ui_gizmo_drag_value(UI_GIZMO_MODE mode, Vector3 pivot, Vector3 axis_dir, Vector3 hit) {
    Vector3 to_hit = Vector3Subtract(hit, pivot);
    if (mode == UI_GIZMO_MODE_ROTATE) {
        Vector3 u, v;
        _ui_gizmo_axis_basis(axis_dir, &u, &v);
        return atan2f(Vector3DotProduct(to_hit, v), Vector3DotProduct(to_hit, u));
    }
    return Vector3DotProduct(to_hit, axis_dir);
}

INTERNAL bool _ui_gizmo_pick(UI_GIZMO_AXIS* out_axis, ObjectKey* out_key) {
    assert(out_axis != NULL);
    assert(out_key != NULL);

    Vector2 mouse_pos = input_mouse_pos();
    f32 best_dist = ui_sys.gizmo_pick_dist;
    UI_GIZMO_AXIS best_axis = UI_GIZMO_AXIS_NONE;
    ObjectKey best_key = OBJECT_STUB_KEY;

    for (i32 i = 0; i < ui_sys.selected_object_key_list.len; i++) {
        ObjectKey key = ui_sys.selected_object_key_list.buf[i];
        Vector3 pivot = object_get(key)->frame_pos;

        for (i32 axis_idx = UI_GIZMO_AXIS_X; axis_idx <= UI_GIZMO_AXIS_Z; axis_idx++) {
            UI_GIZMO_AXIS axis = (UI_GIZMO_AXIS)axis_idx;
            Vector3 dir = _ui_gizmo_axis_dir(axis);

            if (ui_sys.gizmo_mode == UI_GIZMO_MODE_ROTATE) {
                Vector3 u, v;
                _ui_gizmo_axis_basis(dir, &u, &v);
                f32 ring_radius = _ui_gizmo_ring_radius(axis);
                Vector2 prev = GetWorldToScreen(
                    Vector3Add(pivot, Vector3Scale(u, ring_radius)), graphics_sys.camera);
                for (i32 seg = 1; seg <= ui_sys.gizmo_ring_seg_num; seg++) {
                    f32 angle = (f32)seg / (f32)ui_sys.gizmo_ring_seg_num * 2.0f * PI;
                    Vector3 ring_point = Vector3Add(pivot,
                        Vector3Add(Vector3Scale(u, cosf(angle) * ring_radius),
                                   Vector3Scale(v, sinf(angle) * ring_radius)));
                    Vector2 cur = GetWorldToScreen(ring_point, graphics_sys.camera);

                    f32 dist = _ui_dist_point_segment(mouse_pos, prev, cur);
                    if (dist < best_dist) {
                        best_dist = dist;
                        best_axis = axis;
                        best_key  = key;
                    }
                    prev = cur;
                }
            } else {
                Vector2 begin = GetWorldToScreen(pivot, graphics_sys.camera);
                Vector2 end   = GetWorldToScreen(Vector3Add(pivot, Vector3Scale(dir, ui_sys.gizmo_arrow_len)), graphics_sys.camera);
                f32 dist = _ui_dist_point_segment(mouse_pos, begin, end);
                if (dist < best_dist) {
                    best_dist = dist;
                    best_axis = axis;
                    best_key  = key;
                }
            }
        }
    }

    if (best_axis == UI_GIZMO_AXIS_NONE) { return false; }

    *out_axis = best_axis;
    *out_key  = best_key;
    return true;
}

INTERNAL bool _ui_gizmo_drag_begin(ObjectKey key, UI_GIZMO_AXIS axis) {
    Vector3 pivot    = object_get(key)->frame_pos;
    Vector3 axis_dir = _ui_gizmo_axis_dir(axis);
    Vector3 normal   = _ui_gizmo_plane_normal(ui_sys.gizmo_mode, axis_dir);

    Vector3 hit = { 0.0f, 0.0f, 0.0f };
    if (!_ui_ray_plane_point(input_mouse_pos(), pivot, normal, &hit)) { return false; }

    ui_sys.gizmo_axis        = axis;
    ui_sys.gizmo_hover_key   = key;
    ui_sys.gizmo_is_dragging = true;
    ui_sys.gizmo_pivot       = pivot;
    ui_sys.gizmo_axis_dir    = axis_dir;
    ui_sys.gizmo_last_value  = _ui_gizmo_drag_value(ui_sys.gizmo_mode, pivot, axis_dir, hit);
    return true;
}

INTERNAL void _ui_gizmo_drag_update(void) {
    if (!input_is_mouse_on(MOUSE_BUTTON_LEFT)) {
        ui_sys.gizmo_is_dragging = false;
        return;
    }

    Vector3 normal = _ui_gizmo_plane_normal(ui_sys.gizmo_mode, ui_sys.gizmo_axis_dir);
    Vector3 hit = { 0.0f, 0.0f, 0.0f };
    if (!_ui_ray_plane_point(input_mouse_pos(), ui_sys.gizmo_pivot, normal, &hit)) { return; }

    f32 value = _ui_gizmo_drag_value(ui_sys.gizmo_mode, ui_sys.gizmo_pivot, ui_sys.gizmo_axis_dir, hit);
    f32 delta = value - ui_sys.gizmo_last_value;
    if (ui_sys.gizmo_mode == UI_GIZMO_MODE_ROTATE) {
        while (delta >  PI) { delta -= 2.0f * PI; }
        while (delta < -PI) { delta += 2.0f * PI; }
    }
    ui_sys.gizmo_last_value = value;
    if (fabsf(delta) < 0.000001f) { return; }

    if (ui_sys.gizmo_mode == UI_GIZMO_MODE_TRANSLATE) {
        Vector3 move = Vector3Scale(ui_sys.gizmo_axis_dir, delta);
        for (i32 i = 0; i < ui_sys.selected_object_key_list.len; i++) {
            Object* obj = object_get(ui_sys.selected_object_key_list.buf[i]);
            obj->pos           = Vector3Add(obj->pos, move);
            obj->last_tick_pos = Vector3Add(obj->last_tick_pos, move);
            obj->frame_pos     = Vector3Add(obj->frame_pos, move);
        }
    } else if (ui_sys.gizmo_mode == UI_GIZMO_MODE_ROTATE) {
        Quaternion rot_delta = QuaternionFromAxisAngle(ui_sys.gizmo_axis_dir, delta);
        for (i32 i = 0; i < ui_sys.selected_object_key_list.len; i++) {
            Object* obj = object_get(ui_sys.selected_object_key_list.buf[i]);
            obj->rot           = QuaternionNormalize(QuaternionMultiply(rot_delta, obj->rot));
            obj->last_tick_rot = QuaternionNormalize(QuaternionMultiply(rot_delta, obj->last_tick_rot));
            obj->frame_rot     = QuaternionNormalize(QuaternionMultiply(rot_delta, obj->frame_rot));
        }
    } else {
        Vector3 scale_delta = Vector3Scale(ui_sys.gizmo_axis_dir, delta);
        for (i32 i = 0; i < ui_sys.selected_object_key_list.len; i++) {
            Object* obj = object_get(ui_sys.selected_object_key_list.buf[i]);
            obj->scale.x = fmaxf(0.01f, obj->scale.x + scale_delta.x);
            obj->scale.y = fmaxf(0.01f, obj->scale.y + scale_delta.y);
            obj->scale.z = fmaxf(0.01f, obj->scale.z + scale_delta.z);
        }
    }
}

INTERNAL void _ui_draw_gizmo(ObjectKey key) {
    Object* obj = object_get(key);
    Vector3 pivot = obj->frame_pos;
    f32 world_per_px = _ui_gizmo_world_per_px(pivot);

    for (i32 axis_idx = UI_GIZMO_AXIS_X; axis_idx <= UI_GIZMO_AXIS_Z; axis_idx++) {
        UI_GIZMO_AXIS axis = (UI_GIZMO_AXIS)axis_idx;
        Vector3 dir = _ui_gizmo_axis_dir(axis);
        bool is_active = (ui_sys.gizmo_axis == axis && ui_sys.gizmo_hover_key.raw == key.raw);
        Color color = is_active ? YELLOW : _ui_gizmo_axis_color(axis);

        if (ui_sys.gizmo_mode == UI_GIZMO_MODE_TRANSLATE) {
            f32 shaft_radius = ui_sys.gizmo_arrow_width * 0.5f * world_per_px;
            f32 head_len     = fminf(ui_sys.gizmo_arrow_head_px * world_per_px, ui_sys.gizmo_arrow_len * 0.8f);
            f32 head_radius  = ui_sys.gizmo_arrow_head_px * 0.45f * world_per_px;

            Vector3 tip  = Vector3Add(pivot, Vector3Scale(dir, ui_sys.gizmo_arrow_len));
            Vector3 base = Vector3Subtract(tip, Vector3Scale(dir, head_len));

            DrawCylinderEx(pivot, base, shaft_radius, shaft_radius, 8, color);
            DrawCylinderEx(base, tip, head_radius, 0.0f, 12, color);
        } else if (ui_sys.gizmo_mode == UI_GIZMO_MODE_ROTATE) {
            Vector3 u, v;
            _ui_gizmo_axis_basis(dir, &u, &v);
            f32 ring_radius = _ui_gizmo_ring_radius(axis);
            f32 tube_radius = ui_sys.gizmo_ring_width * 0.5f * world_per_px;

            Vector3 prev = Vector3Add(pivot, Vector3Scale(u, ring_radius));
            for (i32 seg = 1; seg <= ui_sys.gizmo_ring_seg_num; seg++) {
                f32 angle = (f32)seg / (f32)ui_sys.gizmo_ring_seg_num * 2.0f * PI;
                Vector3 cur = Vector3Add(pivot,
                    Vector3Add(Vector3Scale(u, cosf(angle) * ring_radius),
                               Vector3Scale(v, sinf(angle) * ring_radius)));
                DrawCylinderEx(prev, cur, tube_radius, tube_radius, 6, color);
                prev = cur;
            }
        } else {
            f32 shaft_radius = ui_sys.gizmo_arrow_width * 0.5f * world_per_px;
            f32 cap_size     = ui_sys.gizmo_scale_cap_px * world_per_px;
            Vector3 tip      = Vector3Add(pivot, Vector3Scale(dir, ui_sys.gizmo_arrow_len));

            DrawCylinderEx(pivot, tip, shaft_radius, shaft_radius, 8, color);
            DrawCube(tip, cap_size, cap_size, cap_size, color);
        }
    }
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

INTERNAL void ui_update_frame(void) {
    if (engine_mode != ENGINE_MODE_EDITOR) {
        ui_sys.is_selecting      = false;
        ui_sys.is_dragbox        = false;
        ui_sys.gizmo_is_dragging = false;
        ui_sys.gizmo_axis        = UI_GIZMO_AXIS_NONE;
        ui_sys.gizmo_hover_key   = OBJECT_STUB_KEY;
        return;
    }

    ui_sys.select_mode = UI_SELECT_MODE_RESET;
    if (input_is_key_on(KEY_LEFT_SHIFT)) { ui_sys.select_mode = UI_SELECT_MODE_ADD; }
    if (input_is_key_on(KEY_LEFT_ALT))   { ui_sys.select_mode = UI_SELECT_MODE_SUB; }

    if (ui_sys.gizmo_is_dragging) {
        _ui_gizmo_drag_update();
        return;
    }

    if (input_is_key_down(KEY_ONE))   { ui_sys.gizmo_mode = UI_GIZMO_MODE_TRANSLATE; }
    if (input_is_key_down(KEY_TWO))   { ui_sys.gizmo_mode = UI_GIZMO_MODE_ROTATE; }
    if (input_is_key_down(KEY_THREE)) { ui_sys.gizmo_mode = UI_GIZMO_MODE_SCALE; }

    UI_GIZMO_AXIS hover_axis = UI_GIZMO_AXIS_NONE;
    ObjectKey     hover_key  = OBJECT_STUB_KEY;
    if (_ui_gizmo_pick(&hover_axis, &hover_key)) {
        ui_sys.gizmo_axis      = hover_axis;
        ui_sys.gizmo_hover_key = hover_key;
    } else {
        ui_sys.gizmo_axis      = UI_GIZMO_AXIS_NONE;
        ui_sys.gizmo_hover_key = OBJECT_STUB_KEY;
    }

    Vector2 mouse_pos = input_mouse_pos();

    if (input_is_mouse_down(MOUSE_BUTTON_LEFT)) {
        if (ui_sys.gizmo_axis != UI_GIZMO_AXIS_NONE &&
            _ui_gizmo_drag_begin(ui_sys.gizmo_hover_key, ui_sys.gizmo_axis)) {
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
                _ui_draw_gizmo(ui_sys.selected_object_key_list.buf[i]);
            }
        } EndMode3D();
    }
}

#endif
