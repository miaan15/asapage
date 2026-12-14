#ifndef ENGINE_REPLAY_REPLAY_H
#define ENGINE_REPLAY_REPLAY_H

#include "../core/internal.h"

#define REPLAY_REGION_CAP_DEFAULT   64
#define REPLAY_FRAME_CAP_DEFAULT    256
#define REPLAY_PATCH_CAP_DEFAULT    16384
#define REPLAY_NAME_MAX_LEN         256 // 255 chars + null terminator
#define REPLAY_CELL_SIZE            MAX_ALIGN
#define REPLAY_REGION_NONE          (-1)

typedef struct {
    char*   name;
    void*   ptr;
    usize   size;
    usize   element_size;
    usize   reserve;
    u8*     shadow_buf;
    i8      alive;
} ReplayRegion;

typedef struct {
    u8      old_data[REPLAY_CELL_SIZE];
    u8      new_data[REPLAY_CELL_SIZE];
    u32     offset;
    u16     size;
    u16     region_idx;
} ReplayPatch;

typedef struct {
    u32     patch_start;
    u32     patch_num;
} ReplayFrame;

typedef struct {
    char*         name_buf;

    ReplayRegion* regions;
    i32           region_cap;
    i32           region_len;

    ReplayPatch*  patches;
    i32           patch_cap;
    i32           patch_head;
    i32           patch_tail;
    i32           patch_len;

    ReplayFrame*  frames;
    i32           frame_cap;
    i32           frame_head;
    i32           frame_len;
    i32           cursor;       // -1 = before oldest frame
} ReplaySys;

GLOBAL ReplaySys replay_sys;

typedef struct {
    i32 region_cap;
    i32 frame_cap;
    i32 patch_cap;
} ReplayDesc;

#define REPLAY_DESC_DEFAULT ((ReplayDesc){      \
    .region_cap = REPLAY_REGION_CAP_DEFAULT,    \
    .frame_cap  = REPLAY_FRAME_CAP_DEFAULT,     \
    .patch_cap  = REPLAY_PATCH_CAP_DEFAULT,     \
})

INTERNAL void replay_sys_init(ReplayDesc* desc) {
    assert(desc != NULL);
    assert(desc->region_cap > 0);
    assert(desc->frame_cap > 0);
    assert(desc->patch_cap > 0);

    replay_sys.name_buf = (char*)omni_arena_alloc(REPLAY_NAME_MAX_LEN * desc->region_cap);
    replay_sys.regions  = (ReplayRegion*)omni_arena_alloc(sizeof(ReplayRegion) * desc->region_cap);
    replay_sys.patches  = (ReplayPatch*)omni_arena_alloc(sizeof(ReplayPatch) * desc->patch_cap);
    replay_sys.frames   = (ReplayFrame*)omni_arena_alloc(sizeof(ReplayFrame) * desc->frame_cap);

    replay_sys.region_cap = desc->region_cap;
    replay_sys.region_len = 0;

    replay_sys.patch_cap  = desc->patch_cap;
    replay_sys.patch_head = 0;
    replay_sys.patch_tail = 0;
    replay_sys.patch_len  = 0;

    replay_sys.frame_cap  = desc->frame_cap;
    replay_sys.frame_head = 0;
    replay_sys.frame_len  = 0;
    replay_sys.cursor     = -1;

    mem_zero(replay_sys.name_buf, REPLAY_NAME_MAX_LEN * desc->region_cap);
    mem_zero(replay_sys.regions, sizeof(ReplayRegion) * desc->region_cap);
    mem_zero(replay_sys.patches, sizeof(ReplayPatch) * desc->patch_cap);
    mem_zero(replay_sys.frames,  sizeof(ReplayFrame) * desc->frame_cap);

    log_debug("Replay: Initialized; region_cap = [%d]; frame_cap = [%d]; patch_cap = [%d]",
              desc->region_cap, desc->frame_cap, desc->patch_cap);
}

// helper
INTERNAL bool _replay_range_overlap(void* a, usize a_size, void* b, usize b_size) {
    if (a == NULL || b == NULL || a_size == 0 || b_size == 0) { return false; }

    uptr a_start = (uptr)a;
    uptr a_end   = a_start + a_size;
    uptr b_start = (uptr)b;
    uptr b_end   = b_start + b_size;
    return a_start < b_end && b_start < a_end;
}

INTERNAL ReplayFrame* _replay_frame_at(i32 i) {
    i32 idx = (replay_sys.frame_head - replay_sys.frame_len + replay_sys.frame_cap + i) % replay_sys.frame_cap;
    return &replay_sys.frames[idx];
}

INTERNAL bool _replay_cell_changed(ReplayRegion* region, usize offset, usize size) {
    const u8* mem = (const u8*)region->ptr + offset;
    for (usize i = 0; i < size; i++) {
        if (mem[i] != region->shadow_buf[offset + i]) { return true; }
    }
    return false;
}

INTERNAL void _replay_evict_oldest() {
    if (replay_sys.frame_len <= 0) { return; }

    ReplayFrame* frame = _replay_frame_at(0);
    i32 patch_num = (i32)frame->patch_num;

    replay_sys.patch_tail = (replay_sys.patch_tail + patch_num) % replay_sys.patch_cap;
    replay_sys.patch_len -= patch_num;
    replay_sys.frame_len--;

    if (replay_sys.cursor > -1) { replay_sys.cursor--; }
}

INTERNAL void _replay_truncate_future() {
    i32 truncated_num = 0;
    while (replay_sys.frame_len - 1 > replay_sys.cursor) {
        i32 idx = (replay_sys.frame_head - 1 + replay_sys.frame_cap) % replay_sys.frame_cap;
        ReplayFrame* frame = &replay_sys.frames[idx];
        i32 patch_num = (i32)frame->patch_num;

        replay_sys.patch_head = (replay_sys.patch_head - patch_num + replay_sys.patch_cap) % replay_sys.patch_cap;
        replay_sys.patch_len -= patch_num;
        replay_sys.frame_head = idx;
        replay_sys.frame_len--;
        truncated_num++;
    }
}

INTERNAL void _replay_apply_patch(ReplayPatch* patch, bool forward) {
    ReplayRegion* region = &replay_sys.regions[patch->region_idx];
    u8* src = forward ? patch->new_data : patch->old_data;
    u8* dst = (u8*)region->ptr + patch->offset;

    mem_copy(dst, src, patch->size);
    mem_copy(region->shadow_buf + patch->offset, src, patch->size);
}

INTERNAL i32 replay_register(const char* name, void* ptr, usize size, usize element_size, usize reserve) {
    if (name == NULL || name[0] == '\0') {
        log_error("replay_register: Invalid name");
        return REPLAY_REGION_NONE;
    }
    if (ptr == NULL || size == 0) {
        log_error("replay_register: Invalid region (ptr = [%p]; size = [%z])", ptr, size);
        return REPLAY_REGION_NONE;
    }
    if (element_size == 0) {
        log_error("replay_register: element_size cannot be zero");
        return REPLAY_REGION_NONE;
    }
    if (replay_sys.region_len >= replay_sys.region_cap) {
        log_error("replay_register: Out of region capacity (%d/%d)", replay_sys.region_len, replay_sys.region_cap);
        return REPLAY_REGION_NONE;
    }

    bool overlaps_self = _replay_range_overlap(ptr, size, &replay_sys, sizeof(ReplaySys)) ||
                         _replay_range_overlap(ptr, size, replay_sys.name_buf, REPLAY_NAME_MAX_LEN * replay_sys.region_cap) ||
                         _replay_range_overlap(ptr, size, replay_sys.regions, sizeof(ReplayRegion) * replay_sys.region_cap) ||
                         _replay_range_overlap(ptr, size, replay_sys.patches, sizeof(ReplayPatch) * replay_sys.patch_cap) ||
                         _replay_range_overlap(ptr, size, replay_sys.frames, sizeof(ReplayFrame) * replay_sys.frame_cap);
    if (overlaps_self) {
        log_error("replay_register: Region [%p, %z] collides with replay memory", ptr, size);
        return REPLAY_REGION_NONE;
    }

    for (i32 i = 0; i < replay_sys.region_len; i++) {
        ReplayRegion* region = &replay_sys.regions[i];
        if (!region->alive) { continue; }
        if (_replay_range_overlap(ptr, size, region->ptr, region->size) ||
            _replay_range_overlap(ptr, size, region->shadow_buf, region->size)) {
            log_error("replay_register: Region [%p, %z] collides with region [%d]", ptr, size, i);
            return REPLAY_REGION_NONE;
        }
    }

    i32 idx = replay_sys.region_len;
    replay_sys.region_len++;

    char* region_name = replay_sys.name_buf + (usize)idx * REPLAY_NAME_MAX_LEN;
    usize name_len = 0;
    while (name_len < REPLAY_NAME_MAX_LEN - 1 && name[name_len] != '\0') { name_len++; }
    if (name_len == REPLAY_NAME_MAX_LEN - 1 && name[name_len] != '\0') {
        log_warn("replay_register: Name truncated to [%d] chars", REPLAY_NAME_MAX_LEN - 1);
    }
    mem_copy(region_name, name, name_len);
    region_name[name_len] = '\0';

    ReplayRegion* region = &replay_sys.regions[idx];
    region->name         = region_name;
    region->ptr          = ptr;
    region->size         = size;
    region->element_size = element_size;
    region->reserve      = reserve;
    region->alive        = 1;
    region->shadow_buf   = (u8*)omni_arena_alloc(size);
    mem_copy(region->shadow_buf, ptr, size);

    log_debug("Registered Replay Region [%d]: name = [%S]; ptr = [%p]; size = [%z]; element_size = [%z]; reserve = [%z]",
              idx, region_name, ptr, size, element_size, reserve);
    return idx;
}

INLINE bool replay_is_at_latest() {
    return replay_sys.frame_len == 0 || replay_sys.cursor == replay_sys.frame_len - 1;
}

INTERNAL void replay_watch() {
    if (replay_sys.patches == NULL) { return; }
    if (replay_sys.region_len <= 0)  { return; }

    if (!replay_is_at_latest()) { _replay_truncate_future(); }

    i32 patch_num = 0;
    for (i32 i = 0; i < replay_sys.region_len; i++) {
        ReplayRegion* region = &replay_sys.regions[i];
        if (!region->alive) { continue; }

        for (usize offset = 0; offset < region->size; offset += REPLAY_CELL_SIZE) {
            usize size = region->size - offset;
            if (size > REPLAY_CELL_SIZE) { size = REPLAY_CELL_SIZE; }
            if (_replay_cell_changed(region, offset, size)) { patch_num++; }
        }
    }

    if (patch_num > replay_sys.patch_cap) {
        log_error("replay_watch: Frame needs [%d] patches, cap = [%d] -> reset history", patch_num, replay_sys.patch_cap);
        replay_sys.patch_head = 0;
        replay_sys.patch_tail = 0;
        replay_sys.patch_len  = 0;
        replay_sys.frame_head = 0;
        replay_sys.frame_len  = 0;
        replay_sys.cursor     = -1;

        for (i32 i = 0; i < replay_sys.region_len; i++) {
            ReplayRegion* region = &replay_sys.regions[i];
            if (!region->alive) { continue; }
            mem_copy(region->shadow_buf, region->ptr, region->size);
        }
        return;
    }

    while (replay_sys.frame_len >= replay_sys.frame_cap) { _replay_evict_oldest(); }
    while (replay_sys.patch_cap - replay_sys.patch_len < patch_num && replay_sys.frame_len > 0) {
        _replay_evict_oldest();
    }

    i32 frame_idx = replay_sys.frame_head;
    ReplayFrame* frame = &replay_sys.frames[frame_idx];
    frame->patch_start = (u32)replay_sys.patch_head;
    frame->patch_num   = (u32)patch_num;

    i32 patch_written = 0;
    for (i32 i = 0; i < replay_sys.region_len; i++) {
        ReplayRegion* region = &replay_sys.regions[i];
        if (!region->alive) { continue; }

        for (usize offset = 0; offset < region->size; offset += REPLAY_CELL_SIZE) {
            usize size = region->size - offset;
            if (size > REPLAY_CELL_SIZE) { size = REPLAY_CELL_SIZE; }
            if (!_replay_cell_changed(region, offset, size)) { continue; }

            i32 patch_idx = (replay_sys.patch_head + patch_written) % replay_sys.patch_cap;
            ReplayPatch* patch = &replay_sys.patches[patch_idx];

            patch->offset     = (u32)offset;
            patch->size       = (u16)size;
            patch->region_idx = (u16)i;

            const u8* mem = (const u8*)region->ptr + offset;
            mem_copy(patch->old_data, region->shadow_buf + offset, size);
            mem_copy(patch->new_data, mem, size);
            mem_copy(region->shadow_buf + offset, mem, size);
            patch_written++;
        }
    }

    replay_sys.patch_head = (replay_sys.patch_head + patch_num) % replay_sys.patch_cap;
    replay_sys.patch_len += patch_num;

    replay_sys.frame_head = (frame_idx + 1) % replay_sys.frame_cap;
    replay_sys.frame_len++;
    replay_sys.cursor = replay_sys.frame_len - 1;
}

INTERNAL bool replay_step_back() {
    if (replay_sys.cursor < 0) { return false; }

    ReplayFrame* frame = _replay_frame_at(replay_sys.cursor);
    for (i32 i = (i32)frame->patch_num - 1; i >= 0; i--) {
        i32 patch_idx = ((i32)frame->patch_start + i) % replay_sys.patch_cap;
        _replay_apply_patch(&replay_sys.patches[patch_idx], false);
    }

    replay_sys.cursor--;

    log_trace("Replay: Step back; cursor = [%d]; offset = [%d]",
              replay_sys.cursor, replay_sys.cursor - (replay_sys.frame_len - 1));
    return true;
}

INTERNAL bool replay_step_forward() {
    if (replay_sys.cursor >= replay_sys.frame_len - 1) { return false; }

    replay_sys.cursor++;
    ReplayFrame* frame = _replay_frame_at(replay_sys.cursor);
    for (i32 i = 0; i < (i32)frame->patch_num; i++) {
        i32 patch_idx = ((i32)frame->patch_start + i) % replay_sys.patch_cap;
        _replay_apply_patch(&replay_sys.patches[patch_idx], true);
    }

    log_trace("Replay: Step forward; cursor = [%d]; offset = [%d]",
              replay_sys.cursor, replay_sys.cursor - (replay_sys.frame_len - 1));
    return true;
}

INTERNAL i32 replay_seek(i32 delta) {
    i32 moved = 0;
    while (moved < delta && replay_step_forward()) { moved++; }
    while (moved > delta && replay_step_back())    { moved--; }
    return moved;
}

INLINE i32 replay_timeline_offset() {
    return replay_sys.cursor - (replay_sys.frame_len - 1);
}

INLINE i32 replay_timeline_min_offset() {
    return -replay_sys.frame_len;
}

INTERNAL bool replay_jump(i32 offset) {
    i32 min_offset = replay_timeline_min_offset();
    if (offset > 0)          { offset = 0; }
    if (offset < min_offset) { offset = min_offset; }

    i32 old_offset    = replay_timeline_offset();
    i32 target_cursor = (replay_sys.frame_len - 1) + offset;
    replay_seek(target_cursor - replay_sys.cursor);

    if (replay_timeline_offset() != old_offset) {
        log_debug("Replay: Jumped from offset [%d] to [%d]", old_offset, replay_timeline_offset());
    }
    return replay_sys.cursor == target_cursor;
}

INLINE i32 replay_frame_num() { return replay_sys.frame_len; }

#endif
