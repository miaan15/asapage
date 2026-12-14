#ifndef ENGINE_REPLAY_CHECKPOINT_H
#define ENGINE_REPLAY_CHECKPOINT_H

#include "../core/file.h"
#include "replay.h"

#include <time.h>

#define CHECKPOINT_NAME_MAX_LEN     256

#define CHECKPOINT_FILE_MAGIC       0x54504B43u // "CKPT"
#define CHECKPOINT_FILE_VERSION     2u

INTERNAL bool _checkpoint_validate_name(const char* name) {
    if (name == NULL || name[0] == '\0') {
        log_error("checkpoint: Invalid name");
        return false;
    }

    usize len = 0;
    while (name[len] != '\0') {
        if (name[len] == '/' || name[len] == '\\') {
            log_error("checkpoint: Name cannot contain path separators");
            return false;
        }
        len++;
        if (len >= CHECKPOINT_NAME_MAX_LEN) {
            log_error("checkpoint: Name is too long (max = %d)", CHECKPOINT_NAME_MAX_LEN - 1);
            return false;
        }
    }
    return true;
}

INTERNAL bool _checkpoint_name_equal(const char* a, const char* b) {
    if (a == NULL || b == NULL) { return false; }

    usize i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) { return false; }
        i++;
    }
    return a[i] == b[i];
}

INTERNAL ReplayRegion* _checkpoint_find_region(const char* name) {
    for (i32 i = 0; i < replay_sys.region_len; i++) {
        ReplayRegion* region = &replay_sys.regions[i];
        if (!region->alive) { continue; }
        if (_checkpoint_name_equal(region->name, name)) { return region; }
    }
    return NULL;
}

INTERNAL bool _checkpoint_skip_data(FILE* fp, u64 size) {
    u8 buf[256];
    while (size > 0) {
        usize chunk = size > (u64)sizeof(buf) ? sizeof(buf) : (usize)size;
        if (fread(buf, 1, chunk, fp) != chunk) { return false; }
        size -= (u64)chunk;
    }
    return true;
}

INTERNAL bool _checkpoint_ensure_dir(void) {
    char root_dir[512];
    string_format_raw(root_dir, sizeof(root_dir), "%S%S%S", file_sys.project_dir, FILE_SEPARATOR_STR, CHECKPOINT_DIR_NAME);

    if (!DirectoryExists(root_dir)) {
        MakeDirectory(root_dir);
    }
    if (!DirectoryExists(file_sys.checkpoint_dir)) {
        MakeDirectory(file_sys.checkpoint_dir);
    }
    if (!DirectoryExists(file_sys.checkpoint_dir)) {
        log_error("checkpoint: Failed to create directory [%S]", file_sys.checkpoint_dir);
        return false;
    }
    return true;
}

INTERNAL bool _checkpoint_make_path(const char* name, char* file_out, usize file_cap) {
    if (!_checkpoint_validate_name(name)) { return false; }
    if (!_checkpoint_ensure_dir()) { return false; }

    string_format_raw(file_out, file_cap, "%S%S%S", file_sys.checkpoint_dir, FILE_SEPARATOR_STR, name);
    return true;
}

INTERNAL void _checkpoint_timestamp_name(char* out, usize cap) {
    assert(out != NULL);

    time_t now = time(NULL);
    struct tm* local = localtime(&now);
    if (local == NULL || strftime(out, cap, "%Y-%m-%d_%H-%M-%S", local) == 0) {
        string_copy_raw(out, cap, string("checkpoint"));
        log_warn("checkpoint: Failed to format timestamp, using fallback name");
    }
}

INTERNAL bool _checkpoint_make_unique_path(const char* prefix, char* name_out, usize name_cap, char* file_out, usize file_cap) {
    char timestamp[CHECKPOINT_NAME_MAX_LEN];
    _checkpoint_timestamp_name(timestamp, sizeof(timestamp));

    char base[CHECKPOINT_NAME_MAX_LEN];
    if (prefix != NULL && prefix[0] != '\0') {
        string_format_raw(base, sizeof(base), "%S_%S", prefix, timestamp);
    } else {
        string_copy_raw(base, sizeof(base), string(timestamp));
    }

    string_copy_raw(name_out, name_cap, string(base));
    if (!_checkpoint_make_path(name_out, file_out, file_cap)) { return false; }

    i32 suffix = 1;
    while (FileExists(file_out)) {
        if (suffix > 9999) {
            log_error("checkpoint: Failed to find a unique name for [%S]", base);
            return false;
        }
        string_format_raw(name_out, name_cap, "%S_%d", base, suffix);
        if (!_checkpoint_make_path(name_out, file_out, file_cap)) { return false; }
        suffix++;
    }
    return true;
}

INTERNAL bool _checkpoint_write_timeline(FILE* fp) {
    if (!replay_is_at_latest()) {
        log_debug("checkpoint_save: Truncating [%d] future replay frames",
                  replay_sys.frame_len - 1 - replay_sys.cursor);
        _replay_truncate_future();
    }

    u32 frame_len = (u32)replay_sys.frame_len;
    u32 patch_len = (u32)replay_sys.patch_len;
    i32 cursor    = replay_sys.cursor;

    bool ok = fwrite(&frame_len, sizeof(frame_len), 1, fp) == 1 &&
              fwrite(&patch_len, sizeof(patch_len), 1, fp) == 1 &&
              fwrite(&cursor, sizeof(cursor), 1, fp) == 1;

    for (u32 i = 0; ok && i < patch_len; i++) {
        i32 patch_idx = (replay_sys.patch_tail + (i32)i) % replay_sys.patch_cap;
        ok = fwrite(&replay_sys.patches[patch_idx], sizeof(ReplayPatch), 1, fp) == 1;
    }

    for (i32 i = 0; ok && i < (i32)frame_len; i++) {
        ReplayFrame* frame = _replay_frame_at(i);
        ReplayFrame out = *frame;

        if (patch_len > 0 && out.patch_num > 0) {
            i32 patch_start = (i32)out.patch_start - replay_sys.patch_tail;
            if (patch_start < 0) { patch_start += replay_sys.patch_cap; }
            if (patch_start < 0 || (u32)patch_start >= patch_len) {
                log_error("checkpoint_save: Invalid replay frame patch range");
                return false;
            }
            out.patch_start = (u32)patch_start;
        } else {
            out.patch_start = 0;
        }

        ok = fwrite(&out, sizeof(out), 1, fp) == 1;
    }

    return ok;
}

INTERNAL bool checkpoint_save(const char* prefix) {
    char name[CHECKPOINT_NAME_MAX_LEN];
    char file_path[512];
    if (!_checkpoint_make_unique_path(prefix, name, sizeof(name), file_path, sizeof(file_path))) { return false; }

    log_debug("checkpoint_save: Saving checkpoint [%S] to [%S]", name, file_path);

    FILE* fp = fopen(file_path, "wb");
    if (fp == NULL) {
        log_error("checkpoint_save: Failed to open [%S]", file_path);
        return false;
    }

    u32 magic      = CHECKPOINT_FILE_MAGIC;
    u32 version    = CHECKPOINT_FILE_VERSION;
    u32 region_num = 0;
    u32 reserved   = 0;

    for (i32 i = 0; i < replay_sys.region_len; i++) {
        if (replay_sys.regions[i].alive) { region_num++; }
    }

    bool ok = fwrite(&magic, sizeof(magic), 1, fp) == 1 &&
              fwrite(&version, sizeof(version), 1, fp) == 1 &&
              fwrite(&region_num, sizeof(region_num), 1, fp) == 1 &&
              fwrite(&reserved, sizeof(reserved), 1, fp) == 1 &&
              _checkpoint_write_timeline(fp);

    for (i32 i = 0; ok && i < replay_sys.region_len; i++) {
        ReplayRegion* region = &replay_sys.regions[i];
        if (!region->alive) { continue; }

        u64 element_size = (u64)region->element_size;
        u64 reserve      = (u64)region->reserve;
        u64 size         = (u64)region->size;

        ok = fwrite(region->name, 1, REPLAY_NAME_MAX_LEN, fp) == REPLAY_NAME_MAX_LEN &&
             fwrite(&element_size, sizeof(element_size), 1, fp) == 1 &&
             fwrite(&reserve, sizeof(reserve), 1, fp) == 1 &&
             fwrite(&size, sizeof(size), 1, fp) == 1 &&
             fwrite(region->ptr, 1, region->size, fp) == region->size;
    }

    if (fclose(fp) != 0) { ok = false; }

    if (!ok) {
        log_error("checkpoint_save: Failed to write [%S]", file_path);
        return false;
    }

    log_info("checkpoint_save: Saved [%d] regions and [%d] frames to [%S]",
             (i32)region_num, replay_sys.frame_len, file_path);
    return true;
}

INTERNAL bool checkpoint_delete(const char* name) {
    char file_path[512];
    if (!_checkpoint_make_path(name, file_path, sizeof(file_path))) { return false; }

    if (remove(file_path) != 0) {
        log_error("checkpoint_delete: Failed to delete [%S]", file_path);
        return false;
    }

    log_info("checkpoint_delete: Deleted [%S]", file_path);
    return true;
}

INTERNAL bool checkpoint_load(const char* name) {
    char file_path[512];
    if (!_checkpoint_make_path(name, file_path, sizeof(file_path))) { return false; }

    log_debug("checkpoint_load: Loading checkpoint [%S] from [%S]", name, file_path);

    FILE* fp = fopen(file_path, "rb");
    if (fp == NULL) {
        log_error("checkpoint_load: Failed to open [%S]", file_path);
        return false;
    }

    u32 magic;
    u32 version;
    u32 region_num;
    u32 reserved;
    u32 frame_len;
    u32 patch_len;
    i32 cursor;

    bool ok = fread(&magic, sizeof(magic), 1, fp) == 1 &&
              fread(&version, sizeof(version), 1, fp) == 1 &&
              fread(&region_num, sizeof(region_num), 1, fp) == 1 &&
              fread(&reserved, sizeof(reserved), 1, fp) == 1 &&
              fread(&frame_len, sizeof(frame_len), 1, fp) == 1 &&
              fread(&patch_len, sizeof(patch_len), 1, fp) == 1 &&
              fread(&cursor, sizeof(cursor), 1, fp) == 1;

    if (!ok || magic != CHECKPOINT_FILE_MAGIC || version != CHECKPOINT_FILE_VERSION) {
        fclose(fp);
        log_error("checkpoint_load: Invalid checkpoint file [%S]", file_path);
        return false;
    }

    if (region_num > (u32)replay_sys.region_cap ||
        frame_len > (u32)replay_sys.frame_cap ||
        patch_len > (u32)replay_sys.patch_cap ||
        cursor < -1 || cursor >= (i32)frame_len) {
        fclose(fp);
        log_error("checkpoint_load: Incompatible checkpoint timeline [%S]", file_path);
        return false;
    }

    assert(frame_arena_ptr != NULL);

    ReplayPatch* patch_buf = NULL;
    ReplayFrame* frame_buf = NULL;
    i32*         region_map = NULL;

    if (patch_len > 0) {
        patch_buf = (ReplayPatch*)arena_alloc(frame_arena_ptr, sizeof(ReplayPatch) * patch_len);
    }
    if (frame_len > 0) {
        frame_buf = (ReplayFrame*)arena_alloc(frame_arena_ptr, sizeof(ReplayFrame) * frame_len);
    }
    if (region_num > 0) {
        region_map = (i32*)arena_alloc(frame_arena_ptr, sizeof(i32) * region_num);
        for (u32 i = 0; i < region_num; i++) { region_map[i] = -1; }
    }

    bool timeline_ok = true;
    u32 patch_sum = 0;

    for (u32 i = 0; ok && i < patch_len; i++) {
        ok = fread(&patch_buf[i], sizeof(ReplayPatch), 1, fp) == 1;
        if (!ok) { break; }
        if (patch_buf[i].size == 0 ||
            patch_buf[i].size > REPLAY_CELL_SIZE ||
            (u32)patch_buf[i].region_idx >= region_num) {
            timeline_ok = false;
        }
    }

    for (u32 i = 0; ok && i < frame_len; i++) {
        ok = fread(&frame_buf[i], sizeof(ReplayFrame), 1, fp) == 1;
        if (!ok) { break; }
        if (frame_buf[i].patch_num > patch_len ||
            frame_buf[i].patch_start > patch_len - frame_buf[i].patch_num) {
            timeline_ok = false;
        }
        patch_sum += frame_buf[i].patch_num;
    }

    if (timeline_ok && patch_sum != patch_len) { timeline_ok = false; }

    i32 loaded   = 0;
    i32 collided = 0;

    for (u32 i = 0; ok && i < region_num; i++) {
        char name_buf[REPLAY_NAME_MAX_LEN];
        u64 element_size;
        u64 reserve;
        u64 size;

        ok = fread(name_buf, 1, sizeof(name_buf), fp) == sizeof(name_buf) &&
             fread(&element_size, sizeof(element_size), 1, fp) == 1 &&
             fread(&reserve, sizeof(reserve), 1, fp) == 1 &&
             fread(&size, sizeof(size), 1, fp) == 1;
        if (!ok) { break; }

        name_buf[REPLAY_NAME_MAX_LEN - 1] = '\0';

        ReplayRegion* region = _checkpoint_find_region(name_buf);
        if (region == NULL) {
            log_warn("checkpoint_load: No registered region named [%S] -> skip", name_buf);
            ok = _checkpoint_skip_data(fp, size);
            continue;
        }

        if ((u64)region->element_size != element_size ||
            (u64)region->reserve != reserve ||
            (u64)region->size != size) {
            log_warn("checkpoint_load: Region [%S] identifier collision -> skip", name_buf);
            collided++;
            ok = _checkpoint_skip_data(fp, size);
            continue;
        }

        ok = fread(region->ptr, 1, (usize)size, fp) == (usize)size;
        if (ok) {
            mem_copy(region->shadow_buf, region->ptr, region->size);
            region_map[i] = (i32)(region - replay_sys.regions);
            loaded++;
        }
    }

    fclose(fp);

    if (!ok) {
        log_error("checkpoint_load: Failed to read [%S]", file_path);
        return false;
    }

    if (timeline_ok) {
        for (u32 i = 0; i < region_num; i++) {
            if (region_map[i] < 0) {
                timeline_ok = false;
                break;
            }
        }
    }

    if (timeline_ok) {
        for (u32 i = 0; i < patch_len; i++) {
            i32 region_idx = region_map[patch_buf[i].region_idx];
            ReplayRegion* region = &replay_sys.regions[region_idx];
            if ((u64)patch_buf[i].offset + (u64)patch_buf[i].size > (u64)region->size) {
                timeline_ok = false;
                break;
            }
        }
    }

    if (timeline_ok) {
        for (u32 i = 0; i < patch_len; i++) {
            patch_buf[i].region_idx = (u16)region_map[patch_buf[i].region_idx];
        }

        if (patch_len > 0) {
            mem_copy(replay_sys.patches, patch_buf, sizeof(ReplayPatch) * patch_len);
        }
        if (frame_len > 0) {
            mem_copy(replay_sys.frames, frame_buf, sizeof(ReplayFrame) * frame_len);
        }

        replay_sys.patch_tail = 0;
        replay_sys.patch_head = (i32)(patch_len % (u32)replay_sys.patch_cap);
        replay_sys.patch_len  = (i32)patch_len;
        replay_sys.frame_head = (i32)(frame_len % (u32)replay_sys.frame_cap);
        replay_sys.frame_len  = (i32)frame_len;
        replay_sys.cursor     = cursor;
    } else {
        replay_sys.patch_tail = 0;
        replay_sys.patch_head = 0;
        replay_sys.patch_len  = 0;
        replay_sys.frame_head = 0;
        replay_sys.frame_len  = 0;
        replay_sys.cursor     = -1;
        log_warn("checkpoint_load: Timeline not restored; replay history reset");
    }

    log_info("checkpoint_load: Loaded [%d] regions and [%d] frames from [%S]; collisions = [%d]",
             loaded, timeline_ok ? (i32)frame_len : 0, file_path, collided);
    return true;
}

#endif
