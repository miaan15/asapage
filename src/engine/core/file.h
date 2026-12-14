#ifndef ENGINE_CORE_FILE_H
#define ENGINE_CORE_FILE_H

#include "internal.h"

#include <stdio.h>

#if PLATFORM_WINDOWS
    #define FILE_SEPARATOR      '\\'
    #define FILE_SEPARATOR_STR  "\\"
#else
    #define FILE_SEPARATOR      '/'
    #define FILE_SEPARATOR_STR  "/"
#endif

#define CHECKPOINT_DIR_NAME         "_engine"
#define CHECKPOINT_SUBDIR_NAME      "checkpoint"

typedef struct {
    char    project_dir[512];
    char    source_dir[512];
    char    asset_dir[512];
    char    cache_dir[512];
    char    checkpoint_dir[512];
} FileSys;

GLOBAL FileSys file_sys;

INTERNAL String file_native_path(String path) {
    assert(path.buf != NULL);

    char buf[512];
    i32 len = 0;
    i32 max_len = (i32)sizeof(buf) - 1;
    i32 path_separator_count = 0;

    for (i32 i = 0; i < path.len && len < max_len; i++) {
        char c = path.buf[i];
        if (c == '/' || c == '\\') {
            path_separator_count++;
        } else {
            if (path_separator_count > 0 && len < max_len) {
                buf[len++] = FILE_SEPARATOR;
            }
            if (len < max_len) {
                buf[len++] = c;
            }
            path_separator_count = 0;
        }
    }

    if (path_separator_count > 0 && len < max_len) {
        buf[len++] = FILE_SEPARATOR;
    }

    buf[len] = '\0';
    return string_copy((String){ buf, len });
}

INTERNAL String file_concat_path(String dest, String src) {
    assert(dest.buf != NULL);
    assert(src.buf != NULL);

    String sep = string_copy((String){ (char[]){ FILE_SEPARATOR, '\0' }, 1 });
    String with_sep = string_concat(dest, sep);
    String combined = string_concat(with_sep, src);
    return file_native_path(combined);
}

INTERNAL void file_sys_init() {
    string_copy_raw(file_sys.project_dir, sizeof(file_sys.project_dir), string(_PROJECT_DIR));
    string_format_raw(file_sys.source_dir, sizeof(file_sys.source_dir), "%S%S%S", file_sys.project_dir, FILE_SEPARATOR_STR, "src");
    string_format_raw(file_sys.asset_dir,  sizeof(file_sys.asset_dir),  "%S%S%S", file_sys.project_dir, FILE_SEPARATOR_STR, "asset");
    string_format_raw(file_sys.cache_dir,  sizeof(file_sys.cache_dir),  "%S%S%S", file_sys.project_dir, FILE_SEPARATOR_STR, "cache");
    string_format_raw(file_sys.checkpoint_dir, sizeof(file_sys.checkpoint_dir), "%S%S%S%S%S",
                      file_sys.project_dir, FILE_SEPARATOR_STR, CHECKPOINT_DIR_NAME,
                      FILE_SEPARATOR_STR, CHECKPOINT_SUBDIR_NAME);
}

INLINE String file_project_path(String path)    { return file_concat_path(string(file_sys.project_dir),    path); }
INLINE String file_source_path(String path)     { return file_concat_path(string(file_sys.source_dir),     path); }
INLINE String file_asset_path(String path)      { return file_concat_path(string(file_sys.asset_dir),      path); }
INLINE String file_cache_path(String path)      { return file_concat_path(string(file_sys.cache_dir),      path); }
INLINE String file_checkpoint_path(String path) { return file_concat_path(string(file_sys.checkpoint_dir), path); }

INTERNAL String file_read(String path) {
    String native_path = file_native_path(path);

    FILE* fp = fopen(native_path.buf, "rb");
    if (fp == NULL) {
        log_error("file_read: Failed to open \"%s\"", native_path);
        return (String){ NULL, 0 };
    }

    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (size < 0) {
        fclose(fp);
        log_error("file_read: Failed to get size of \"%s\"", native_path);
        return (String){ NULL, 0 };
    }

    arena_reset(&file_arena);
    char* buf = (char*)arena_alloc(&file_arena, (usize)size + 1);
    usize read_len = fread(buf, 1, (usize)size, fp);
    buf[read_len] = '\0';

    fclose(fp);
    return (String){ buf, (i32)read_len };
}

#endif
