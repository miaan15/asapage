#ifndef ENGINE_INPUT_H
#define ENGINE_INPUT_H

#include "internal.h"

#define INPUT_MAX_KEYBOARD_KEY_NUM  512
#define INPUT_MAX_MOUSE_BUTTON_NUM  8

// the input has "cache" mechanism
// user's input can only be read in frame update, but usually input used for tick update (for gameplay/physics/...).
// "cache" is when the input between 2 tick preserved until the next tick happens
typedef struct {
    u8* cache_keyboard_state; // state as bitmask: 0-down, 1-on, 2-up
    u8* tick_keyboard_state;
    i32 keyboard_key_num;

    u8* cache_mouse_state;
    u8* tick_mouse_state;
    i32 mouse_button_num;
} InputSys;

GLOBAL InputSys input_sys;

#define _INPUT_CACHE_DOWN_STATE 0x1
#define _INPUT_CACHE_ON_STATE   0x2
#define _INPUT_CACHE_UP_STATE   0x4

INTERNAL void input_sys_init(void) {
    input_sys.keyboard_key_num      = INPUT_MAX_KEYBOARD_KEY_NUM;
    input_sys.cache_keyboard_state  = (u8*)omni_arena_alloc(input_sys.keyboard_key_num * sizeof(u8));
    input_sys.tick_keyboard_state   = (u8*)omni_arena_alloc(input_sys.keyboard_key_num * sizeof(u8));

    input_sys.mouse_button_num      = INPUT_MAX_MOUSE_BUTTON_NUM;
    input_sys.cache_mouse_state     = (u8*)omni_arena_alloc(input_sys.mouse_button_num * sizeof(u8));
    input_sys.tick_mouse_state      = (u8*)omni_arena_alloc(input_sys.mouse_button_num * sizeof(u8));
}

// helper
INLINE bool _input_has_bit(u8 x, u8 m)      { return (x & m) != 0; } // ONLY USE FOR 1-BIT BITMASK
INLINE bool _input_cache_is_down(u8 state)  { return _input_has_bit(state, _INPUT_CACHE_DOWN_STATE); }
INLINE bool _input_cache_is_on(u8 state)    { return _input_has_bit(state, _INPUT_CACHE_ON_STATE); }
INLINE bool _input_cache_is_up(u8 state) {
    bool is_on = _input_has_bit(state, _INPUT_CACHE_ON_STATE);
    bool is_up = _input_has_bit(state, _INPUT_CACHE_UP_STATE);
    return is_up && !is_on;
}

INTERNAL void _input_sync_tick_buffer(u8* cache, u8* tick, i32 count) {
    for (i32 i = 0; i < count; i++) {
        u8 state = cache[i];
        tick[i] = (_input_cache_is_down(state) ? _INPUT_CACHE_DOWN_STATE : 0) |
                  (_input_cache_is_on(state)   ? _INPUT_CACHE_ON_STATE   : 0) |
                  (_input_cache_is_up(state)   ? _INPUT_CACHE_UP_STATE   : 0);

        // if a button/key is "down" and "up" before a tick, delay the "up" state for 1 tick
        cache[i] = (_input_has_bit(state, _INPUT_CACHE_ON_STATE) &&
                    _input_has_bit(state, _INPUT_CACHE_UP_STATE))
                       ? _INPUT_CACHE_UP_STATE
                       : 0;
    }
}

// keyboard
INLINE bool input_is_key_down(i32 key)      { return IsKeyPressed(key); }
INLINE bool input_is_key_on(i32 key)        { return IsKeyDown(key); }
INLINE bool input_is_key_up(i32 key)        { return IsKeyReleased(key); }

INLINE bool input_is_key_down_tick(i32 key) { return _input_has_bit(input_sys.tick_keyboard_state[key], _INPUT_CACHE_DOWN_STATE); }
INLINE bool input_is_key_on_tick(i32 key)   { return _input_has_bit(input_sys.tick_keyboard_state[key], _INPUT_CACHE_ON_STATE); }
INLINE bool input_is_key_up_tick(i32 key)   { return _input_has_bit(input_sys.tick_keyboard_state[key], _INPUT_CACHE_UP_STATE); }

// mouse
INLINE bool input_is_mouse_down(i32 button) { return IsMouseButtonPressed(button); }
INLINE bool input_is_mouse_on(i32 button)   { return IsMouseButtonDown(button); }
INLINE bool input_is_mouse_up(i32 button)   { return IsMouseButtonReleased(button); }

INLINE bool input_is_mouse_down_tick(i32 button) { return _input_has_bit(input_sys.tick_mouse_state[button], _INPUT_CACHE_DOWN_STATE); }
INLINE bool input_is_mouse_on_tick(i32 button)   { return _input_has_bit(input_sys.tick_mouse_state[button], _INPUT_CACHE_ON_STATE); }
INLINE bool input_is_mouse_up_tick(i32 button)   { return _input_has_bit(input_sys.tick_mouse_state[button], _INPUT_CACHE_UP_STATE); }

INLINE Vector2 input_mouse_pos(void)        { return GetMousePosition(); }
INLINE Vector2 input_mouse_delta(void)      { return GetMouseDelta(); }
INLINE f32     input_mouse_wheel(void)      { return GetMouseWheelMove(); }

// update
INTERNAL void input_update_frame(void) {
    for (i32 i = 0; i < input_sys.keyboard_key_num; i++) {
        bool is_down = input_is_key_down(i);
        bool is_on   = input_is_key_on(i);
        bool is_up   = input_is_key_up(i);
        input_sys.cache_keyboard_state[i] |= (is_down ? _INPUT_CACHE_DOWN_STATE : 0) |
                                             (is_on   ? _INPUT_CACHE_ON_STATE   : 0) |
                                             (is_up   ? _INPUT_CACHE_UP_STATE   : 0);
    }

    for (i32 i = 0; i < input_sys.mouse_button_num; i++) {
        bool is_down = input_is_mouse_down(i);
        bool is_on   = input_is_mouse_on(i);
        bool is_up   = input_is_mouse_up(i);
        input_sys.cache_mouse_state[i] |= (is_down ? _INPUT_CACHE_DOWN_STATE : 0) |
                                          (is_on   ? _INPUT_CACHE_ON_STATE   : 0) |
                                          (is_up   ? _INPUT_CACHE_UP_STATE   : 0);
    }
}

INTERNAL void input_update_tick(void) {
    _input_sync_tick_buffer(input_sys.cache_keyboard_state, input_sys.tick_keyboard_state, input_sys.keyboard_key_num);
    _input_sync_tick_buffer(input_sys.cache_mouse_state,    input_sys.tick_mouse_state,    input_sys.mouse_button_num);
}

#endif
