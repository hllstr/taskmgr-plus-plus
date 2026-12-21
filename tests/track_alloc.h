// SPDX-License-Identifier: GPL-3.0-only
// Test-only pre-include. Count direct CRT requests by the application and
// generated Goose code, excluding internal allocations by Windows libraries.
#include <stdlib.h>
#include <stdint.h>
extern uint64_t requests, requested;
static inline void *record_malloc(size_t n) {
    requests++; requested += n;
    return malloc(n);
}
static inline void *record_calloc(size_t n, size_t w) {
    requests++; requested += n * w;
    return calloc(n, w);
}
static inline void *record_realloc(void *p, size_t n) {
    requests++; requested += n;
    return realloc(p, n);
}
#define malloc record_malloc
#define calloc record_calloc
#define realloc record_realloc
