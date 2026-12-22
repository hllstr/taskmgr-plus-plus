// SPDX-License-Identifier: GPL-3.0-only
// Isolated console probe. A fresh process per sequence avoids inherited cache state.
#define HEAP_DIAG
#include "../src/host.c"
static U base;
static void mark(const char *stage, DWORD bytes, int n, double ms) {
    labStep(stage);
    U sum = 0, small = 0, mid = 0, big = 0, peak = 0, prev = 0;
    int blocks = 0;
    each (i, LAB_N) {
        LabBlock *e = &labTable[labLive][i];
        if (!e->ptr)
            continue;
        sum += e->size;
        if (e->label != labSlots - 1)
            continue;
        blocks++;
        peak = max(peak, e->size);
        if (e->size < 1024)
            small += e->size;
        else if (e->size < 16384)
            mid += e->size;
        else
            big += e->size;
    }
    each (i, LAB_N)
        prev += labTable[1 - labLive][i].size;
    if (!base) {
        base = sum;
        prev = sum;
        small = mid = big = peak = 0;
        blocks = 0;
    }
    printf("%s,%lu,%d,%.3f,%lld,%lld,%d,%llu,%llu,%llu,%llu\n", stage, bytes, n, ms, (I)(sum - base),
           (I)(sum - prev), blocks, small, mid, big, peak);
}
// Measure setup with one subset in a fresh process. No sensor values are logged.
static int probeSetup(const char *sets, BYTE *buffer, DWORD cap) {
    HMODULE adv = GetModuleHandleW(L"advapi32.dll");
    if (!adv)
        return 8;
    DWORD(WINAPI * openQuery)(LPCWSTR, HANDLE *) = (void *)GetProcAddress(adv, "PerfOpenQueryHandle");
    DWORD(WINAPI * add)(HANDLE, V2Id *, DWORD) = (void *)GetProcAddress(adv, "PerfAddCounters");
    DWORD(WINAPI * readData)(HANDLE, void *, DWORD, DWORD *) =
        (void *)GetProcAddress(adv, "PerfQueryCounterData");
    DWORD(WINAPI * closeQuery)(HANDLE) = (void *)GetProcAddress(adv, "PerfCloseQueryHandle");
    HANDLE h = NULL;
    if (!openQuery || !add || !readData || !closeQuery || openQuery(NULL, &h))
        return 9;
    mark("open", 0, 0, 0);
    _Alignas(8) V2Id req[N(v2Wanted)] = {0};
    int n = 0;
    each (i, N(v2Wanted)) {
        V2Field a = v2Wanted[i];
        if (strchr(sets, "GVCDT"[a.set]))
            req[n++] = (V2Id){v2Guid[a.set], 0, sizeof(V2Id), a.id, MAXDWORD, 0, 0, L"*"};
    }
    int rc = 10;
    if (n && !add(h, req, n * sizeof(V2Id))) {
        each (i, n)
            if (req[i].status)
                goto done;
        mark("add", 0, n, 0);
        DWORD bytes = 0;
        if (!readData(h, buffer, cap, &bytes) && bytes >= sizeof(V2Header) && bytes <= cap &&
            ((V2Header *)buffer)->count == (DWORD)n) {
            mark("data", bytes, n, 0);
            rc = 0;
        }
    }
done:
    closeQuery(h);
    mark("closed", 0, 0, 0);
    return labErrors ? 7 : rc;
}
int main(int argc, char **argv) {
    DWORD sz = sizeof(osBuild);
    RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                 L"CurrentBuildNumber", RRF_RT_REG_SZ, NULL, osBuild, &sz);
    // Counter query construction uses Goose even during provider setup.
    goose_init(argc, argv);
    atexit(goose_exit);
    if (!rawLocalIds() || argc < 2)
        return 2;
    LARGE_INTEGER a, b, f;
    QueryPerformanceFrequency(&f);
    DWORD cap = 1024 * 1024;
    BYTE *buf = VirtualAlloc(NULL, cap, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!buf)
        return 3;
    printf("query,bytes,objects,ms,net,delta,new_blocks,small,medium,large,max\n");
    mark("entry", 0, 0, 0);
    if (argc == 3 && !strcmp(argv[1], "--v2")) {
        int rc = probeSetup(argv[2], buf, cap);
        VirtualFree(buf, 0, MEM_RELEASE);
        return rc;
    }
    char tag[64][40];
    for (int i = 1; i < argc && i < N(tag); i++) {
        W q[96] = {0};
        snprintf(tag[i], sizeof(tag[i]), "%02d-%s", i, argv[i]);
        for (const char *p = argv[i]; *p; p++) {
            const char *letters = "GVCDT";
            const char *s = strchr(letters, *p);
            if (!s)
                return 4;
            size_t pos = wcslen(q);
            if (pos + 12 > N(q))
                return 5;
            swprintf(q + pos, N(q) - pos, pos ? L" %lu" : L"%lu", rawKey[s - letters].id[0]);
        }
        if (i > 1)
            Sleep(1000);
        DWORD bytes = cap;
        labStep("prep");
        QueryPerformanceCounter(&a);
        DWORD err = RegQueryValueExW(HKEY_PERFORMANCE_DATA, q, NULL, NULL, buf, &bytes);
        QueryPerformanceCounter(&b);
        if (err || bytes < sizeof(PERF_DATA_BLOCK))
            return 6;
        PERF_DATA_BLOCK *d = (void *)buf;
        mark(tag[i], bytes, d->NumObjectTypes, (b.QuadPart - a.QuadPart) * 1000. / f.QuadPart);
    }
    RegCloseKey(HKEY_PERFORMANCE_DATA);
    mark("closed", 0, 0, 0);
    VirtualFree(buf, 0, MEM_RELEASE);
    return labErrors ? 7 : 0;
}
