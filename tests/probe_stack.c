// SPDX-License-Identifier: GPL-3.0-only
// Isolated Windows probe for the Goose v2026.4 runtime. Its data stacks are
// separate from the native thread stack. Keep this dependency out of the app.
#include "core.c"
#include <windows.h>

// Ask Windows about the pages in the registered ranges. A high-water address
// alone can include gaps, so it would overestimate the total.
uint64_t stackCommitKiB(void) {
    uint64_t bytes = 0;
    for (long i = 0; i < gs_nregions; ++i) {
        const gs_region *r = &gs_regions[i];
        uintptr_t pos = (uintptr_t)r->base;
        uintptr_t end = pos + r->size;
        while (pos < end) {
            MEMORY_BASIC_INFORMATION m;
            if (VirtualQuery((const void *)pos, &m, sizeof(m)) != sizeof(m))
                return UINT64_MAX;
            uintptr_t next = (uintptr_t)m.BaseAddress + m.RegionSize;
            if (next <= pos)
                return UINT64_MAX;
            if (next > end)
                next = end;
            if (m.State == MEM_COMMIT)
                bytes += next - pos;
            pos = next;
        }
    }
    return bytes / 1024;
}
