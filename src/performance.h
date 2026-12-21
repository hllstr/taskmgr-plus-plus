// SPDX-License-Identifier: GPL-3.0-only
// Bounded detail model. The C adapter supplies observations and UTF-16 conversions.
typedef struct {
    W key[26], value[104];
    int load, tone;
} HWCell;
typedef struct {
    HWCell side[2];
    int kind;
} HWRow;
typedef struct {
    HWRow rows[288];
    HWCell lead[3];
    W title[144];
    int count, offset, plot, visible;
    bool narrow;
} HardwareView;
ABI_SIZE(HWCell, DetailCell);
ABI_FIELD(HWCell, DetailCell, value);
ABI_FIELD(HWCell, DetailCell, tone);
ABI_SIZE(HWRow, DetailRow);
ABI_FIELD(HWRow, DetailRow, kind);
ABI_SIZE(HardwareView, Details);
ABI_FIELD(HardwareView, Details, rows);
ABI_FIELD(HardwareView, Details, lead);
ABI_FIELD(HardwareView, Details, title);
ABI_FIELD(HardwareView, Details, count);
ABI_FIELD(HardwareView, Details, offset);
ABI_FIELD(HardwareView, Details, plot);
ABI_FIELD(HardwareView, Details, visible);
ABI_FIELD(HardwareView, Details, narrow);
static HardwareView detailView;
#define hwRows (detailView.rows)
#define lead (detailView.lead)
#define hwTitle (detailView.title)
#define hwCount (detailView.count)
#define hwOffset (detailView.offset)
#define hwPlot (detailView.plot)
#define hwVisible (detailView.visible)
static int hwMax(void) {
    return max(0, hwCount - hwVisible);
}
static void hwScroll(int amount) {
    hwOffset = CLAMP(hwOffset + amount, 0, hwMax());
    changed = true;
}
static void hwScrollTo(int y) {
    int track = max(1, hwVisible - 1), start = hwPlot + 7;
    hwOffset = hwMax() * CLAMP(y - start, 0, track) / track;
    changed = true;
}
static const W *hwString(int part, int row) {
    if (row == -4)
        return hwTitle;
    const HWCell *c;
    if (row < 0 && row >= -3)
        c = lead + (-1 - row);
    else if (row < 0 || row >= hwCount)
        return L"";
    else
        c = &hwRows[row].side[part / 2];
    return part % 2 ? c->value : c->key;
}
gs_i64 perf_cell(gs_i64 row, gs_i64 side) {
    if (row >= -3 && row <= -1)
        return thermalColors ? lead[-1 - row].tone : 0;
    if (row < 0 || row >= hwCount)
        return -1;
    if (side < 0)
        return hwRows[row].kind;
    return hwRows[row].side[side == 1].load;
}

// No borrowed native strings cross a call. The adapters return flat records
// from the generated header, never pointers into rolling format buffers.
static Words_g nativeText(const W *s) {
    Words_g out = {0};
    if (s)
        lstrcpynW((W *)out.units_g.e, s, N(out.units_g.e));
    return out;
}
Words_g literal_text(sl_u8 input) {
    Words_g out = {0};
    if (input.len)
        decodeText((W *)out.units_g.e, N(out.units_g.e), input);
    return out;
}
Words_g integer_text(gs_u64 value, gs_i32 digits) {
    Words_g out = {0};
    swprintf((W *)out.units_g.e, N(out.units_g.e), L"%0*llu", CLAMP(digits, 1, 20), value);
    return out;
}
Words_g decimal_text(gs_f64 value, gs_i32 places, uint8_t sign, sl_u8 suffix) {
    W unit[24];
    decodeText(unit, N(unit), suffix);
    Words_g out = {0};
    int n = swprintf((W *)out.units_g.e, N(out.units_g.e), sign ? L"%+.*f%ls" : L"%.*f%ls",
                     CLAMP(places, 0, 6), value, unit);
    return n < 0 ? nativeText(NA) : out;
}

Processor_g processor_data(void) {
    const Zone *z = cpuZone >= 0 ? zonesACPI + cpuZone : NULL;
    Processor_g p = {.name_g = nativeText(cpuName), .uptime_g = nativeText(metricval[7]),
                     .estimate_g = nativeText(cpuEstimate()), .source_g = nativeText(z ? zoneLeaf(z->name) : NULL),
                     .busy_g = busy, .speed_g = frequency, .current_g = z ? z->current : -1,
                     .firmware_g = firmware.clock, .maximum_g = firmware.maximum, .sockets_g = sockets,
                     .physical_g = nphysical, .logical_g = sys.dwNumberOfProcessors,
                     .processes_g = havePerformance ? perfinfo.ProcessCount : pids,
                     .threads_g = havePerformance ? perfinfo.ThreadCount : (DWORD)threadcount,
                     .handles_g = perfinfo.HandleCount, .has_zone_g = z != NULL, .counters_g = havePerformance,
                     .virt_g = IsProcessorFeaturePresent(PF_VIRT_FIRMWARE_ENABLED) != FALSE};
    memcpy(p.cache_g.e, cpuCache, sizeof(cpuCache));
    return p;
}
static double observedPages(SIZE_T n) {
    return havePerformance ? (double)n * perfinfo.PageSize : -1.;
}
MemoryInfo_g memory_data(void) {
    return (MemoryInfo_g){(U)ramTotal, mem.ullAvailPhys, firmware.installed, sys.dwPageSize, ramUsed, ramPct,
                          observedPages(perfinfo.SystemCache), observedPages(perfinfo.CommitTotal),
                          observedPages(perfinfo.CommitLimit), observedPages(perfinfo.CommitPeak),
                          observedPages(perfinfo.KernelTotal), observedPages(perfinfo.KernelPaged),
                          observedPages(perfinfo.KernelNonpaged), firmware.speed, firmware.used,
                          firmware.slots, firmware.type, firmware.form, firmware.unknown};
}
TrimSummary_g trim_data(void) {
    const ReduceResult *r = &lastReduction;
    return (TrimSummary_g){r->selected, r->ok, r->ramBefore, r->ramAfter, r->wsBefore, r->wsAfter,
                           r->stopped, r->measured != 0, r->beforeValid, r->afterValid};
}
Adapter_g adapter_data(void) {
    return (Adapter_g){nativeText(gpuInfo.name), nativeText(gpuInfo.version), nativeText(gpuInfo.date),
                       nativeText(gpuInfo.mode), nativeText(gpuTemperature()), sysGpu, dedicated, shared,
                       (double)gpuInfo.local, (double)gpuInfo.shared, gpuInfo.valid};
}
Engine_g engine_data(gs_i32 index) {
    Engine_g e = {0};
    if (index >= 0 && index < N(engineName) && *engineName[index]) {
        lstrcpynW((W *)e.name_g.units_g.e, engineName[index], 16);
        e.load_g = engineLoad[index];
    }
    return e;
}
DiskTotals_g disk_summary(void) {
    return (DiskTotals_g){diskPct, drate, dwrite};
}
Device_g disk_device(gs_i32 i) {
    if (i < 0 || i >= N(driveInfo))
        return (Device_g){0};
    const DriveInfo *p = &driveInfo[i];
    return (Device_g){nativeText(drives[i].name), nativeText(p->volumes), nativeText(p->model),
                      nativeText(p->bus), nativeText(p->media), nativeText(p->seek), nativeText(p->trim),
                      p->capacity, p->total, p->free, p->system};
}
NetworkInfo_g network_data(void) {
    return (NetworkInfo_g){netRx, netTx, netPeak, netIn, netOut};
}
Link_g link_data(gs_i32 i) {
    if (i < 0 || i >= N(netDetail) || i >= N(localIP))
        return (Link_g){0};
    const NetDetail *a = netDetail + i;
    return (Link_g){nativeText(a->name), nativeText(a->model), nativeText(localIP[i].ip4),
                    nativeText(localIP[i].ip6), a->rx, a->tx, a->rxLink, a->txLink, a->in, a->out,
                    a->packets, a->errors, a->drops, a->index, a->mtu, a->type == IF_TYPE_IEEE80211,
                    a->type == IF_TYPE_ETHERNET_CSMACD, a->luid.Value == localIP[i].luid.Value};
}
Supply_g supply_data(void) {
    return (Supply_g){nativeText(metricval[5]), power.ACLineStatus, power.BatteryLifeTime,
                      power.BatteryLifeTime != BATTERY_UNKNOWN_TIME};
}
Battery_g battery_data(gs_i32 i) {
    if (i < 0 || i >= N(packs))
        return (Battery_g){0};
    const BATTERY_INFORMATION *p = &packs[i].info;
    const BATTERY_STATUS *s = &packs[i].status;
    W chem[5] = {0};
    each (j, 4)
        if (p->Chemistry[j] >= 32 && p->Chemistry[j] <= 126)
            chem[j] = p->Chemistry[j];
    return (Battery_g){nativeText(chem), s->Capacity, p->FullChargedCapacity, p->DesignedCapacity,
                       p->CycleCount, s->Voltage, s->Rate, (p->Capabilities & BATTERY_CAPACITY_RELATIVE) != 0,
                       (s->PowerState & BATTERY_CHARGING) != 0, (s->PowerState & BATTERY_DISCHARGING) != 0,
                       p->DesignedCapacity != BATTERY_UNKNOWN_CAPACITY,
                       s->Voltage && s->Voltage != BATTERY_UNKNOWN_VOLTAGE, (ULONG)s->Rate != BATTERY_UNKNOWN_RATE};
}
Thermal_g thermal_data(void) {
    return (Thermal_g){nativeText(cpuEstimate()), nativeText(metricval[6]), nativeText(gpuTemperature()),
                       graphZone, cpuZone};
}
ZoneData_g zone_data(gs_i32 i) {
    if (i < 0 || i >= N(zonesACPI))
        return (ZoneData_g){0};
    const Zone *z = zonesACPI + i;
    return (ZoneData_g){nativeText(z->name), z->current, z->low, z->high};
}
WindowsInfo_g windows_data(void) {
    return (WindowsInfo_g){nativeText(osName), nativeText(osRelease), nativeText(osBuild),
                           nativeText(manufacturer), nativeText(deviceModel), nativeText(bios),
                           nativeText(display), revision, sysGpu, diskPct, v2Active, rawOn, q != NULL};
}
static void buildHardware(void) {
    if (detail < 0 || detail >= 8)
        return;
    deviceInfo();
    detail_page((Details_g *)&detailView, detail, Wd - sw, Ht,
                (sl_f64){cores, min(sys.dwNumberOfProcessors, 64u)}, KEYS(coreMask, nphysical),
                SLICE(Drive, drives, N(drives)), N(engineName), na, nb, knownZones);
}
