#ifndef CORE_MEM_h
#define CORE_MEM_h

#include "def.h"

#include <string.h>

#define KB(x) ((usize)(x) * 1024ULL)
#define MB(x) (KB(x)      * 1024ULL)
#define GB(x) (MB(x)      * 1024ULL)

#define align_up(x, align)   (((x) + ((align) - 1)) & ~((align) - 1))
#define align_down(x, align) ((x) & ~((align) - 1))
#define MAX_ALIGN 16

#define assert_valid_buf(ptr, size) \
    assert(((volatile char*)ptr)[size - 1] == ((volatile char*)ptr)[size - 1]);

INLINE void mem_set(void* buf, char val, usize size) {
    if (size == 0) { return; }
    memset(buf, val, size);
}

INLINE void mem_zero(void* buf, usize size) {
    if (size == 0) { return; }
    mem_set(buf, 0, size);
}

INLINE void mem_copy(void* restrict to, const void* restrict from, size_t size) {
    if (size == 0) { return; }
    memcpy(to, from, size);
}

#define swap(a, b) do { \
    typeof(a) _tmp = (a); \
    (a) = (b); \
    (b) = _tmp; \
} while (0)

#endif
