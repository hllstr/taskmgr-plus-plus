// SPDX-License-Identifier: GPL-3.0-only
// Statistics only queries this instance. The page walk runs only when
// Statistics is visible and never reads the contents of the pages.
enum {
    MEM_PROCESSES,
    MEM_ROWS,
    MEM_HISTORY,
    MEM_CELLS,
    MEM_SENSORS,
    MEM_GLOBALS,
    MEM_MODULES,
    MEM_STACK,
    MEM_OTHER,
    MEM_CLASSES
};
static const W *const memoryLabels[MEM_CLASSES] = {
    L"Process records", L"Rows & text",   L"App history",     L"Display grids", L"Sensor buffers",
    L"App image",       L"DLLs & images", L"UI thread stack", L"Other private"};
static const W *const activityLabels[9] = {L"CPU",      L"CPU time",  L"GPU",
                                           L"Threads",  L"Handles",   L"GDI / USER",
                                           L"I/O read", L"I/O write", L"Page faults"};
#define MIB 1048576.
typedef struct {
    U total, priv, shareable, bytes[MEM_CLASSES];
    bool valid;
} Resident;
ABI_SIZE(Resident, ResidentBytes);
ABI_FIELD(Resident, ResidentBytes, priv);
ABI_FIELD(Resident, ResidentBytes, bytes);
ABI_FIELD(Resident, ResidentBytes, valid);
_Static_assert(MEM_MODULES == 6 && MEM_CLASSES == 9, "statistics.goose categories");
static Resident resident;
static U selfScale, sampleTime;
static W selfText[54][96];
// Memory map is an on-demand snapshot. Keep labels short and omit paths.
// The last slot groups overflow so every page always contributes exactly once.
typedef struct {
    HMODULE base;
    U priv, shareable;
    W name[48];
} MapEntry;
ABI_SIZE(MapEntry, ModuleBytes);
ABI_FIELD(MapEntry, ModuleBytes, priv);
ABI_FIELD(MapEntry, ModuleBytes, shareable);
ABI_FIELD(MapEntry, ModuleBytes, name);
static MapEntry memoryMap[192];
_Static_assert(N(memoryMap) <= 256, "PageOwner index width");
static int mapCount;
static bool mapOpen, mapPrivate;
static int mapSlot(HMODULE base) {
    for (int i = MEM_CLASSES; i < mapCount; i++)
        if (memoryMap[i].base == base)
            return i;
    if (mapCount >= N(memoryMap))
        return MEM_MODULES;
    int i = mapCount++;
    memoryMap[i] = (MapEntry){.base = base};
    W file[MAX_PATH];
    DWORD n = GetModuleFileNameW(base, file, N(file));
    if (n && n < N(file)) {
        W *last = wcsrchr(file, L'\\');
        copy(memoryMap[i].name, last ? last + 1 : file);
    } else
        copy(memoryMap[i].name, L"Unnamed image");
    return i;
}
uint8_t module_before(sl_u16 a, sl_u16 b) {
    return _wcsicmp((const W *)a.data, (const W *)b.data) < 0;
}
#ifdef QA
// Independent reference ordering for the verifier.
static int compareMap(const void *a, const void *b) {
    const MapEntry *x = a, *y = b;
    U first = x->priv + (mapPrivate ? 0 : x->shareable), second = y->priv + (mapPrivate ? 0 : y->shareable);
    if (first != second)
        return first > second ? -1 : 1;
    return _wcsicmp(x->name, y->name);
}
#endif
static void prepareMap(void) {
    mapCount = MEM_CLASSES;
    each (i, MEM_CLASSES) {
        memoryMap[i] = (MapEntry){0};
        copy(memoryMap[i].name, memoryLabels[i]);
    }
    copy(memoryMap[MEM_MODULES].name, L"Remaining images");
    copy(memoryMap[MEM_GLOBALS].name, L"Taskmgr++.exe");
    copy(memoryMap[MEM_OTHER].name, L"Heap, mappings & other");
}
static void finishMap(void) {
    mapCount = order_modules(SLICE(ModuleBytes, memoryMap, mapCount), mapPrivate);
}
static void mapValue(W *result, int length, int row, int col) {
    if (row < 0 || row >= mapCount)
        return;
    const MapEntry *e = memoryMap + row;
    if (!col)
        lstrcpynW(result, e->name, length);
    else {
        Words_g data = map_size((ModuleBytes_g *)e, col);
        lstrcpynW(result, (W *)data.units_g.e, length);
    }
}

static int reportOffset;
static bool requestSample;
#include "other.h"
static void enterReport(void) {
    otherOpen = false;
    reportOffset = 0;
    mapOpen = mapPrivate = false;
    requestSample = true;
}
static int reportRows(void) {
    // Last populated line in each Goose report, including its row zero.
    if (page == STATISTICS && mapOpen)
        return mapCount + 3;
    return page == STATISTICS && otherOpen ? 21 : 20;
}
static int reportMax(void) {
    return max(0, reportRows() - max(1, Ht - 5));
}
static void reportScroll(int delta) {
    reportOffset = CLAMP(reportOffset + delta, 0, reportMax());
    changed = true;
}
static bool fullPage(uintptr_t addr, const void *ptr, size_t bytes) {
    uintptr_t start = (uintptr_t)ptr;
    return ptr && bytes >= sys.dwPageSize && addr >= start && addr - start <= bytes - sys.dwPageSize;
}
typedef struct {
    uintptr_t low, high;
    int which;
} PageRegion;
typedef struct {
    ULONG_PTR stackLo, stackHi;
    HMODULE image;
    PageRegion cache[32];
    unsigned cursor;
} PageClassifier;

static int pageOwner(PageClassifier *c, uintptr_t addr) {
    // The process, history and row arrays each have a dedicated reservation.
    if (fullPage(addr, pr, MAXR * sizeof(*pr)) || fullPage(addr, processNames, MAXR * sizeof(LongName)))
        return MEM_PROCESSES;
    if (fullPage(addr, rows, MAXR * sizeof(*rows)) || fullPage(addr, arena, capacity * sizeof(W)))
        return MEM_ROWS;
    if (fullPage(addr, usage, MAXR * sizeof(*usage)) || fullPage(addr, historyNames, MAXR * sizeof(LongName)))
        return MEM_HISTORY;
    size_t bytes = (size_t)Wd * Ht * sizeof(Glyph);
    if (fullPage(addr, front, bytes) || fullPage(addr, back, bytes))
        return MEM_CELLS;
    if (rawOn)
        each (i, 2) {
            RawFrame *f = &rawFrame[i];
            if (fullPage(addr, f->bytes, f->capacity))
                return MEM_SENSORS;
            each (k, R_SETS)
                if (fullPage(addr, f->table[k].rows, f->table[k].capacity * sizeof(RawRow)))
                    return MEM_SENSORS;
        }
    if (addr >= c->stackLo && addr < c->stackHi)
        return MEM_STACK;
    // Distinguish private executable image pages from unknown heap/other
    // pages. Only use the region type AFTER the working-set Shared bit.
    each (i, N(c->cache)) {
        PageRegion *r = &c->cache[i];
        if (addr >= r->low && addr < r->high)
            return r->which;
    }
    MEMORY_BASIC_INFORMATION m;
    if (VirtualQuery((const void *)addr, &m, sizeof(m)) != sizeof(m))
        return MEM_OTHER;
    int owner =
        m.Type == MEM_IMAGE ? (m.AllocationBase == c->image ? MEM_GLOBALS : MEM_MODULES) : MEM_OTHER;
    if (mapOpen && owner == MEM_MODULES)
        owner = mapSlot((HMODULE)m.AllocationBase);
    uintptr_t base = (uintptr_t)m.BaseAddress;
    c->cache[c->cursor++ % N(c->cache)] = (PageRegion){base, base + m.RegionSize, owner};
    return owner;
}
static bool residentSnapshot(Resident *out) {
    *out = (Resident){0};
    if (otherOpen)
        other = (OtherReport){0};
    if (mapOpen)
        prepareMap();
    DWORD size = 32768;
    HANDLE h = GetCurrentProcess();
    for (; size <= 4 * 1024 * 1024; size *= 2) {
        PSAPI_WORKING_SET_INFORMATION *ws =
            VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!ws)
            return false;
        if (!QueryWorkingSet(h, ws, size)) {
            DWORD err = GetLastError();
            VirtualFree(ws, 0, MEM_RELEASE);
            if (err != ERROR_BAD_LENGTH)
                return false;
            continue;
        }
        if (!ws->NumberOfEntries ||
            ws->NumberOfEntries > (size - sizeof(ULONG_PTR)) / sizeof(PSAPI_WORKING_SET_BLOCK)) {
            VirtualFree(ws, 0, MEM_RELEASE);
            return false;
        }
        // Allocate scratch after the snapshot so this pass cannot count
        // its own analysis buffer. Release it before any display formatting.
        OtherPage *detailPages = otherOpen ? VirtualAlloc(NULL, ws->NumberOfEntries * sizeof(OtherPage),
                                                          MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)
                                           : NULL;
        int numOther = 0;
        PageClassifier c = {0};
        GetCurrentThreadStackLimits(&c.stackLo, &c.stackHi);
        c.image = GetModuleHandleW(NULL);
        PageOwner_g batch[256];
        int filled = 0;
        for (ULONG_PTR i = 0; i < ws->NumberOfEntries; i++) {
            PSAPI_WORKING_SET_BLOCK p = ws->WorkingSetInfo[i];
            int owner = MEM_OTHER;
            if (!p.Shared || mapOpen) {
                uintptr_t addr = (uintptr_t)p.VirtualPage * sys.dwPageSize;
                owner = pageOwner(&c, addr);
            }
            if (!p.Shared && detailPages && owner == MEM_OTHER)
                detailPages[numOther++].addr = (uintptr_t)p.VirtualPage * sys.dwPageSize;
            batch[filled++] = (PageOwner_g){(uint8_t)owner, p.Shared != 0};
            if (filled == N(batch) || i + 1 == ws->NumberOfEntries) {
                count_pages((ResidentBytes_g *)out, SLICE(ModuleBytes, memoryMap, mapOpen ? mapCount : 0),
                            SLICE(PageOwner, batch, filled), sys.dwPageSize);
                filled = 0;
            }
        }
        if (detailPages) {
            inspectOther(detailPages, numOther, ws, size);
            if (other.total != out->bytes[MEM_OTHER])
                other.valid = false;
            VirtualFree(detailPages, 0, MEM_RELEASE);
        }
        VirtualFree(ws, 0, MEM_RELEASE);
        out->valid = true;
        return true;
    }
    return false;
}
void report_value(gs_i32 index, Words_g value) {
    if ((unsigned)index < N(selfText))
        copy(selfText[index], (W *)value.units_g.e);
    else if (index >= 60 && index < 60 + N(otherText))
        copy(otherText[index - 60], (W *)value.units_g.e);
}
Words_g report_word(gs_i32 index) {
    if ((unsigned)index < N(selfText))
        return nativeText(selfText[index]);
    if (index >= 60 && index < 60 + N(otherText))
        return nativeText(otherText[index - 60]);
    if (index >= 70 && index < 70 + O_COUNT)
        return nativeText(otherLabel[index - 70]);
    if (index >= 80 && index < 80 + MEM_CLASSES)
        return nativeText(memoryLabels[index - 80]);
    if (index >= 90 && index < 90 + N(activityLabels))
        return nativeText(activityLabels[index - 90]);
    return nativeText(NULL);
}
static void statisticsSample(U t) {
    sampleTime = t;
    int me = findProc(GetCurrentProcessId());
    const Process *p = me >= 0 ? pr + me : NULL;
    HANDLE h = GetCurrentProcess();
    PROCESS_MEMORY_COUNTERS_EX m = {sizeof(m)};
    bool haveMem = GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS *)&m, sizeof(m));
    U second = t / 1000;
    residentSnapshot(&resident);
    if (mapOpen)
        finishMap();
    if (otherOpen)
        describeOther();
    SYSTEMTIME clock = {0};
    if (mapOpen)
        GetLocalTime(&clock);
    DWORD handles = 0;
    bool counted = GetProcessHandleCount(h, &handles) != 0;
    SelfSample_g data = {second, GetCurrentProcessId(), m.PageFaultCount, m.WorkingSetSize, m.PrivateUsage,
                         m.PeakWorkingSetSize, p ? p->cpu : -1, p ? p->gpu : -1, p ? p->time : 0,
                         p ? p->read : -1, p ? p->write : -1, p ? p->threads : 0, handles,
                         GetGuiResources(h, GR_GDIOBJECTS), GetGuiResources(h, GR_USEROBJECTS),
                         clock.wHour * 3600 + clock.wMinute * 60 + clock.wSecond,
                         mapOpen, haveMem, p != NULL, counted};
    W up[48];
    lifetime(up, N(up), (t - firstStart) / 1000);
    selfScale = resident_report((ResidentBytes_g *)&resident, data, nativeText(up));
}
static void updateReport(void) {
    if (page == STATISTICS) {
        U t = GetTickCount64();
        if (sample_report(t, sampleTime, requestSample, mapOpen, otherOpen))
            statisticsSample(t);
        reportOffset = min(reportOffset, reportMax());
        requestSample = false;
        return;
    }
    reportOffset = min(reportOffset, reportMax());
    AboutInfo_g about = {Wd, Ht, dpi, fontSize, refreshMs, span, graphmode, GetCurrentProcessId(), count,
                         nativeInventory, v2Active, rawLocal, rawOn, q != NULL, pdReady, ownedSession != 0, adaptive};
    about_report(about, nativeText(APP_VERSION), nativeText(APP_DEVELOPER), nativeText(osBuild),
                 nativeText(iniName), nativeText(resolvedFace));
}
gs_i64 self_metric(gs_i64 key) {
    if (key == 0)
        return reportOffset;
    if (key == 1)
        return reportRows();
    if (key == 2)
        return memory_level(resident.valid, resident.priv);
    if (key == 3)
        return selfScale;
    if (key >= 4 && key < 4 + MEM_CLASSES)
        return resident.priv ? resident.bytes[key - 4] * 1000 / resident.priv : 0;
    if (key == 13)
        return mapOpen;
    if (key == 14)
        return mapPrivate;
    if (key == 15)
        return otherOpen;
    if (key >= 20 && key < 80)
        return resident_point(sampleTime / 1000, 79 - key);
    return 0;
}

static void inspectView(int command) {
    Inspector_g view = inspect_view(page, command, mapOpen, otherOpen, mapPrivate);
    if (!view.resample_g && !view.reorder_g)
        return;
    mapOpen = view.map_g;
    otherOpen = view.other_g;
    mapPrivate = view.private_only_g;
    if (view.reorder_g)
        finishMap();
    requestSample |= view.resample_g;
    reportOffset = 0;
    changed = true;
}
static void toggleMap(void) {
    inspectView(16);
}
static void toggleOther(void) {
    inspectView(18);
}
static void sortMap(void) {
    inspectView(17);
}
static void copyReport(void) {
    size_t limit = 2400 + (mapOpen ? (size_t)mapCount * 120 : 0);
    W *list = calloc(limit, sizeof(*list));
    if (!list) {
        toast(L"Not enough memory to copy");
        return;
    }
    if (serialize_report((sl_u16){(gs_u16 *)list, limit}, (ResidentBytes_g *)&resident,
                         (HeapBreakdown_g *)&other, SLICE(ModuleBytes, memoryMap, mapCount),
                         nativeText(APP_VERSION), page == ABOUT, otherOpen, mapOpen))
        clip(list);
    else
        toast(otherOpen ? L"Snapshot unavailable. Press F5 to retry." : L"Sample unavailable. Press F5 to retry.");
    free(list);
}
