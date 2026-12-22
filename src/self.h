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
static Inspector_g inspection;
static bool mapVisible(void) { return inspection.mode_g.tag == ReportMode_g_Map_g_k; }
static bool otherVisible(void) { return inspection.mode_g.tag == ReportMode_g_Other_g_k; }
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
    size_t common = min(a.len, b.len);
    int cmp = common ? _wcsnicmp((const W *)a.data, (const W *)b.data, common) : 0;
    return cmp ? cmp < 0 : a.len < b.len;
}
#ifdef QA
// Independent reference ordering for the verifier.
static int compareMap(const void *a, const void *b) {
    const MapEntry *x = a, *y = b;
    U first = x->priv + (inspection.private_only_g ? 0 : x->shareable), second = y->priv + (inspection.private_only_g ? 0 : y->shareable);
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
    mapCount = order_modules(SLICE(ModuleBytes, memoryMap, mapCount), inspection.private_only_g);
}


static int reportOffset;
static bool requestSample;
#include "other.h"
static void enterReport(void) {
    inspection = inspect_start();
    reportOffset = 0;
    requestSample = true;
}
static int reportRows(void) {
    return report_rows(desk.page_g == STATISTICS, mapVisible(), otherVisible(), mapCount);
}
static int reportMax(void) {
    return report_offset(reportRows(), Ht, 0, INT_MAX);
}
static void reportScroll(int delta) {
    reportOffset = report_offset(reportRows(), Ht, reportOffset, delta);
    changed = true;
}
enum { SPAN_LIMIT = 9 + N(rawFrame) * (1 + R_SETS) };
static int bufferSpans(BufferSpan_g *out) {
    size_t bytes = (size_t)Wd * Ht * sizeof(Glyph);
    int n = 0;
#define SPAN(ptr, len, owner) out[n++] = (BufferSpan_g){(uintptr_t)(ptr), (len), (owner)}
    SPAN(bindings, sizeof(bindings), MEM_PROCESSES);
    SPAN(pr, MAXR * sizeof(*pr), MEM_PROCESSES);
    SPAN(processNames, MAXR * sizeof(LongName), MEM_PROCESSES);
    SPAN(rows, MAXR * sizeof(*rows), MEM_ROWS);
    SPAN(arena, capacity * sizeof(W), MEM_ROWS);
    SPAN(usage, MAXR * sizeof(*usage), MEM_HISTORY);
    SPAN(historyNames, MAXR * sizeof(LongName), MEM_HISTORY);
    SPAN(front, bytes, MEM_CELLS);
    SPAN(back, bytes, MEM_CELLS);
    if (rawOn)
        each (i, N(rawFrame)) {
            RawFrame *f = rawFrame + i;
            SPAN(f->bytes, f->capacity, MEM_SENSORS);
            each (k, R_SETS)
                SPAN(f->table[k].rows, f->table[k].capacity * sizeof(RawRow), MEM_SENSORS);
        }
#undef SPAN
    return n;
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

static int regionOwner(PageClassifier *c, uintptr_t addr) {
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
    if (mapVisible() && owner == MEM_MODULES)
        owner = mapSlot((HMODULE)m.AllocationBase);
    uintptr_t base = (uintptr_t)m.BaseAddress;
    c->cache[c->cursor++ % N(c->cache)] = (PageRegion){base, base + m.RegionSize, owner};
    return owner;
}
static bool residentSnapshot(Resident *out) {
    *out = (Resident){0};
    if (otherVisible())
        other = (OtherReport){0};
    if (mapVisible())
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
        size_t privateCount = 0;
        if (otherVisible())
            for (ULONG_PTR i = 0; i < ws->NumberOfEntries; i++)
                privateCount += !ws->WorkingSetInfo[i].Shared;
        OtherPage *detailPages = otherVisible() ? VirtualAlloc(NULL, max(privateCount, 1) * sizeof(OtherPage),
                                                          MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)
                                           : NULL;
        int numOther = 0;
        PageClassifier c = {0};
        GetCurrentThreadStackLimits(&c.stackLo, &c.stackHi);
        c.image = GetModuleHandleW(NULL);
        BufferSpan_g spans[SPAN_LIMIT];
        int spanCount = bufferSpans(spans);
        PageOwner_g batch[256];
        U addresses[N(batch)];
        int filled = 0;
        for (ULONG_PTR i = 0; i < ws->NumberOfEntries; i++) {
            PSAPI_WORKING_SET_BLOCK p = ws->WorkingSetInfo[i];
            addresses[filled] = (U)p.VirtualPage * sys.dwPageSize;
            batch[filled++] = (PageOwner_g){MEM_OTHER, p.Shared != 0};
            if (filled == N(batch) || i + 1 == ws->NumberOfEntries) {
                classify_pages(SLICE(PageOwner, batch, filled), KEYS(addresses, filled),
                               SLICE(BufferSpan, spans, spanCount), sys.dwPageSize, c.stackLo, c.stackHi, mapVisible());
                each (j, filled) {
                    if (batch[j].index_g == 255)
                        batch[j].index_g = (uint8_t)regionOwner(&c, addresses[j]);
                    if (detailPages && (size_t)numOther < privateCount && !batch[j].shared_g && batch[j].index_g == MEM_OTHER)
                        detailPages[numOther++].addr = addresses[j];
                }
                count_pages((ResidentBytes_g *)out, SLICE(ModuleBytes, memoryMap, mapVisible() ? mapCount : 0),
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
    if (index >= 100 && index < 100 + O_COUNT)
        return nativeText(otherNote[index - 100]);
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
    if (mapVisible())
        finishMap();
    if (otherVisible())
        describeOther();
    SYSTEMTIME clock = {0};
    if (mapVisible())
        GetLocalTime(&clock);
    DWORD handles = 0;
    bool counted = GetProcessHandleCount(h, &handles) != 0;
    SelfSample_g data = {second, GetCurrentProcessId(), m.PageFaultCount, m.WorkingSetSize, m.PrivateUsage,
                         m.PeakWorkingSetSize, p ? p->cpu : -1, p ? p->gpu : -1, p ? p->time : 0,
                         p ? p->read : -1, p ? p->write : -1, p ? p->threads : 0, handles,
                         GetGuiResources(h, GR_GDIOBJECTS), GetGuiResources(h, GR_USEROBJECTS),
                         clock.wHour * 3600 + clock.wMinute * 60 + clock.wSecond,
                         mapVisible(), haveMem, p != NULL, counted};
    W up[48];
    lifetime(up, N(up), (t - firstStart) / 1000);
    selfScale = resident_report((ResidentBytes_g *)&resident, data, nativeText(up));
}
static void updateReport(void) {
    U t = GetTickCount64();
    ReportWork_g work = report_work(desk.page_g, inspection, t, sampleTime, requestSample);
    if (work.tag == ReportWork_g_Capture_g_k) {
        statisticsSample(t);
        requestSample = false;
    }
    reportOffset = report_offset(reportRows(), Ht, reportOffset, 0);
    if (work.tag != ReportWork_g_About_g_k)
        return;
    AboutInfo_g about = {Wd, Ht, dpi, prefs.font_g, refreshMs, prefs.seconds_g, prefs.style_g, GetCurrentProcessId(), count,
                         nativeInventory, v2Active, rawLocal, rawOn, q != NULL, pdReady, ownedSession != 0, prefs.adaptive_g};
    about_report(about, nativeText(APP_VERSION), nativeText(APP_DEVELOPER), nativeText(osBuild),
                 nativeText(iniName), nativeText(resolvedFace));
}


static void inspectView(int command) {
    ReportChange_g change = inspect_view(desk.page_g, command, inspection);
    if (change.effect_g.tag == ReportEffect_g_Ignore_g_k)
        return;
    inspection = change.view_g;
    if (change.effect_g.tag == ReportEffect_g_Reorder_g_k)
        finishMap();
    if (change.effect_g.tag == ReportEffect_g_Sample_g_k)
        requestSample = true;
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
    size_t limit = 2400 + (mapVisible() ? (size_t)mapCount * 120 : 0);
    W *list = calloc(limit, sizeof(*list));
    if (!list) {
        toast(L"Not enough memory to copy");
        return;
    }
    if (serialize_report((sl_u16){(gs_u16 *)list, limit}, (ResidentBytes_g *)&resident,
                         (HeapBreakdown_g *)&other, SLICE(ModuleBytes, memoryMap, mapCount),
                         nativeText(APP_VERSION), desk.page_g == ABOUT, otherVisible(), mapVisible()))
        clip(list);
    else
        toast(otherVisible() ? L"Snapshot unavailable. Press F5 to retry." : L"Sample unavailable. Press F5 to retry.");
    free(list);
}
