// SPDX-License-Identifier: GPL-3.0-only
// Compile this same driver against each checkout. No process handles, GUI,
// provider queries, global shortcuts or actions are used in these fixtures.
#include "host.c"

static LARGE_INTEGER freq;
static double ms(void) {
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    return 1000. * q.QuadPart / freq.QuadPart;
}
static U digest;
static void mix(U value) {
    digest = (digest ^ value) * 1099511628211ULL;
}
static void signature(void) {
    mix(nrows);
    mix(nv);
    each (i, nv)
        mix(views[i]);
    each (i, nrows) {
        Row *r = rows + i;
        mix(r->key);
        mix(r->child);
        mix(r->family);
        mix(r->group);
        mix(r->pin);
        mix(r->show);
        mix(r->flash);
        each (c, ncol) {
            for (const W *p = value(r, c); *p; p++)
                mix(*p);
            mix(0);
            // Hidden group metrics with no reading are represented as either
            // zero or -1 internally. Both must display the same N/A string.
            if (r->child >= 0 || wcscmp(value(r, c), NA))
                mix((I)(r->val[c] * 1000));
        }
    }
}
static void fixture(int size) {
    count = size;
    np = 1;
    ncollapsed = 1;
    folds = 0;
    desk.page_g = 0;
    desk.column_g = 0;
    desk.descending_g = 0;
    desk.selected_g = 0;
    query[0] = 0;
    unlock_order(&desk);
    each (i, count) {
        DWORD pid = 40 + i * 4;
        int family = i / 4;
        Process *p = pr + i;
        *p = (Process){.pid = pid, .ppid = i % 4 ? pid - 4 : 0, .threads = 2 + i % 9,
                       .start = 100000 + i, .group = family % 3, .mem = (i % 73) * 1048576.,
                       .cpu = i % 13 ? (i % 127) * .125 : -1, .gpu = i % 7 ? i % 5 : -1,
                       .arrivedUntil = i % 11 ? 0 : now + 10, .read = 55, .write = 993};
        p->key = procId(p->pid, p->start);
        fmt(p->name, L"\u7a97\u53e3-\u00e9ditor-%04d.exe", family * 73 % 2039);
    }
    pins[0] = pr[7].key;
    collapsed[0] = pr[0].key ^ 0x8000000000000000ULL;
}
static void exercise(int sequence) {
    // Five families of workloads including sorting missing values in both
    // directions, Unicode searches, partial PIDs, details and the Name reset.
    int phase = sequence % 10;
    desk.page_g = phase == 9 ? 5 : 0;
    desk.column_g = (int[]){0, 2, 2, 3, 6, 0, 0, 4, 3, 1}[phase];
    desk.descending_g = phase & 1;
    folds = phase == 5 ? 2 : 0;
    copy(query, phase == 6 ? L"\u00c9DITOR-00" : phase == 8 ? L"18" : L"");
    buildRows();
}
static void churn(void) {
    fixture(100);
    buildRows();
    desk.frozen_g = true;
    captureOrder();
    each (i, 10000) {
        Process *p = pr + (i % count);
        p->key = procId(p->pid, ++p->start);
        p->cpu = i % 100;
        buildRows();
        mix(nv);
        mix(view_index(INTS(views, nv), i % nv));
        if (i % 25 == 24) {
            unlock_order(&desk);
            rebuildView();
            captureOrder();
            desk.frozen_g = true;
        }
    }
    unlock_order(&desk);
}
static void sensors(void) {
    // An identical pair of snapshots goes through the full sensor publisher
    // on both builds. The fixture has no live provider dependencies.
    RawFrame first = {.stamp = 100, .ticks = 1000, .hz = 1000};
    RawFrame second = {.stamp = 200, .ticks = 1500, .hz = 1000};
    RawRow prev[] = {{L"pid_99999_eng_1_engtype_3D", {50}}, {L"adapter", {0, 0}},
                     {L"0,0", {100}}, {L"_Total", {120, 420, 4000, 1500}}, {L"CPUZ", {300}}};
    RawRow next[] = {{prev[0].name, {90}}, {prev[1].name, {1024, 2048}},
                     {prev[2].name, {170}}, {prev[3].name, {170, 620, 6000, 1600}},
                     {prev[4].name, {310}}};
    each (i, R_SETS) {
        first.table[i].rows = prev + i;
        first.table[i].count = first.table[i].capacity = 1;
        first.table[i].bucket[uid(prev[i].name, 0) >> 56] = 1;
        second.table[i].rows = next + i;
        second.table[i].count = second.table[i].capacity = 1;
    }
    beginThermalSample();
    rawPublish(&first, &second, true);
    if (fabs(temp - 36.85) > 1e-8 || sysGpu != 40 || shared != 1024 || dedicated != 2048 ||
        cores[0] != 30 || diskPct != 75 || drate != 4000 || dwrite != 200)
        exit(7);
    drate = dwrite = diskPct = -1;
    next[R_DISK].value[2] = 0;
    rawPublish(&first, &second, false);
    if (drate != -1 || dwrite != -1 || diskPct != -1)
        exit(7);
    DiskRaw a = {.time = 240, .ops = 10, .reads = 3, .writes = 7, .have = 31};
    DiskRaw b = {.time = 340, .ops = 14, .reads = 4, .writes = 10, .queue = 3, .have = 31};
    clearDiskDetails();
    diskCounters(0, &a, &b, 1000, .5, true);
    if (drives[0].queue != 3 || drives[0].latency != 25 || drives[0].iopsR != 2 ||
        drives[0].iopsW != 6 || rate_bytes(90, 100, 1) != -1 || percent_ticks(5, 20) != 25)
        exit(8);
    clearDiskDetails();
    diskCounters(0, &b, &a, 1000, .5, true);
    if (drives[0].latency != -1 || drives[0].iopsR != -1 || drives[0].iopsW != -1)
        exit(9);
}
int main(int argc, char **argv) {
    goose_init(argc, argv);
    QueryPerformanceFrequency(&freq);
    pr = calloc(MAXR, sizeof(*pr));
    rows = tableMemory(MAXR * sizeof(*rows));
#ifdef TEXT_UNITS
    if (!initText())
        return 2;
#else
    capacity = 65536;
    arena = calloc(capacity, sizeof(W));
#endif
    if (!pr || !rows || !arena)
        return 2;
    Ht = 30;
    Wd = 122;
    now = 500000;
    wallClock = 6000000000ULL;
    sensors();
    const int sizes[] = {100, 250, 300, 1000, 5000, MAXR};
    const int repetitions[] = {10000, 4000, 3000, 500, 50, 30};
    each (s, N(sizes)) {
        fixture(sizes[s]);
        digest = 1;
        each (i, 10) {
            exercise(i);
            signature();
        }
        double start = ms();
        each (i, repetitions[s])
            exercise(i);
        printf("rows=%d loops=%d mean_ms=%.6f digest=%016llx\n", count, repetitions[s],
               (ms() - start) / repetitions[s], digest);
        fflush(stdout);
    }
    digest = 1;
    double start = ms();
    churn();
    printf("churn=10000 mean_ms=%.6f digest=%016llx\n", (ms() - start) / 10000., digest);
    free(pr);
    VirtualFree(rows, 0, MEM_RELEASE);
#ifdef TEXT_UNITS
    VirtualFree(arena, 0, MEM_RELEASE);
#else
    free(arena);
#endif
    goose_exit();
    return 0;
}
