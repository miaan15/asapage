#ifndef ENGINE_CHECKPOINT_CHECKPOINT_H
#define ENGINE_CHECKPOINT_CHECKPOINT_H

#include "../core/internal.h"
#include "../core/file.h"

#include <stdio.h>
#include <time.h>

#define CHECKPOINT_REGION_CAP_DEFAULT   64
#define CHECKPOINT_NAME_MAX_LEN         256 // 255 chars + null terminator
#define CHECKPOINT_REGION_NONE          (-1)

#define CHECKPOINT_FILE_MAGIC           0x54504B43u // "CKPT"
#define CHECKPOINT_FILE_VERSION         3u

typedef struct {
    char*   name;
    void*   ptr;
    usize   size;
    usize   element_size;
    usize   reserve;
    i8      alive;
} CheckpointRegion;

typedef struct {
    char*               name_buf;
    CheckpointRegion*   regions;
    i32                 region_cap;
    i32                 region_len;
} CheckpointSys;

GLOBAL CheckpointSys checkpoint_sys;

INTERNAL void checkpoint_sys_init(i32 region_cap) {
    assert(region_cap > 0);

    checkpoint_sys.name_buf   = (char*)omni_arena_alloc(CHECKPOINT_NAME_MAX_LEN * region_cap);
    checkpoint_sys.regions    = (CheckpointRegion*)omni_arena_alloc(sizeof(CheckpointRegion) * region_cap);
    checkpoint_sys.region_cap = region_cap;
    checkpoint_sys.region_len = 0;

    mem_zero(checkpoint_sys.name_buf, CHECKPOINT_NAME_MAX_LEN * region_cap);
    mem_zero(checkpoint_sys.regions,  sizeof(CheckpointRegion) * region_cap);

    log_debug("Checkpoint: Initialized; region_cap = [%d]", region_cap);
}

// helper
INTERNAL bool _checkpoint_range_overlap(void* a, usize a_size, void* b, usize b_size) {
    if (a == NULL || b == NULL || a_size == 0 || b_size == 0) { return false; }

    uptr a_start = (uptr)a;
    uptr a_end   = a_start + a_size;
    uptr b_start = (uptr)b;
    uptr b_end   = b_start + b_size;
    return a_start < b_end && b_start < a_end;
}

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

INTERNAL CheckpointRegion* _checkpoint_find_region(const char* name) {
    for (i32 i = 0; i < checkpoint_sys.region_len; i++) {
        CheckpointRegion* region = &checkpoint_sys.regions[i];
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
        string_format_raw(base, sizeof(base), "%S%S", prefix, timestamp);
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

// sys
INTERNAL i32 checkpoint_register(const char* name, void* ptr, usize size, usize element_size, usize reserve) {
    if (name == NULL || name[0] == '\0') {
        log_error("checkpoint_register: Invalid name");
        return CHECKPOINT_REGION_NONE;
    }
    if (ptr == NULL || size == 0) {
        log_error("checkpoint_register: Invalid region (ptr = [%p]; size = [%z])", ptr, size);
        return CHECKPOINT_REGION_NONE;
    }
    if (element_size == 0) {
        log_error("checkpoint_register: element_size cannot be zero");
        return CHECKPOINT_REGION_NONE;
    }
    if (checkpoint_sys.region_len >= checkpoint_sys.region_cap) {
        log_error("checkpoint_register: Out of region capacity (%d/%d)", checkpoint_sys.region_len, checkpoint_sys.region_cap);
        return CHECKPOINT_REGION_NONE;
    }

    bool overlaps_self = _checkpoint_range_overlap(ptr, size, &checkpoint_sys, sizeof(CheckpointSys)) ||
                         _checkpoint_range_overlap(ptr, size, checkpoint_sys.name_buf, CHECKPOINT_NAME_MAX_LEN * checkpoint_sys.region_cap) ||
                         _checkpoint_range_overlap(ptr, size, checkpoint_sys.regions, sizeof(CheckpointRegion) * checkpoint_sys.region_cap);
    if (overlaps_self) {
        log_error("checkpoint_register: Region [%p, %z] collides with checkpoint memory", ptr, size);
        return CHECKPOINT_REGION_NONE;
    }

    for (i32 i = 0; i < checkpoint_sys.region_len; i++) {
        CheckpointRegion* region = &checkpoint_sys.regions[i];
        if (!region->alive) { continue; }
        if (_checkpoint_range_overlap(ptr, size, region->ptr, region->size)) {
            log_error("checkpoint_register: Region [%p, %z] collides with region [%d]", ptr, size, i);
            return CHECKPOINT_REGION_NONE;
        }
    }

    i32 idx = checkpoint_sys.region_len;
    checkpoint_sys.region_len++;

    char* region_name = checkpoint_sys.name_buf + (usize)idx * CHECKPOINT_NAME_MAX_LEN;
    usize name_len = 0;
    while (name_len < CHECKPOINT_NAME_MAX_LEN - 1 && name[name_len] != '\0') { name_len++; }
    if (name_len == CHECKPOINT_NAME_MAX_LEN - 1 && name[name_len] != '\0') {
        log_warn("checkpoint_register: Name truncated to [%d] chars", CHECKPOINT_NAME_MAX_LEN - 1);
    }
    mem_copy(region_name, name, name_len);
    region_name[name_len] = '\0';

    CheckpointRegion* region = &checkpoint_sys.regions[idx];
    region->name         = region_name;
    region->ptr          = ptr;
    region->size         = size;
    region->element_size = element_size;
    region->reserve      = reserve;
    region->alive        = 1;

    log_debug("Registered Checkpoint Region [%d]: name = [%S]; ptr = [%p]; size = [%z]; element_size = [%z]; reserve = [%z]",
              idx, region_name, ptr, size, element_size, reserve);
    return idx;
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

    for (i32 i = 0; i < checkpoint_sys.region_len; i++) {
        if (checkpoint_sys.regions[i].alive) { region_num++; }
    }

    bool ok = fwrite(&magic, sizeof(magic), 1, fp) == 1 &&
              fwrite(&version, sizeof(version), 1, fp) == 1 &&
              fwrite(&region_num, sizeof(region_num), 1, fp) == 1 &&
              fwrite(&reserved, sizeof(reserved), 1, fp) == 1;

    for (i32 i = 0; ok && i < checkpoint_sys.region_len; i++) {
        CheckpointRegion* region = &checkpoint_sys.regions[i];
        if (!region->alive) { continue; }

        u64 element_size = (u64)region->element_size;
        u64 reserve      = (u64)region->reserve;
        u64 size         = (u64)region->size;

        ok = fwrite(region->name, 1, CHECKPOINT_NAME_MAX_LEN, fp) == CHECKPOINT_NAME_MAX_LEN &&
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

    log_info("checkpoint_save: Saved [%d] regions to [%S]", (i32)region_num, file_path);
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

    bool ok = fread(&magic, sizeof(magic), 1, fp) == 1 &&
              fread(&version, sizeof(version), 1, fp) == 1 &&
              fread(&region_num, sizeof(region_num), 1, fp) == 1 &&
              fread(&reserved, sizeof(reserved), 1, fp) == 1;

    if (!ok || magic != CHECKPOINT_FILE_MAGIC || version != CHECKPOINT_FILE_VERSION) {
        fclose(fp);
        log_error("checkpoint_load: Invalid checkpoint file [%S]", file_path);
        return false;
    }

    if (region_num > (u32)checkpoint_sys.region_cap) {
        fclose(fp);
        log_error("checkpoint_load: Too many regions in checkpoint [%S]", file_path);
        return false;
    }

    i32 loaded   = 0;
    i32 collided = 0;

    for (u32 i = 0; ok && i < region_num; i++) {
        char name_buf[CHECKPOINT_NAME_MAX_LEN];
        u64 element_size;
        u64 reserve;
        u64 size;

        ok = fread(name_buf, 1, sizeof(name_buf), fp) == sizeof(name_buf) &&
             fread(&element_size, sizeof(element_size), 1, fp) == 1 &&
             fread(&reserve, sizeof(reserve), 1, fp) == 1 &&
             fread(&size, sizeof(size), 1, fp) == 1;
        if (!ok) { break; }

        name_buf[CHECKPOINT_NAME_MAX_LEN - 1] = '\0';

        CheckpointRegion* region = _checkpoint_find_region(name_buf);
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
        if (ok) { loaded++; }
    }

    fclose(fp);

    if (!ok) {
        log_error("checkpoint_load: Failed to read [%S]", file_path);
        return false;
    }

    log_info("checkpoint_load: Loaded [%d] regions from [%S]; collisions = [%d]",
             loaded, file_path, collided);
    return true;
}

#endif
