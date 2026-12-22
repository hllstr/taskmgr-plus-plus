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
#ifdef QA
static int hwMax(void) {
    return max(0, hwCount - hwVisible);
}
#endif
static void hwScroll(int amount) {
    hwOffset = panel_scroll(hwOffset, hwCount, hwVisible, hwPlot, amount, false);
    changed = true;
}
static void hwScrollTo(int y) {
    hwOffset = panel_scroll(hwOffset, hwCount, hwVisible, hwPlot, y, true);
    changed = true;
}



// Match Windows rounding for signed rates, fixed precision and suffixes.
Words_g native_decimal(gs_f64 value, gs_i32 places, uint8_t sign, sl_u8 suffix) {
    W unit[24];
    decodeText(unit, N(unit), suffix);
    Words_g out = {0};
    int n = swprintf((W *)out.units_g.e, N(out.units_g.e), sign ? L"%+.*f%ls" : L"%.*f%ls",
                     CLAMP(places, 0, 6), value, unit);
    return n < 0 ? nativeText(NA) : out;
}

static Processor_g processor_data(void) {
    const Zone *z = cpuZone >= 0 ? zonesACPI + cpuZone : NULL;
    Processor_g p = {.name_g = nativeText(cpuName), .uptime_g = nativeText(metricval[7]),
                     .estimate_g = nativeText(cpuEstimate()), .source_g = nativeText(z ? zoneLeaf(z->name) : NULL),
                     .busy_g = busy, .speed_g = frequency, .current_g = z ? z->current : -1,
                     .firmware_g = firmware.clock_g, .maximum_g = firmware.maximum_g, .sockets_g = sockets,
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
static MemoryInfo_g memory_data(void) {
    return (MemoryInfo_g){(U)ramTotal, mem.ullAvailPhys, firmware.installed_g, sys.dwPageSize, ramUsed, ramPct,
                          observedPages(perfinfo.SystemCache), observedPages(perfinfo.CommitTotal),
                          observedPages(perfinfo.CommitLimit), observedPages(perfinfo.CommitPeak),
                          observedPages(perfinfo.KernelTotal), observedPages(perfinfo.KernelPaged),
                          observedPages(perfinfo.KernelNonpaged), firmware.speed_g, firmware.used_g,
                          firmware.slots_g, firmware.kind_g, firmware.form_g, firmware.unknown_g};
}
static TrimSummary_g trim_data(void) {
    const ReduceResult *r = &lastReduction;
    return (TrimSummary_g){r->selected, r->ok, r->ramBefore, r->ramAfter, r->wsBefore, r->wsAfter,
                           r->stopped, r->measured != 0, r->beforeValid, r->afterValid};
}
static Adapter_g adapter_data(void) {
    return (Adapter_g){nativeText(gpuInfo.name), nativeText(gpuInfo.version), nativeText(gpuInfo.date),
                       nativeText(gpuInfo.mode), nativeText(gpuValue), sysGpu, dedicated, shared,
                       (double)gpuInfo.local, (double)gpuInfo.shared, gpuInfo.valid};
}
static Engine_g engine_data(gs_i32 index) {
    Engine_g e = {0};
    if (index >= 0 && index < N(engineName) && *engineName[index]) {
        lstrcpynW((W *)e.name_g.units_g.e, engineName[index], 16);
        e.load_g = engineLoad[index];
    }
    return e;
}
static DiskTotals_g disk_summary(void) {
    return (DiskTotals_g){diskPct, drate, dwrite};
}
static Device_g disk_device(gs_i32 i) {
    if (i < 0 || i >= N(driveInfo))
        return (Device_g){0};
    const DriveInfo *p = &driveInfo[i];
    return (Device_g){nativeText(drives[i].name), nativeText(p->volumes), nativeText(p->model),
                      nativeText(p->bus), nativeText(p->media), nativeText(p->seek), nativeText(p->trim),
                      p->capacity, p->total, p->free, p->system};
}
static NetworkInfo_g network_data(void) {
    return (NetworkInfo_g){netRx, netTx, netPeak, netIn, netOut};
}
static Link_g link_data(gs_i32 i) {
    if (i < 0 || i >= N(netDetail) || i >= N(localIP))
        return (Link_g){0};
    const NetDetail *a = netDetail + i;
    return (Link_g){nativeText(a->name), nativeText(a->model), nativeText(localIP[i].ip4),
                    nativeText(localIP[i].ip6), a->rx, a->tx, a->rxLink, a->txLink, a->in, a->out,
                    a->packets, a->errors, a->drops, a->index, a->mtu, a->type == IF_TYPE_IEEE80211,
                    a->type == IF_TYPE_ETHERNET_CSMACD, a->luid.Value == localIP[i].luid.Value};
}
static Supply_g supply_data(void) {
    return (Supply_g){nativeText(metricval[5]), power.ACLineStatus, power.BatteryLifeTime,
                      power.BatteryLifeTime != BATTERY_UNKNOWN_TIME};
}
static Battery_g battery_data(gs_i32 i) {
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
static Thermal_g thermal_data(void) {
    return (Thermal_g){nativeText(cpuEstimate()), nativeText(metricval[6]), nativeText(gpuValue),
                       graphZone, cpuZone};
}
static ZoneData_g zone_data(gs_i32 i) {
    if (i < 0 || i >= N(zonesACPI))
        return (ZoneData_g){0};
    const Zone *z = zonesACPI + i;
    return (ZoneData_g){nativeText(z->name), z->current, z->low, z->high};
}
static WindowsInfo_g windows_data(void) {
    return (WindowsInfo_g){nativeText(osName), nativeText(osRelease), nativeText(osBuild),
                           nativeText(manufacturer), nativeText(deviceModel), nativeText(bios),
                           nativeText(display), revision, sysGpu, diskPct, v2Active, rawOn, q != NULL};
}
static void buildHardware(void) {
    if (desk.detail_g < 0 || desk.detail_g >= 8)
        return;
    deviceInfo();
    PanelInput_g input = {.links_g = na, .packs_g = nb, .zones_g = knownZones};
    union {
        Engine_g engines[N(engineName)];
        Device_g devices[N(driveInfo)];
        Link_g links[N(netDetail)];
        Battery_g batteries[N(packs)];
        ZoneData_g zones[N(zonesACPI)];
    } data;
    int ne = 0, nd = 0, nl = 0, npacks = 0, nz = 0;
    switch (desk.detail_g) {
    case 0: input.processor_g = processor_data(); break;
    case 1:
        input.memory_g = memory_data();
        input.trim_g = trim_data();
        break;
    case 2:
        input.adapter_g = adapter_data();
        ne = N(data.engines);
        each (i, ne) data.engines[i] = engine_data(i);
        break;
    case 3:
        input.disk_g = disk_summary();
        nd = N(data.devices);
        each (i, nd) data.devices[i] = disk_device(i);
        break;
    case 4:
        input.network_g = network_data();
        nl = CLAMP(na, 0, (int)N(data.links));
        each (i, nl) data.links[i] = link_data(i);
        break;
    case 5:
        input.supply_g = supply_data();
        npacks = CLAMP(nb, 0, (int)N(data.batteries));
        each (i, npacks) data.batteries[i] = battery_data(i);
        break;
    case 6:
        input.thermal_g = thermal_data();
        nz = CLAMP(knownZones, 0, (int)N(data.zones));
        each (i, nz) data.zones[i] = zone_data(i);
        break;
    case 7:
        input.windows_g = windows_data();
        input.processor_g = processor_data();
        input.memory_g = memory_data();
        break;
    }
    detail_page((Details_g *)&detailView, desk.detail_g, Wd - sw, Ht,
                (sl_f64){cores, min(sys.dwNumberOfProcessors, 64u)}, KEYS(coreMask, nphysical),
                SLICE(Drive, drives, N(drives)), &input, SLICE(Engine, data.engines, ne),
                SLICE(Device, data.devices, nd), SLICE(Link, data.links, nl),
                SLICE(Battery, data.batteries, npacks), SLICE(ZoneData, data.zones, nz));
}
