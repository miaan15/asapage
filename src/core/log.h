#ifndef CORE_LOG_H
#define CORE_LOG_H

#include "def.h"
#include "string.h"

#include <stdio.h> // FIXME

typedef enum {
    LOG_LEVEL_UNKHOWN = 0,
    LOG_LEVEL_TRACE,
    LOG_LEVEL_DEBUG,
    LOG_LEVEL_INFO,
    LOG_LEVEL_WARN,
    LOG_LEVEL_ERROR,
} LOG_LEVEL;

INLINE const char* LOG_LEVEL_MSG_STR(LOG_LEVEL level) {
    switch (level) {
    case LOG_LEVEL_TRACE:   return "\033[36mTRACE\033[0m";
    case LOG_LEVEL_DEBUG:   return "\033[34mDEBUG\033[0m";
    case LOG_LEVEL_INFO:    return "\033[32mINFO\033[0m";
    case LOG_LEVEL_WARN:    return "\033[33mWARN\033[0m";
    case LOG_LEVEL_ERROR:   return "\033[31mERROR\033[0m";
    default:                return "UNKNOWN";
    }
}

typedef struct {
    usize       msg_size;
    char*       msgs_buf;
    LOG_LEVEL*  levels_buf;
    i32         cache_cap;
    i32         cache_len;
} LogSys;

GLOBAL LogSys log_sys;
// log_sys init is handled in runtime_impl.h

INTERNAL void log_flush() {
    for (i32 i = 0; i < log_sys.cache_len; i++) {
        const char* level_msg   = LOG_LEVEL_MSG_STR(log_sys.levels_buf[i]);
        const char* msg         = log_sys.msgs_buf + (i * log_sys.msg_size);
        printf("[%s] %s\n", level_msg, msg); // FIXME
    }
    log_sys.cache_len = 0;
}

INTERNAL void log_raw(LOG_LEVEL level, String msg) {
    assert(msg.buf != NULL);

    i32 idx = log_sys.cache_len;
    char* msg_str_buf = log_sys.msgs_buf + (idx * log_sys.msg_size);

    log_sys.levels_buf[idx] = level;
    mem_copy(msg_str_buf, &msg.buf, msg.len);

    msg_str_buf[msg.len] = '\0'; // FIXME only needed since use printf

    log_sys.cache_len++;
}

INTERNAL void log_format_va_list(LOG_LEVEL level, const char* format, va_list args) {
    assert(format != NULL);

    if (log_sys.cache_len >= log_sys.cache_cap) { log_flush(); }

    i32 idx = log_sys.cache_len;
    char* msg_str_buf = log_sys.msgs_buf + (idx * log_sys.msg_size);

    log_sys.levels_buf[idx] = level;
    i32 len = string_format_raw_va_list(msg_str_buf, log_sys.msg_size, format, args);

    msg_str_buf[len] = '\0'; // FIXME only needed since use printf

    log_sys.cache_len++;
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
