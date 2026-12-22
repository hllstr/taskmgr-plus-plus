// SPDX-License-Identifier: GPL-3.0-only
// Compile against all three revisions. Populate only synthetic device data.
// Hash the displayed UTF-16 text and every observable layout/color decision.
#include "host.c"

static U hash;
static void fold(U v) {
    hash = (hash ^ v) * 1099511628211ULL;
}
static void stringHash(const W *s) {
    while (*s)
        fold(*s++);
    fold(0);
}
static void digestCell(const HWCell *cell) {
    stringHash(cell->key);
    stringHash(cell->value);
    fold(cell->tone);
    fold(cell->load);
}
static void seedPanels(void) {
    now = 123456;
    each (i, N(nextInfo))
        nextInfo[i] = now + 1;
    nextGpuTemp = now + 1;
    sys.dwNumberOfProcessors = 4;
    sys.dwPageSize = 4096;
    busy = 68.4;
    frequency = 2777;
    nphysical = 2;
    sockets = 1;
    coreMask[0] = 3;
    coreMask[1] = 12;
    cores[0] = 91.5;
    cores[1] = 4;
    cores[2] = -1;
    cores[3] = 100;
    cpuCache[0] = 131072;
    cpuCache[1] = 1048576;
    cpuCache[2] = 3145728;
    copy(cpuName, L"Sample CPU Ω");
    copy(metricval[7], L"1d 04:15:06");
    havePerformance = true;
    perfinfo = (PERFORMANCE_INFORMATION){.PageSize = 4096, .SystemCache = 50000, .CommitTotal = 7800,
        .CommitLimit = 412345, .CommitPeak = 17654, .ThreadCount = 2180, .HandleCount = 5001, .ProcessCount = 168};
    firmware.installed_g = 8ULL << 30;
    firmware.used_g = 1;
    firmware.slots_g = 2;
    firmware.kind_g = 26;
    firmware.form_g = 13;
    firmware.speed_g = 2400;
    mem.ullAvailPhys = 3ULL << 30;
    ramTotal = firmware.installed_g - 128 * 1048576;
    ramUsed = ramTotal - mem.ullAvailPhys;
    ramPct = 100 * ramUsed / ramTotal;
    lastReduction = (ReduceResult){.selected = 4, .ok = 3, .measured = 2, .beforeValid = true,
        .afterValid = true, .wsBefore = 18107100, .wsAfter = 3088000, .ramBefore = 1200000,
        .ramAfter = 4500000, .stopped = true};
    sysGpu = 13.45;
    shared = 16384;
    dedicated = 65536;
    gpuInfo.valid = true;
    gpuInfo.shared = 4096ULL << 20;
    gpuInfo.local = 128ULL << 20;
    copy(engineName[2], L"3D");
    copy(engineName[231], L"VideoDecodeExtraLong");
    engineLoad[2] = 104;
    engineLoad[231] = 8.2;
    clearDiskDetails();
    drives[3] = (DiskDetail){56.7, 498000, 4096, 0.92, 3.1, 4.2, 2, L"3 C:"};
    lastDiskMask = 1u << 3;
    driveInfo[3].capacity = 500000000000ULL;
    driveInfo[3].system = true;
    driveInfo[3].bus = L"SATA";
    drate = 498000;
    diskPct = 56.7;
    na = 2;
    netRx = 12000;
    netTx = 22000;
    netDetail[0].type = IF_TYPE_IEEE80211;
    netDetail[0].rxLink = 72000000;
    netDetail[0].rx = 400;
    netDetail[1].type = IF_TYPE_ETHERNET_CSMACD;
    netDetail[1].packets = 9000900999090909ULL;
    netDetail[1].luid.Value = 14;
    nb = 2;
    copy(metricval[5], L"51%");
    power.ACLineStatus = 0;
    power.BatteryLifeTime = 7530;
    each (i, nb) {
        packs[i].info = (BATTERY_INFORMATION){.DesignedCapacity = 51000, .FullChargedCapacity = 44100,
            .Capabilities = i ? BATTERY_CAPACITY_RELATIVE : 0, .Chemistry = {'L', 'I', 'O', 'N'}};
        packs[i].status = (BATTERY_STATUS){.Capacity = 24500, .Voltage = 12850, .Rate = -14750,
            .PowerState = i ? BATTERY_CHARGING : BATTERY_DISCHARGING};
    }
    cpuZone = graphZone = 0;
    knownZones = 2;
    zonesACPI[0] = (Zone){L"ACPI\\THM0", 73.85, 46.1, 92.4};
    zonesACPI[1] = (Zone){L"ACPI\\TZ01", -1000, 30.65, 50.93};
    copy(osBuild, L"19044");
    copy(osName, L"Sample Windows");
    revision = 3847;
}
int main(int argc, char **argv) {
    goose_init(argc, argv);
    seedPanels();
    for (int scenario = 0; scenario < 3; ++scenario) {
        if (scenario == 2) {
            cpuZone = graphZone = -1;
            nb = na = nphysical = knownZones = 0;
            havePerformance = gpuInfo.valid = false;
            clearDiskDetails();
            lastDiskMask = 0;
            memset(engineName, 0, sizeof(engineName));
            power.BatteryLifeTime = BATTERY_UNKNOWN_TIME;
            lastReduction.selected = 0;
        }
        Wd = scenario == 1 ? 74 : 122;
        Ht = scenario == 1 ? 17 : 30;
        sw = scenario == 1 ? 4 : 18;
        for (desk.detail_g = 0; desk.detail_g < 8; ++desk.detail_g) {
            hwOffset = 300;
            buildHardware();
            hash = 1;
            fold(hwOffset);
            fold(hwCount);
            fold(hwPlot);
            fold(hwVisible);
            stringHash(hwTitle);
            each (i, 3)
                digestCell(lead + i);
            each (i, hwCount) {
                fold(hwRows[i].kind);
                each (j, 2)
                    digestCell(&hwRows[i].side[j]);
            }
            printf("case=%d panel=%d rows=%d digest=%016llx\n", scenario, desk.detail_g, hwCount, hash);
        }
    }
    goose_exit();
    return 0;
}
