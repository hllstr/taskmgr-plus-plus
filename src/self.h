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
        U n = col == 1 ? e->priv : col == 2 ? e->shareable : e->priv + e->shareable;
        swprintf(result, length, L"%8llu KiB", n / 1024);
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
static void statisticsSample(U t) {
    sampleTime = t;
    int me = findProc(GetCurrentProcessId());
    const Process *p = me >= 0 ? pr + me : NULL;
    HANDLE h = GetCurrentProcess();
    PROCESS_MEMORY_COUNTERS_EX m = {sizeof(m)};
    bool haveMem = GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS *)&m, sizeof(m));
    U second = t / 1000;
    bool valid = residentSnapshot(&resident);
    if (mapOpen)
        finishMap();
    if (otherOpen)
        describeOther();
    Trend_g stats = track_memory(second, valid ? resident.priv : 0);
    U peak = stats.peak_g, sum = stats.sum_g;
    int samples = stats.count_g;
    selfScale = stats.scale_g;
    each (i, N(selfText))
        copy(selfText[i], NA);
    if (mapOpen) {
        SYSTEMTIME clock;
        GetLocalTime(&clock);
        fmt(selfText[46], L"Memory map    /    Snapshot %02u:%02u:%02u", clock.wHour, clock.wMinute,
            clock.wSecond);
        if (valid) {
            fmt(selfText[47], L"%8llu KiB", resident.priv / 1024);
            fmt(selfText[48], L"%8llu KiB", resident.shareable / 1024);
            fmt(selfText[49], L"%8llu KiB", resident.total / 1024);
        }
    }
    W up[48];
    lifetime(up, N(up), (t - firstStart) / 1000);
    fmt(selfText[0], L"Taskmgr++.exe    PID %lu    Uptime %ls", GetCurrentProcessId(), up);
    if (valid) {
        fmt(selfText[1], L"%.2f MiB", resident.priv / MIB);
        fmt(selfText[2], L"%.2f MiB", resident.shareable / MIB);
        fmt(selfText[3], L"%.2f MiB", resident.total / MIB);
        if (resident.total) {
            fmt(selfText[5], L"%.1f%% of total", 100. * resident.priv / resident.total);
            fmt(selfText[6], L"%.1f%% of total", 100. * resident.shareable / resident.total);
        }
    } else if (haveMem)
        fmt(selfText[3], L"%.2f MiB", m.WorkingSetSize / MIB);
    if (haveMem) {
        fmt(selfText[4], L"%.2f MiB", m.PrivateUsage / MIB);
        fmt(selfText[7], L"Peak %.2f MiB", m.PeakWorkingSetSize / MIB);
        fmt(selfText[26], L"%lu", m.PageFaultCount);
    }
    if (samples)
        fmt(selfText[8], L"Avg %.2f   Peak %.2f MiB   Scale %.1f MiB", sum / MIB / samples, peak / MIB,
            selfScale / MIB);
    each (i, MEM_CLASSES) {
        if (valid) {
            fmt(selfText[9 + i], L"%7llu KiB", resident.bytes[i] / 1024);
            if (resident.priv)
                fmt(selfText[27 + i], L"%5.1f%%", 100. * resident.bytes[i] / resident.priv);
        }
    }
    if (p) {
        if (p->cpu >= 0)
            fmt(selfText[18], L"%.3f%%", p->cpu);
        if (p->time)
            fmt(selfText[19], L"%.2f s", p->time / 1e7);
        if (p->gpu >= 0)
            fmt(selfText[20], L"%.2f%%", p->gpu);
        fmt(selfText[21], L"%lu", p->threads);
        RATE(selfText[24], p->read);
        RATE(selfText[25], p->write);
    }
    DWORD handles;
    if (GetProcessHandleCount(h, &handles))
        fmt(selfText[22], L"%lu", handles);
    fmt(selfText[23], L"%lu / %lu", GetGuiResources(h, GR_GDIOBJECTS), GetGuiResources(h, GR_USEROBJECTS));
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
    fmt(selfText[36], L"v%ls", APP_VERSION);
    copy(selfText[50], APP_DEVELOPER);
    fmt(selfText[37], L"Windows x64   /   Build %ls", osBuild);
    fmt(selfText[38], L"%.20ls   /   %.31ls   /   %d px", iniName, resolvedFace, fontSize);
    fmt(selfText[39], L"%d x %d cells   /   %d dpi", Wd, Ht, dpi);
    copy(selfText[40], nativeInventory ? L"Native snapshot" : L"Toolhelp");
    copy(selfText[41], v2Active   ? L"PerfLib V2 + PerfDisk"
                       : rawLocal ? L"Direct / local IDs"
                       : rawOn    ? L"Direct / dictionary"
                       : q        ? L"PDH fallback"
                       : !pdReady ? L"Starting"
                                  : NA);
    copy(selfText[42], ownedSession ? L"On   /   ETW" : L"Off");
    fmt(selfText[43], L"%ls   /   %d ms", adaptive ? L"Adaptive" : L"Fixed", refreshMs);
    fmt(selfText[44], L"%ls   /   %d seconds", graphNames[graphmode], span);
    fmt(selfText[45], L"%lu   /   %d processes tracked", GetCurrentProcessId(), count);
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
static void toggleOther(void) {
    if (page != STATISTICS)
        return;
    otherOpen = !otherOpen;
    mapOpen = false;
    reportOffset = 0;
    requestSample = changed = true;
}
static void toggleMap(void) {
    if (page != STATISTICS)
        return;
    mapOpen = !mapOpen;
    otherOpen = false;
    requestSample = true;
    reportOffset = 0;
    changed = true;
}
static void sortMap(void) {
    if (page != STATISTICS || !mapOpen)
        return;
    mapPrivate = !mapPrivate;
    finishMap();
    reportOffset = 0;
    changed = true;
}
static void copyReport(void) {
    if (page == STATISTICS && otherOpen) {
        copyOther();
        return;
    }
    W s[2400];
    if (page == STATISTICS && mapOpen && resident.valid) {
        size_t limit = 256 + (size_t)mapCount * 120;
        W *list = calloc(limit, sizeof(*list));
        if (!list) {
            toast(L"Not enough memory to copy");
            return;
        }
        int at = swprintf(list, limit, L"Taskmgr++ %ls\r\nGroup\tPrivate KiB\tShareable KiB\tTotal KiB\r\n",
                          selfText[46]);
        each (i, mapCount) {
            const MapEntry *e = &memoryMap[i];
            int n = swprintf(list + at, limit - at, L"%ls\t%llu\t%llu\t%llu\r\n", e->name, e->priv / 1024,
                             e->shareable / 1024, (e->priv + e->shareable) / 1024);
            if (n <= 0) {
                free(list);
                return;
            }
            at += n;
        }
        clip(list);
        free(list);
        return;
    }
    if (page == ABOUT) {
        fmt(s, L"Taskmgr++ %ls   /   %ls\r\nDeveloper   " APP_DEVELOPER L"\r\n%ls\r\n%ls\r\n%ls   /   %ls   /   I/O tracing %ls\r\n%ls",
            selfText[36], selfText[37], selfText[38], selfText[39], selfText[40], selfText[41],
            selfText[42], selfText[43]);
    } else {
        if (!resident.valid) {
            toast(L"Sample unavailable. Press F5 to retry.");
            return;
        }
        fmt(s,
            L"Taskmgr++ v%ls   /   %ls\r\nPrivate %llu B   /   Shareable %llu B   /   Total %llu "
            L"B\r\nPrivate commit %ls   /   %ls\r\n",
            APP_VERSION, selfText[0], resident.priv, resident.shareable, resident.total, selfText[4],
            selfText[8]);
        each (i, MEM_CLASSES) {
            W row[112];
            fmt(row, L"%ls  %ls   %ls\r\n", memoryLabels[i], selfText[9 + i], selfText[27 + i]);
            lstrcatW(s, row);
        }
        each (i, N(activityLabels)) {
            W row[112];
            fmt(row, L"%ls  %.70ls\r\n", activityLabels[i], selfText[18 + i]);
            lstrcatW(s, row);
        }
    }
    clip(s);
}
