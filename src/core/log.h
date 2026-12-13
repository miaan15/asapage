#ifndef CORE_LOG_H
#define CORE_LOG_H

#include "def.h"
#include "string.h"

#include <stdarg.h>
#include <raylib.h>

typedef enum {
    LOG_LEVEL_UNKHOWN = 0,
    LOG_LEVEL_TRACE,
    LOG_LEVEL_DEBUG,
    LOG_LEVEL_INFO,
    LOG_LEVEL_WARN,
    LOG_LEVEL_ERROR,
} LOG_LEVEL;

typedef struct {
    usize   msg_size;
    char*   msg_buf;
} LogSys;

GLOBAL LogSys log_sys;
// log_sys init is handled in runtime_impl.h

INLINE int _log_raylib_level(LOG_LEVEL level) {
    switch (level) {
    case LOG_LEVEL_TRACE: return LOG_TRACE;
    case LOG_LEVEL_DEBUG: return LOG_DEBUG;
    case LOG_LEVEL_INFO:  return LOG_INFO;
    case LOG_LEVEL_WARN:  return LOG_WARNING;
    case LOG_LEVEL_ERROR: return LOG_ERROR;
    default:              return LOG_INFO;
    }
}

INTERNAL void log_raw(LOG_LEVEL level, String msg) {
    assert(msg.buf != NULL);

    if (log_sys.msg_buf == NULL || log_sys.msg_size == 0) { return; }

    usize len = (usize)msg.len;
    if (len >= log_sys.msg_size) { len = log_sys.msg_size - 1; }

    mem_copy(log_sys.msg_buf, msg.buf, len);
    log_sys.msg_buf[len] = '\0';

    TraceLog(_log_raylib_level(level), "%s", log_sys.msg_buf);
}

INTERNAL void log_format_va_list(LOG_LEVEL level, const char* format, va_list args) {
    assert(format != NULL);

    if (log_sys.msg_buf == NULL || log_sys.msg_size == 0) { return; }

    string_format_raw_va_list(log_sys.msg_buf, log_sys.msg_size, format, args);
    TraceLog(_log_raylib_level(level), "%s", log_sys.msg_buf);
}

INLINE void log_format(LOG_LEVEL level, const char* format, ...) {
    va_list args;
    va_start(args, format);
    log_format_va_list(level, format, args);
    va_end(args);
}

INLINE void log_trace(const char* format, ...) {
    va_list args;
    va_start(args, format);
    log_format_va_list(LOG_LEVEL_TRACE, format, args);
    va_end(args);
}

INLINE void log_debug(const char* format, ...) {
    va_list args;
    va_start(args, format);
    log_format_va_list(LOG_LEVEL_DEBUG, format, args);
    va_end(args);
}

INLINE void log_info(const char* format, ...) {
    va_list args;
    va_start(args, format);
    log_format_va_list(LOG_LEVEL_INFO, format, args);
    va_end(args);
}

INLINE void log_warn(const char* format, ...) {
    va_list args;
    va_start(args, format);
    log_format_va_list(LOG_LEVEL_WARN, format, args);
    va_end(args);
}

INLINE void log_error(const char* format, ...) {
    va_list args;
    va_start(args, format);
    log_format_va_list(LOG_LEVEL_ERROR, format, args);
    va_end(args);
}

#endif
