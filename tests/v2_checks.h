// SPDX-License-Identifier: GPL-3.0-only
// Fixture sizes include the padding required by the PerfLib V2 ABI.
static void v2Checks(void) {
    struct {
        V2Instances instances;
        V2Instance row;
        W name[4];
        V2Data data;
        U value;
    } block = {{sizeof(block), 1}, {16, 37}, L"gpu", {8, 16}, 0x1234567800000000ULL};
    RawTable table = {0};
    V2Field field = {R_VRAM, R_SHARED, 3};
    const BYTE *bytes = (const void *)&block;
    CHECK(v2Column(&table, bytes, sizeof(block), field, true));
    CHECK(table.count == 1 && table.rows[0].value[0] == block.value &&
          rawFind(&table, L"gpu") == table.rows);
    block.value = 8192;
    V2Field second = {R_VRAM, R_DEDICATED, 2};
    CHECK(v2Column(&table, bytes, sizeof(block), second, false));
    CHECK(table.rows[0].value[1] == 8192 && table.rows[0].value[0] == 0x1234567800000000ULL);
    W otherName[] = L"oth";
    const W *original = table.rows[0].name;
    table.rows[0].name = otherName;
    CHECK(!v2Column(&table, bytes, sizeof(block), second, false));
    table.rows[0].name = original;
    block.instances.count = MAXDWORD;
    CHECK(!v2Column(&table, bytes, sizeof(block), field, true));
    block.instances.count = 1;
    block.name[3] = L'X';
    CHECK(!v2Column(&table, bytes, sizeof(block), field, true));
    block.name[3] = 0;
    block.row.size = MAXDWORD - 7;
    CHECK(!v2Column(&table, bytes, sizeof(block), field, true));
    block.row.size = 16;
    block.data.bytes = 4;
    CHECK(!v2Column(&table, bytes, sizeof(block), field, true));
    block.data.size = 24;
    CHECK(!v2Column(&table, bytes, sizeof(block), v2Wanted[4], true));
    block.data.size = 16;
    block.value = 0xABCDEF0100000960ULL;
    CHECK(v2Column(&table, bytes, sizeof(block), v2Wanted[4], true));
    CHECK(table.rows[0].value[1] == 2400);
    free(table.rows);

    if (!v2Active)
        return;
    // A synthetic thermal sample must not change any of the three rate timers.
    struct {
        V2Header h;
        V2Counter c;
        V2Instances instances;
        V2Instance row;
        W name[4];
        V2Data data;
        U value;
    } t = {{sizeof(t), 1, 900, 999, 10000000},
           {0, 4, sizeof(t) - sizeof(V2Header)},
           {40, 1},
           {16, 0},
           L"TZ0",
           {4, 16},
           321};
    RawFrame f = {.stamp = 100, .ticks = 200, .hz = 300};
    bytes = (const void *)&t;
    CHECK(v2Decode(&f, 1, bytes, sizeof(t)));
    CHECK(f.stamp == 100 && f.ticks == 200 && f.hz == 300);
    CHECK(f.table[R_TEMP].count == 1 && f.table[R_TEMP].rows[0].value[0] == 321);
    CHECK(!v2Decode(&f, 1, bytes, sizeof(t) - 8));
    t.c.status = ERROR_INVALID_DATA;
    CHECK(!v2Decode(&f, 1, bytes, sizeof(t)));
    t.c.status = 0;
    t.c.size = MAXDWORD - 7;
    CHECK(!v2Decode(&f, 1, bytes, sizeof(t)));
    t.c.size = sizeof(t) - sizeof(V2Header);
    t.c.type = 6;
    CHECK(!v2Decode(&f, 1, bytes, sizeof(t)));
    free(f.table[R_TEMP].rows);
    // Start with deliberately little space. Validate growth, 64-bit inputs,
    // timer association and both thermal schedules against live providers.
    f = (RawFrame){.capacity = 4096};
    CHECK(v2Read(&f, true));
    CHECK(f.capacity > 4096 && f.stamp && f.ticks && f.hz && f.table[R_TEMP].count);
    CHECK(f.table[R_CPU].count && f.table[R_GPU].count && f.table[R_VRAM].count);
    CHECK(v2Read(&f, false));
    CHECK(f.bytes && f.ticks == (U)((PERF_DATA_BLOCK *)f.bytes)->PerfTime.QuadPart);
    if (f.bytes)
        VirtualFree(f.bytes, 0, MEM_RELEASE);
    each (i, R_SETS)
        free(f.table[i].rows);
    // Force a schema mismatch. Do not mix different readers in a rate.
    double priorGPU = sysGpu, priorDisk = diskPct;
    v2Queries[0].n--;
    slowCounters();
    CHECK(!v2Active && rawOn && rawLocal && !q);
    CHECK(!v2Queries[0].handle && !v2Queries[1].handle);
    CHECK(sysGpu == priorGPU && diskPct == priorDisk);
    Sleep(1050);
    now = GetTickCount64();
    slowCounters();
    CHECK(rawOn && !v2Active && frequency > 0 && diskPct >= 0);
}
