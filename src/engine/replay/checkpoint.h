#ifndef ENGINE_REPLAY_CHECKPOINT_H
#define ENGINE_REPLAY_CHECKPOINT_H

#include "../core/file.h"
#include "replay.h"

#define CHECKPOINT_DIR_NAME         "_engine"
#define CHECKPOINT_SUBDIR_NAME      "checkpoint"
#define CHECKPOINT_NAME_MAX_LEN     256

#define CHECKPOINT_FILE_MAGIC       0x54504B43u // "CKPT"
#define CHECKPOINT_FILE_VERSION     1u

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

INTERNAL bool _checkpoint_make_path(const char* name, char* dir_out, usize dir_cap, char* file_out, usize file_cap) {
    if (!_checkpoint_validate_name(name)) { return false; }

    string_format_raw(dir_out, dir_cap, "%S%S%S%S%S",
                      file_sys.project_dir, FILE_SEPARATOR_STR, CHECKPOINT_DIR_NAME,
                      FILE_SEPARATOR_STR, CHECKPOINT_SUBDIR_NAME);
    string_format_raw(file_out, file_cap, "%S%S%S", dir_out, FILE_SEPARATOR_STR, name);

    if (!DirectoryExists(dir_out)) {
        MakeDirectory(dir_out);
    }
    if (!DirectoryExists(dir_out)) {
        log_error("checkpoint: Failed to create directory [%S]", dir_out);
        return false;
    }
    return true;
}

INTERNAL bool checkpoint_save(const char* name) {
    char dir_path[512];
    char file_path[512];
    if (!_checkpoint_make_path(name, dir_path, sizeof(dir_path), file_path, sizeof(file_path))) { return false; }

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
              fwrite(&reserved, sizeof(reserved), 1, fp) == 1;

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

    log_info("checkpoint_save: Saved [%d] regions to [%S]", (i32)region_num, file_path);
    return true;
}

INTERNAL bool checkpoint_load(const char* name) {
    char dir_path[512];
    char file_path[512];
    if (!_checkpoint_make_path(name, dir_path, sizeof(dir_path), file_path, sizeof(file_path))) { return false; }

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
            loaded++;
        }
    }

    fclose(fp);

    if (!ok) {
        log_error("checkpoint_load: Failed to read [%S]", file_path);
        return false;
    }

    log_info("checkpoint_load: Loaded [%d] regions from [%S]; collisions = [%d]", loaded, file_path, collided);
    return true;
}

#endif
