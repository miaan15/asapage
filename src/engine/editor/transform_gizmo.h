#ifndef ENGINE_EDITOR_TRANSFORM_GIZMO_H
#define ENGINE_EDITOR_TRANSFORM_GIZMO_H

#include "../input.h"
#include "../graphics/graphics.h"

typedef enum {
    GIZMO_MODE_TRANSLATE = 0,
    GIZMO_MODE_ROTATE,
    GIZMO_MODE_SCALE,
} GIZMO_MODE;

typedef enum {
    GIZMO_AXIS_NONE = 0,
    GIZMO_AXIS_X,
    GIZMO_AXIS_Y,
    GIZMO_AXIS_Z,
} GIZMO_AXIS;

typedef struct {
    f32 arrow_len;
    f32 ring_radius;
    f32 ring_radius_step;
    i32 ring_seg_num;
    f32 pick_dist;
    f32 arrow_head_px;
    f32 arrow_width;
    f32 ring_width;
    f32 scale_cap_px;
} GizmoDesc;

#define GIZMO_DESC_DEFAULT ((GizmoDesc){ \
    .arrow_len        = 1.5f,            \
    .ring_radius      = 1.9f,            \
    .ring_radius_step = 0.25f,           \
    .ring_seg_num     = 48,              \
    .pick_dist        = 8.0f,            \
    .arrow_head_px    = 18.0f,           \
    .arrow_width      = 15.0f,           \
    .ring_width       = 9.0f,            \
    .scale_cap_px     = 14.0f,           \
})

typedef struct {
    f32         arrow_len;
    f32         ring_radius;
    f32         ring_radius_step;
    i32         ring_seg_num;
    f32         pick_dist;
    f32         arrow_head_px;
    f32         arrow_width;
    f32         ring_width;
    f32         scale_cap_px;

    GIZMO_MODE  mode;
    GIZMO_AXIS  axis;
    ObjectKey   hover_key;
    bool        is_dragging;
    Vector3     pivot;
    Vector3     axis_dir;
    f32         last_value;
} GizmoSys;

GLOBAL GizmoSys gizmo_sys;

INTERNAL void gizmo_reset(void) {
    gizmo_sys.is_dragging = false;
    gizmo_sys.axis        = GIZMO_AXIS_NONE;
    gizmo_sys.hover_key   = OBJECT_STUB_KEY;
}

INTERNAL void gizmo_init(GizmoDesc* desc) {
    assert(desc != NULL);

    gizmo_sys.arrow_len        = desc->arrow_len;
    gizmo_sys.ring_radius      = desc->ring_radius;
    gizmo_sys.ring_radius_step = desc->ring_radius_step;
    gizmo_sys.ring_seg_num     = desc->ring_seg_num;
    gizmo_sys.pick_dist        = desc->pick_dist;
    gizmo_sys.arrow_head_px    = desc->arrow_head_px;
    gizmo_sys.arrow_width      = desc->arrow_width;
    gizmo_sys.ring_width       = desc->ring_width;
    gizmo_sys.scale_cap_px     = desc->scale_cap_px;

    gizmo_sys.mode = GIZMO_MODE_TRANSLATE;
    gizmo_reset();
}

INTERNAL Vector3 _gizmo_axis_dir(GIZMO_AXIS axis) {
    switch (axis) {
    case GIZMO_AXIS_X: { return (Vector3){ 1.0f, 0.0f, 0.0f }; } break;
    case GIZMO_AXIS_Y: { return (Vector3){ 0.0f, 1.0f, 0.0f }; } break;
    case GIZMO_AXIS_Z: { return (Vector3){ 0.0f, 0.0f, 1.0f }; } break;
    default:           { return (Vector3){ 0.0f, 0.0f, 0.0f }; } break;
    }
}

INTERNAL Color _gizmo_axis_color(GIZMO_AXIS axis) {
    switch (axis) {
    case GIZMO_AXIS_X: { return RED; }   break;
    case GIZMO_AXIS_Y: { return GREEN; } break;
    case GIZMO_AXIS_Z: { return BLUE; }  break;
    default:           { return WHITE; } break;
    }
}

INLINE f32 _gizmo_ring_radius(GIZMO_AXIS axis) {
    return gizmo_sys.ring_radius + (f32)(axis - GIZMO_AXIS_X) * gizmo_sys.ring_radius_step;
}

INTERNAL f32 _gizmo_world_per_px(Vector3 pivot) {
    if (graphics_sys.camera.projection == CAMERA_ORTHOGRAPHIC) {
        return graphics_sys.camera.fovy / (f32)screen_height;
    }

    f32 dist = Vector3Distance(pivot, graphics_sys.camera.position);
    return 2.0f * tanf(graphics_sys.camera.fovy * 0.5f * DEG2RAD) * dist / (f32)screen_height;
}

INLINE void _gizmo_axis_basis(Vector3 axis, Vector3* out_u, Vector3* out_v) {
    assert(out_u != NULL);
    assert(out_v != NULL);

    Vector3 helper = (fabsf(axis.y) > 0.9f) ? (Vector3){ 1.0f, 0.0f, 0.0f } : (Vector3){ 0.0f, 1.0f, 0.0f };
    *out_u = Vector3Normalize(Vector3CrossProduct(helper, axis));
    *out_v = Vector3CrossProduct(axis, *out_u);
}

INTERNAL f32 _gizmo_dist_point_segment(Vector2 p, Vector2 a, Vector2 b) {
    Vector2 ab = Vector2Subtract(b, a);
    f32 len_sq = Vector2DotProduct(ab, ab);
    if (len_sq <= 0.0001f) { return Vector2Distance(p, a); }

    f32 t = Clamp(Vector2DotProduct(Vector2Subtract(p, a), ab) / len_sq, 0.0f, 1.0f);
    return Vector2Distance(p, Vector2Add(a, Vector2Scale(ab, t)));
}

INTERNAL bool _gizmo_ray_plane_point(Vector2 screen_pos, Vector3 plane_point, Vector3 plane_normal, Vector3* out_point) {
    assert(out_point != NULL);

    Ray ray = GetScreenToWorldRay(screen_pos, graphics_sys.camera);
    f32 denom = Vector3DotProduct(ray.direction, plane_normal);
    if (fabsf(denom) < 0.0001f) { return false; }

    f32 t = Vector3DotProduct(Vector3Subtract(plane_point, ray.position), plane_normal) / denom;
    if (t <= 0.0f) { return false; }

    *out_point = Vector3Add(ray.position, Vector3Scale(ray.direction, t));
    return true;
}

INLINE Vector3 _gizmo_plane_normal(GIZMO_MODE mode, Vector3 axis_dir) {
    if (mode == GIZMO_MODE_ROTATE) {
        return axis_dir;
    }
    return Vector3Normalize(Vector3Subtract(graphics_sys.camera.target, graphics_sys.camera.position));
}

INLINE f32 _gizmo_drag_value(GIZMO_MODE mode, Vector3 pivot, Vector3 axis_dir, Vector3 hit) {
    Vector3 to_hit = Vector3Subtract(hit, pivot);
    if (mode == GIZMO_MODE_ROTATE) {
        Vector3 u, v;
        _gizmo_axis_basis(axis_dir, &u, &v);
        return atan2f(Vector3DotProduct(to_hit, v), Vector3DotProduct(to_hit, u));
    }
    return Vector3DotProduct(to_hit, axis_dir);
}

INTERNAL bool gizmo_pick(ObjectKey* keys, i32 len, GIZMO_AXIS* out_axis, ObjectKey* out_key) {
    assert(out_axis != NULL);
    assert(out_key != NULL);

    Vector2 mouse_pos = input_mouse_pos();
    f32 best_dist = gizmo_sys.pick_dist;
    GIZMO_AXIS best_axis = GIZMO_AXIS_NONE;
    ObjectKey best_key = OBJECT_STUB_KEY;

    for (i32 i = 0; i < len; i++) {
        ObjectKey key = keys[i];
        Vector3 pivot = object_get(key)->frame_pos;

        for (i32 axis_idx = GIZMO_AXIS_X; axis_idx <= GIZMO_AXIS_Z; axis_idx++) {
            GIZMO_AXIS axis = (GIZMO_AXIS)axis_idx;
            Vector3 dir = _gizmo_axis_dir(axis);

            if (gizmo_sys.mode == GIZMO_MODE_ROTATE) {
                Vector3 u, v;
                _gizmo_axis_basis(dir, &u, &v);
                f32 ring_radius = _gizmo_ring_radius(axis);
                Vector2 prev = GetWorldToScreen(
                    Vector3Add(pivot, Vector3Scale(u, ring_radius)), graphics_sys.camera);
                for (i32 seg = 1; seg <= gizmo_sys.ring_seg_num; seg++) {
                    f32 angle = (f32)seg / (f32)gizmo_sys.ring_seg_num * 2.0f * PI;
                    Vector3 ring_point = Vector3Add(pivot,
                        Vector3Add(Vector3Scale(u, cosf(angle) * ring_radius),
                                   Vector3Scale(v, sinf(angle) * ring_radius)));
                    Vector2 cur = GetWorldToScreen(ring_point, graphics_sys.camera);

                    f32 dist = _gizmo_dist_point_segment(mouse_pos, prev, cur);
                    if (dist < best_dist) {
                        best_dist = dist;
                        best_axis = axis;
                        best_key  = key;
                    }
                    prev = cur;
                }
            } else {
                Vector2 begin = GetWorldToScreen(pivot, graphics_sys.camera);
                Vector2 end   = GetWorldToScreen(Vector3Add(pivot, Vector3Scale(dir, gizmo_sys.arrow_len)), graphics_sys.camera);
                f32 dist = _gizmo_dist_point_segment(mouse_pos, begin, end);
                if (dist < best_dist) {
                    best_dist = dist;
                    best_axis = axis;
                    best_key  = key;
                }
            }
        }
    }

    if (best_axis == GIZMO_AXIS_NONE) { return false; }

    *out_axis = best_axis;
    *out_key  = best_key;
    return true;
}

INTERNAL bool gizmo_drag_begin(ObjectKey key, GIZMO_AXIS axis) {
    Vector3 pivot    = object_get(key)->frame_pos;
    Vector3 axis_dir = _gizmo_axis_dir(axis);
    Vector3 normal   = _gizmo_plane_normal(gizmo_sys.mode, axis_dir);

    Vector3 hit = { 0.0f, 0.0f, 0.0f };
    if (!_gizmo_ray_plane_point(input_mouse_pos(), pivot, normal, &hit)) { return false; }

    gizmo_sys.axis        = axis;
    gizmo_sys.hover_key   = key;
    gizmo_sys.is_dragging = true;
    gizmo_sys.pivot       = pivot;
    gizmo_sys.axis_dir    = axis_dir;
    gizmo_sys.last_value  = _gizmo_drag_value(gizmo_sys.mode, pivot, axis_dir, hit);
    return true;
}

INTERNAL void gizmo_drag_update(ObjectKey* keys, i32 len) {
    if (!input_is_mouse_on(MOUSE_BUTTON_LEFT)) {
        gizmo_sys.is_dragging = false;
        return;
    }

    Vector3 normal = _gizmo_plane_normal(gizmo_sys.mode, gizmo_sys.axis_dir);
    Vector3 hit = { 0.0f, 0.0f, 0.0f };
    if (!_gizmo_ray_plane_point(input_mouse_pos(), gizmo_sys.pivot, normal, &hit)) { return; }

    f32 value = _gizmo_drag_value(gizmo_sys.mode, gizmo_sys.pivot, gizmo_sys.axis_dir, hit);
    f32 delta = value - gizmo_sys.last_value;
    if (gizmo_sys.mode == GIZMO_MODE_ROTATE) {
        while (delta >  PI) { delta -= 2.0f * PI; }
        while (delta < -PI) { delta += 2.0f * PI; }
    }
    gizmo_sys.last_value = value;
    if (fabsf(delta) < 0.000001f) { return; }

    if (gizmo_sys.mode == GIZMO_MODE_TRANSLATE) {
        Vector3 move = Vector3Scale(gizmo_sys.axis_dir, delta);
        for (i32 i = 0; i < len; i++) {
            Object* obj = object_get(keys[i]);
            obj->pos           = Vector3Add(obj->pos, move);
            obj->last_tick_pos = Vector3Add(obj->last_tick_pos, move);
            obj->frame_pos     = Vector3Add(obj->frame_pos, move);
        }
    } else if (gizmo_sys.mode == GIZMO_MODE_ROTATE) {
        Quaternion rot_delta = QuaternionFromAxisAngle(gizmo_sys.axis_dir, delta);
        for (i32 i = 0; i < len; i++) {
            Object* obj = object_get(keys[i]);
            obj->rot           = QuaternionNormalize(QuaternionMultiply(rot_delta, obj->rot));
            obj->last_tick_rot = QuaternionNormalize(QuaternionMultiply(rot_delta, obj->last_tick_rot));
            obj->frame_rot     = QuaternionNormalize(QuaternionMultiply(rot_delta, obj->frame_rot));
        }
    } else {
        Vector3 scale_delta = Vector3Scale(gizmo_sys.axis_dir, delta);
        for (i32 i = 0; i < len; i++) {
            Object* obj = object_get(keys[i]);
            obj->scale.x = fmaxf(0.01f, obj->scale.x + scale_delta.x);
            obj->scale.y = fmaxf(0.01f, obj->scale.y + scale_delta.y);
            obj->scale.z = fmaxf(0.01f, obj->scale.z + scale_delta.z);
        }
    }
}

INTERNAL void gizmo_draw(ObjectKey key) {
    Object* obj = object_get(key);
    Vector3 pivot = obj->frame_pos;
    f32 world_per_px = _gizmo_world_per_px(pivot);

    for (i32 axis_idx = GIZMO_AXIS_X; axis_idx <= GIZMO_AXIS_Z; axis_idx++) {
        GIZMO_AXIS axis = (GIZMO_AXIS)axis_idx;
        Vector3 dir = _gizmo_axis_dir(axis);
        bool is_active = (gizmo_sys.axis == axis && gizmo_sys.hover_key.raw == key.raw);
        Color color = is_active ? YELLOW : _gizmo_axis_color(axis);

        if (gizmo_sys.mode == GIZMO_MODE_TRANSLATE) {
            f32 shaft_radius = gizmo_sys.arrow_width * 0.5f * world_per_px;
            f32 head_len     = fminf(gizmo_sys.arrow_head_px * world_per_px, gizmo_sys.arrow_len * 0.8f);
            f32 head_radius  = gizmo_sys.arrow_head_px * 0.45f * world_per_px;

            Vector3 tip  = Vector3Add(pivot, Vector3Scale(dir, gizmo_sys.arrow_len));
            Vector3 base = Vector3Subtract(tip, Vector3Scale(dir, head_len));

            DrawCylinderEx(pivot, base, shaft_radius, shaft_radius, 8, color);
            DrawCylinderEx(base, tip, head_radius, 0.0f, 12, color);
        } else if (gizmo_sys.mode == GIZMO_MODE_ROTATE) {
            Vector3 u, v;
            _gizmo_axis_basis(dir, &u, &v);
            f32 ring_radius = _gizmo_ring_radius(axis);
            f32 tube_radius = gizmo_sys.ring_width * 0.5f * world_per_px;

            Vector3 prev = Vector3Add(pivot, Vector3Scale(u, ring_radius));
            for (i32 seg = 1; seg <= gizmo_sys.ring_seg_num; seg++) {
                f32 angle = (f32)seg / (f32)gizmo_sys.ring_seg_num * 2.0f * PI;
                Vector3 cur = Vector3Add(pivot,
                    Vector3Add(Vector3Scale(u, cosf(angle) * ring_radius),
                               Vector3Scale(v, sinf(angle) * ring_radius)));
                DrawCylinderEx(prev, cur, tube_radius, tube_radius, 6, color);
                prev = cur;
            }
        } else {
            f32 shaft_radius = gizmo_sys.arrow_width * 0.5f * world_per_px;
            f32 cap_size     = gizmo_sys.scale_cap_px * world_per_px;
            Vector3 tip      = Vector3Add(pivot, Vector3Scale(dir, gizmo_sys.arrow_len));

            DrawCylinderEx(pivot, tip, shaft_radius, shaft_radius, 8, color);
            DrawCube(tip, cap_size, cap_size, cap_size, color);
        }
    }
}

#endif
