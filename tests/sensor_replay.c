// SPDX-License-Identifier: GPL-3.0-only
// Feed identical counter frames through the production publisher in each build.
// Use an independent numeric oracle as well as a cross-build output signature.
#include "host.c"

static void attach(RawTable *table, RawRow *rows, int n) {
    table->count = table->capacity = n;
    table->rows = rows;
    each (i, n) {
        int slot = uid(rows[i].name, 0) >> 56;
        rows[i].next = table->bucket[slot];
        table->bucket[slot] = i + 1;
    }
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    atexit(goose_exit);
    x270 = true;
    U digest = 1469598103934665603ULL;
    enum { NORMAL, REORDER, RESET, STALE, NEW_CLOCK, NO_BASE, NO_HEAT, BAD_HEAT, SATURATED, CASES };
    each (test, CASES) {
        RawFrame a = {.stamp = 10000000, .ticks = 1000, .hz = 1000};
        RawFrame b = {.stamp = 20000000, .ticks = 3000, .hz = 1000};
        const W *gpuA = L"pid_400_eng_2_engtype_3D", *gpuB = L"pid_401_eng_2_engtype_3D";
        RawRow oldGpu[] = {{gpuA, {100}}, {gpuB, {200}}};
        RawRow newGpu[] = {{gpuB, {2000200}}, {gpuA, {3000100}}};
        RawRow oldCpu[] = {{L"0,0", {100}}, {L"0,1", {200}}};
        RawRow newCpu[] = {{L"0,0", {4000100}}, {L"0,1", {7000200}}, {L"_Total", {0, 2396}}};
        RawRow oldDisk[] = {{L"_Total", {20, 40, 10, 20}}};
        RawRow newDisk[] = {{L"_Total", {45, 140, 2010, 6020}}};
        RawRow vram[] = {{L"first", {1234, 100}}, {L"second", {4321, 200}}};
        RawRow zones[] = {{L"\\_TZ.THM1", {302}}, {L"\\_TZ.THM0", {328}}};
        if (test == REORDER) {
            RawRow tmp = newCpu[0];
            newCpu[0] = newCpu[1];
            newCpu[1] = tmp;
        }
        if (test == RESET) {
            newGpu[0].value[0] = newGpu[1].value[0] = newCpu[0].value[0] = 0;
            newDisk[0].value[2] = 0;
        }
        if (test == STALE) {
            b.stamp = a.stamp;
            b.ticks = a.ticks;
        }
        if (test == NEW_CLOCK)
            b.hz *= 2;
        if (test == BAD_HEAT)
            zones[1].value[0] = 0;
        if (test == SATURATED)
            newGpu[0].value[0] = 9900200;
        if (test != NO_BASE) {
            attach(&a.table[R_CPU], oldCpu, N(oldCpu));
            attach(&a.table[R_GPU], oldGpu, N(oldGpu));
            attach(&a.table[R_DISK], oldDisk, N(oldDisk));
        }
        attach(&b.table[R_GPU], newGpu, N(newGpu));
        attach(&b.table[R_CPU], newCpu, N(newCpu));
        attach(&b.table[R_DISK], newDisk, N(newDisk));
        attach(&b.table[R_VRAM], vram, N(vram));
        attach(&b.table[R_TEMP], zones, N(zones));
        clearDiskDetails();
        memset(engineLoad, 0, sizeof(engineLoad));
        cores[0] = cores[1] = sysGpu = frequency = shared = dedicated = diskPct = drate = dwrite = -1;
        beginThermalSample();
        rawPublish(&a, &b, test != NO_HEAT);
        bool rate = test != STALE && test != NO_BASE, ok = rate && test != RESET;
        bool disk = ok && test != NEW_CLOCK;
        double measured[] = {sysGpu, shared, dedicated, frequency, cores[0], cores[1], diskPct, drate, dwrite, temp};
        double expected[] = {ok ? (test == SATURATED ? 100 : 50) : -1, 5555, 300, 2396,
                             ok ? 60 : -1, rate ? 30 : -1, disk ? 75 : -1, disk ? 1000 : -1,
                             disk ? 3000 : -1, test == NO_HEAT || test == BAD_HEAT ? -1 : 54.85};
        each (i, N(expected)) {
            if (!isfinite(measured[i]) || fabs(measured[i] - expected[i]) > 1e-8) {
                fprintf(stderr, "case=%d field=%d got=%.9f expected=%.9f\n", test, i, measured[i], expected[i]);
                return 1;
            }
            digest = (digest ^ (U)llround((measured[i] + 1) * 1e8)) * 1099511628211ULL;
        }
    }
    printf("sensor_cases=%d fields=10 digest=%016llx\n", CASES, digest);
    return 0;
}
