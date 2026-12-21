// SPDX-License-Identifier: GPL-3.0-only
// Used in place of the timing driver in isolated test builds only.
uint64_t requests, requested;
uint64_t stackCommitKiB(void);
static int memoryCheckpoint(FILE *f, const char *stage) {
    PROCESS_MEMORY_COUNTERS_EX m = {sizeof(m)};
    U stacks = stackCommitKiB();
    if (stacks == UINT64_MAX || !GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&m, sizeof(m)))
        return 0;
    Resident r;
    if (!residentSnapshot(&r) || !r.valid)
        return 0;
    fprintf(f, "stage=%s processes=%d rows=%d chars=%d capacity=%d privateKiB=%llu", stage, count,
            nrows, used, capacity, r.priv / 1024);
    fprintf(f, " commitKiB=%llu gooseStackKiB=%llu", (U)m.PrivateUsage / 1024, stacks);
    each (i, MEM_CLASSES)
        fprintf(f, " group%d=%llu", i, r.bytes[i] / 1024);
    fprintf(f, "\n");
    return 1;
}
static int run_bench(void) {
    FILE *f = fopen("memory.log", "w");
    if (!f)
        return 2;
    each (i, 120) { housekeeping(); Sleep(50); }
    if (!memoryCheckpoint(f, "idle"))
        return 3;
    for (int phase = 0; phase < 2; ++phase) {
        int loops = phase ? 20 : 100;
        requests = requested = 0;
        each (i, loops) {
            if (phase) {
                discover();
                measure();
                slowCounters();
                metricsUI();
            }
            buildRows();
            paintGrid();
        }
        fprintf(f, "phase=%s loops=%d requests=%llu bytes=%llu\n", phase ? "sample" : "view",
                loops, (U)requests, (U)requested);
    }
    for (int i = 1; i < PAGE_COUNT; ++i) {
        pageTo(i);
        paintGrid();
    }
    pageTo(0);
    paintGrid();
    if (!memoryCheckpoint(f, "return"))
        return 4;
    fclose(f);
    return 0;
}
