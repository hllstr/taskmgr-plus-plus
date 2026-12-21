// SPDX-License-Identifier: GPL-3.0-only
// Extra attribution is explicitly requested. The live sampler never walks a heap.
// Collect only addresses of private pages already counted in the Other bucket.
// No process memory contents, filenames or raw addresses leave this routine.
enum {
    O_BUSY,
    O_MIXED,
    O_FREE,
    O_REGION,
    O_EDGES,
    O_HEAPS,
    O_STACKS,
    O_MAPPED,
    O_SAMPLE,
    O_UNKNOWN,
    O_COUNT
};
static const W *const otherLabel[O_COUNT] = {
    L"Busy blocks",   L"Mixed blocks",    L"Free blocks",  L"Heap structure", L"Buffer edges",
    L"Other heaps *", L"Worker stacks *", L"Mapped pages", L"Sampler",        L"Unclassified"};
static const W *const otherNote[O_COUNT] = {L"Allocated blocks only",
                                            L"Allocated and free blocks",
                                            L"Free blocks only",
                                            L"Heap without block details",
                                            L"Partial buffer pages",
                                            L"Secondary heap address",
                                            L"Memory above a guard page",
                                            L"Private pages in mapped views",
                                            L"Working set query buffer",
                                            L"No reliable match"};
typedef struct {
    uintptr_t addr;
    DWORD busy, idle, last;
    DWORD bySize[3];
    bool overlap;
    bool skip;
} OtherPage;
typedef struct {
    U bytes[O_COUNT], bySize[3], busy, idle, total, defaultBytes;
    unsigned regions;
    bool valid, walked, canSum;
    SYSTEMTIME stamp;
} OtherReport;
static OtherReport other;
static bool otherOpen;
ABI_SIZE(OtherPage, HeapPage);
ABI_FIELD(OtherPage, HeapPage, addr);
ABI_FIELD(OtherPage, HeapPage, busy);
ABI_FIELD(OtherPage, HeapPage, bySize);
ABI_FIELD(OtherPage, HeapPage, overlap);
ABI_SIZE(OtherReport, HeapBreakdown);
ABI_FIELD(OtherReport, HeapBreakdown, bytes);
ABI_FIELD(OtherReport, HeapBreakdown, bySize);
ABI_FIELD(OtherReport, HeapBreakdown, busy);
ABI_FIELD(OtherReport, HeapBreakdown, defaultBytes);
ABI_FIELD(OtherReport, HeapBreakdown, canSum);
ABI_FIELD(OtherReport, HeapBreakdown, stamp);
_Static_assert(O_BUSY == 0 && O_MIXED == 1 && O_FREE == 2 && O_REGION == 3 &&
               O_EDGES == 4 && O_HEAPS == 5 && O_STACKS == 6 && O_MAPPED == 7 &&
               O_SAMPLE == 8 && O_UNKNOWN == 9, "statistics.goose heap categories");
static bool touches(uintptr_t addr, const void *p, size_t bytes) {
    uintptr_t b = (uintptr_t)p;
    return p && bytes && (b > addr ? b - addr < sys.dwPageSize : addr - b < bytes);
}
static bool bufferEdge(uintptr_t a) {
    size_t grid = (size_t)Wd * Ht * sizeof(Glyph);
    if (touches(a, front, grid) || touches(a, back, grid) ||
        touches(a, arena, (size_t)capacity * sizeof(W)))
        return true;
    if (rawOn)
        each (i, 2)
            each (k, R_SETS) {
                RawTable *tab = &rawFrame[i].table[k];
                if (touches(a, tab->rows, tab->capacity * sizeof(RawRow)))
                    return true;
            }
    return false;
}
// Clip just the data length reported by HeapWalk to the selected resident pages.
// Spans that overlap or arrive out of order suppress byte-level totals.
static void attributeBlock(OtherPage *pages, int n, uintptr_t lo, DWORD length, bool busy) {
    if (!length || lo > UINTPTR_MAX - length)
        return;
    uintptr_t end = lo + length;
    int l = 0, h = n;
    while (l < h) {
        int m = l + (h - l) / 2;
        if (pages[m].addr + sys.dwPageSize <= lo)
            l = m + 1;
        else
            h = m;
    }
#ifdef HEAP_DIAG
    U portion = 0;
#endif
    for (int i = l; i < n && pages[i].addr < end; i++) {
        OtherPage *p = pages + i;
        DWORD begin = (DWORD)(max(lo, p->addr) - p->addr);
        DWORD last = (DWORD)min((uintptr_t)sys.dwPageSize, end - p->addr);
        if (begin < p->last)
            p->overlap = true;
        p->last = last;
        if (busy) {
#ifdef HEAP_DIAG
            if (!p->skip)
                portion += last - begin;
#endif
            p->busy += last - begin;
            p->bySize[length < 1024 ? 0 : length < 16384 ? 1 : 2] += last - begin;
        } else
            p->idle += last - begin;
    }
#ifdef HEAP_DIAG
    if (busy)
        labPortion(lo, length, portion);
#endif
}
typedef struct {
    void *base[128];
    int n;
} HeapRegions;
static bool scanDefault(OtherPage *pages, int n, HeapRegions *regions) {
    HANDLE heap = GetProcessHeap();
    PROCESS_HEAP_ENTRY e = {0};
    if (!heap || !HeapLock(heap))
        return false;
    // While holding the default heap lock, never allocate, log, render, or
    // acquire another heap. A budget overrun discards the entire walk.
    U start = GetTickCount64();
    bool done = false;
    for (int i = 0; i < 65536; i++) {
        if (!(i % 128) && GetTickCount64() - start >= 16)
            break;
        if (!HeapWalk(heap, &e)) {
            done = GetLastError() == ERROR_NO_MORE_ITEMS;
            break;
        }
        if (e.wFlags & PROCESS_HEAP_REGION) {
            if (regions->n == N(regions->base))
                break;
            regions->base[regions->n++] = e.lpData;
        } else if (!(e.wFlags & PROCESS_HEAP_UNCOMMITTED_RANGE)) {
            attributeBlock(pages, n, (uintptr_t)e.lpData, e.cbData,
                           (e.wFlags & PROCESS_HEAP_ENTRY_BUSY) != 0);
        }
    }
    BOOL unlocked = HeapUnlock(heap);
    return done && unlocked;
}
static bool guardedRange(const MEMORY_BASIC_INFORMATION *m) {
    if (m->Type != MEM_PRIVATE || m->Protect != PAGE_READWRITE || m->BaseAddress == m->AllocationBase ||
        !m->BaseAddress)
        return false;
    MEMORY_BASIC_INFORMATION below;
    return VirtualQuery((void *)((uintptr_t)m->BaseAddress - 1), &below, sizeof(below)) == sizeof(below) &&
           below.AllocationBase == m->AllocationBase && (below.Protect & PAGE_GUARD);
}
static void inspectOther(OtherPage *pages, int n, const void *buffer, DWORD bufferSize) {
    other = (OtherReport){0};
    GetLocalTime(&other.stamp);
    if (n < 0 || (!pages && n))
        return;
    if (n > 1)
        order_heap_pages(SLICE(HeapPage, pages, n));
    HANDLE heaps[64];
    DWORD nheap = GetProcessHeaps(N(heaps), heaps);
    HANDLE primary = GetProcessHeap();
    HeapRegions ranges = {0};
#ifdef HEAP_DIAG
    each (i, n)
        pages[i].skip = touches(pages[i].addr, buffer, bufferSize) || bufferEdge(pages[i].addr);
    labBeginMeasure();
#endif
    other.walked = scanDefault(pages, n, &ranges);
    other.canSum = other.walked;
    if (!other.walked)
        ranges.n = 0;
    other.regions = ranges.n;
    MEMORY_BASIC_INFORMATION m = {0};
    bool inRegion = false, secondary = false, stack = false;
    each (i, n) {
        OtherPage *p = pages + i;
        uintptr_t a = p->addr;
        if (!m.RegionSize || a - (uintptr_t)m.BaseAddress >= m.RegionSize) {
            if (VirtualQuery((const void *)a, &m, sizeof(m)) != sizeof(m))
                m = (MEMORY_BASIC_INFORMATION){0};
            inRegion = false;
            secondary = false;
            stack = guardedRange(&m);
            if (m.Type == MEM_PRIVATE && m.State == MEM_COMMIT && m.AllocationBase) {
                each (j, ranges.n)
                    if (ranges.base[j] == m.AllocationBase)
                        inRegion = true;
                // Heap handles are opaque. Use only a numerical match as a
                // hint, never invoke heap functions on someone else's heap.
                for (DWORD j = 0; j < min(nheap, (DWORD)N(heaps)); j++)
                    if (heaps[j] != primary && heaps[j] == m.AllocationBase)
                        secondary = true;
            }
        }
        Ownership_g flags = {touches(a, buffer, bufferSize), bufferEdge(a), inRegion,
                             secondary, stack, m.Type == MEM_MAPPED};
        account_other((HeapBreakdown_g *)&other, (HeapPage_g *)p, flags, sys.dwPageSize);
    }
    other.valid = true;
}
static W otherText[10][112];
static void describeOther(void) {
    heap_report((HeapBreakdown_g *)&other, resident.priv);
}
static void otherValue(W *buf, int len, int i, int column) {
    if (column == 0) {
        if (i >= 0 && i < N(otherText))
            lstrcpynW(buf, otherText[i], len);
        return;
    }
    if (i < 0 || i >= O_COUNT)
        return;
    if (column == 1)
        lstrcpynW(buf, otherLabel[i], len);
    else if (column == 5)
        lstrcpynW(buf, otherNote[i], len);
    else {
        Words_g value = heap_field((HeapBreakdown_g *)&other, resident.priv, i, column);
        lstrcpynW(buf, (W *)value.units_g.e, len);
    }
}
