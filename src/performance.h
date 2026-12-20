// SPDX-License-Identifier: GPL-3.0-only
// Bounded detail model. Only visible detail pages are populated. Goose owns layout.
typedef struct {
    W key[26], value[104];
    int load, tone;
} HWCell;
typedef struct {
    HWCell side[2];
    int kind;
} HWRow;
static HWRow hwRows[288];
static HWCell lead[3];
static W hwTitle[144];
static int hwCount, hwOffset, hwPlot, hwVisible;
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
static W textSlots[16][128];
static W *hwFmt(const W *fmt, ...) {
    static unsigned next;
    W *s = textSlots[next++ % N(textSlots)];
    va_list ap;
    va_start(ap, fmt);
    if (vswprintf(s, 128, fmt, ap) < 0)
        s[0] = 0;
    va_end(ap);
    return s;
}
static const W *hwSize(double bytes, bool rate) {
    if (bytes < 0)
        return NA;
    const W *units[] = {L"B", L"KiB", L"MiB", L"GiB", L"TiB"};
    int n = 0;
    while (bytes >= 1024 && n < 4) {
        bytes /= 1024;
        n++;
    }
    return hwFmt(L"%.*f %ls%ls", !n ? 0 : bytes < 10 ? 2 : 1, bytes, units[n], rate ? L"/s" : L"");
}
static const W *szText(double b) {
    return hwSize(b, false);
}
static const W *rateText(double b) {
    return hwSize(b, true);
}
static const W *number(U n) {
    return hwFmt(L"%llu", n);
}
static const W *knownNumber(U n) {
    return n ? number(n) : NA;
}
static const W *pc(double n) {
    return n >= 0 ? hwFmt(L"%.1f%%", n) : NA;
}
static const W *ghz(double n) {
    return n > 0 ? hwFmt(L"%.2f GHz", n / 1000.) : NA;
}
static const W *deg(double n) {
    return n > -100 ? hwFmt(cpuZone >= 0 ? L"%.0f °C" : L"%.1f °C", n) : NA;
}
static const W *bitRate(U n) {
    return n && n != UINT64_MAX ? hwFmt(L"%.1f Mbps", n / 1e6) : NA;
}
static void setCell(HWCell *c, const W *key, const W *value, int load) {
    copy(c->key, key ? key : L"");
    copy(c->value, value && *value ? value : NA);
    c->load = load;
    c->tone = 0;
}
static void head(int n, const W *key, const W *value) {
    setCell(lead + n, key, value, -1);
}
static HWRow *newLine(int kind) {
    if (hwCount == N(hwRows))
        return NULL;
    HWRow *r = hwRows + hwCount++;
    *r = (HWRow){.kind = kind};
    r->side[0].load = r->side[1].load = -1;
    return r;
}
static void section(const W *title, const W *note) {
    HWRow *r = newLine(1);
    if (!r)
        return;
    copy(r->side[0].value, title);
    if (note)
        copy(r->side[1].value, note);
}
static void wide(const W *key, const W *value) {
    HWRow *r = newLine(2);
    if (r)
        setCell(r->side, key, value, -1);
}
static void pair(const W *key, const W *val, const W *key2, const W *val2) {
    if (Wd - sw < 88) {
        wide(key, val);
        wide(key2, val2);
        return;
    }
    HWRow *r = newLine(0);
    if (!r)
        return;
    setCell(r->side, key, val, -1);
    setCell(r->side + 1, key2, val2, -1);
}
static void loadCell(int index, const W *key, double v) {
    bool right = (index & 1) && (Wd - sw >= 88);
    HWRow *r = right && hwCount ? hwRows + hwCount - 1 : newLine(Wd - sw < 88 ? 2 : 0);
    if (!r)
        return;
    setCell(&r->side[right], key, pc(v), v < 0 ? -1 : (int)CLAMP(v + .5, 0., 100.));
}
static const W *pagesText(SIZE_T n) {
    return havePerformance ? szText((double)n * perfinfo.PageSize) : NA;
}
static const W *handlesText(void) {
    return havePerformance ? number(perfinfo.HandleCount) : NA;
}
static const W *osThreads(void) {
    return number(havePerformance ? perfinfo.ThreadCount : (DWORD)threadcount);
}
static const W *osProcesses(void) {
    return number(havePerformance ? perfinfo.ProcessCount : pids);
}
static const W *sourceName(void) {
    return v2Active ? L"PerfLib V2 + PerfDisk" : rawOn ? L"Windows counters" : q ? L"PDH" : L"Starting";
}
static void cpuRows(void) {
    copy(hwTitle, cpuName);
    head(0, L"Utilization", pc(busy));
    head(1, L"Speed", ghz(frequency));
    if (cpuZone >= 0) {
        head(2, L"CPU temp (ACPI est.)", cpuEstimate());
        lead[2].tone = temperatureTone(zonesACPI[cpuZone].current);
    } else
        head(2, L"Up time", metricval[7]);
    section(L"Processor", hwFmt(L"%lu logical processors", sys.dwNumberOfProcessors));
    pair(L"Firmware clock", ghz(firmware.clock), L"Firmware max", ghz(firmware.maximum));
    pair(L"Sockets", knownNumber(sockets), L"Physical cores", knownNumber(nphysical));
    pair(L"Logical processors", number(sys.dwNumberOfProcessors), L"Virtualization",
         IsProcessorFeaturePresent(PF_VIRT_FIRMWARE_ENABLED) ? L"Enabled" : L"Not reported");
    pair(L"L1 cache", cpuCache[0] ? szText(cpuCache[0]) : NA, L"L2 cache",
         cpuCache[1] ? szText(cpuCache[1]) : NA);
    pair(L"L3 cache", cpuCache[2] ? szText(cpuCache[2]) : NA, L"Architecture", L"x64");
    section(L"System activity", NULL);
    if (cpuZone >= 0)
        pair(L"Up time", metricval[7], L"Thermal source",
             hwFmt(L"ACPI %ls", zoneLeaf(zonesACPI[cpuZone].name)));
    pair(L"Processes", osProcesses(), L"Threads", osThreads());
    pair(L"Handles", handlesText(), L"Idle", busy >= 0 ? pc(100 - busy) : NA);
    int n = min((int)sys.dwNumberOfProcessors, 64);
    section(L"Logical load", L"Per processor");
    each (i, n)
        loadCell(i, hwFmt(L"CPU %d", i), cores[i]);
    if (nphysical)
        section(L"Physical load", L"Mean across threads");
    each (i, nphysical) {
        double sum = 0;
        int samples = 0;
        each (j, n)
            if ((coreMask[i] & ((ULONG_PTR)1 << j)) && cores[j] >= 0) {
                sum += cores[j];
                samples++;
            }
        loadCell(i, hwFmt(L"Core %d", i), samples ? sum / samples : -1);
    }
}
static const W *ramKind(unsigned type) {
    switch (type) {
    case 18:
        return L"DDR";
    case 19:
        return L"DDR2";
    case 24:
        return L"DDR3";
    case 26:
        return L"DDR4";
    case 29:
        return L"LPDDR3";
    case 30:
        return L"LPDDR4";
    case 34:
        return L"DDR5";
    case 35:
        return L"LPDDR5";
    default:
        return NA;
    }
}
static void memoryRows(void) {
    fmt(hwTitle, L"%ls usable RAM", szText(ramTotal));
    head(0, L"In use", szText(ramUsed));
    head(1, L"Available", szText(mem.ullAvailPhys));
    head(2, L"Cached", pagesText(perfinfo.SystemCache));
    section(L"Physical memory", pc(ramPct));
    pair(L"Installed", firmware.installed ? szText(firmware.installed) : NA, L"Usable", szText(ramTotal));
    pair(L"HW reserved (est.)", firmware.installed >= ramTotal ? szText(firmware.installed - ramTotal) : NA,
         L"Page size", szText(sys.dwPageSize));
    section(L"Commit and pools", NULL);
    pair(L"Committed", pagesText(perfinfo.CommitTotal), L"Commit limit", pagesText(perfinfo.CommitLimit));
    pair(L"Peak commit", pagesText(perfinfo.CommitPeak), L"Kernel total", pagesText(perfinfo.KernelTotal));
    pair(L"Paged pool", pagesText(perfinfo.KernelPaged), L"Non-paged pool",
         pagesText(perfinfo.KernelNonpaged));
    section(L"Memory devices", L"Firmware report");
    pair(L"Configured speed", firmware.speed ? hwFmt(L"%u MT/s", firmware.speed) : NA, L"Slots used",
         firmware.slots && !firmware.unknown ? hwFmt(L"%u of %u", firmware.used, firmware.slots) : NA);
    pair(L"Memory type", ramKind(firmware.type), L"Form factor",
         firmware.form == 13   ? L"SO-DIMM"
         : firmware.form == 9  ? L"DIMM"
         : firmware.form == 11 ? L"Row of chips"
                               : NA);
    if (lastReduction.selected) {
        ReduceResult *r = &lastReduction;
        section(L"Last memory trim",
                hwFmt(L"%d of %d trimmed%ls", r->ok, r->selected, r->stopped ? L"  /  stopped" : L""));
        pair(L"Available before", r->beforeValid ? hwFmt(L"%.1f MiB", r->ramBefore / 1048576.) : NA,
             L"Available after", r->afterValid ? hwFmt(L"%.1f MiB", r->ramAfter / 1048576.) : NA);
        pair(L"Available change",
             r->beforeValid && r->afterValid
                 ? hwFmt(L"%+.1f MiB", ((double)r->ramAfter - r->ramBefore) / 1048576.)
                 : NA,
             L"Working set change",
             r->measured ? hwFmt(L"%+.1f MiB", ((double)r->wsAfter - r->wsBefore) / 1048576.) : NA);
    }
}
static void gpuRows(void) {
    copy(hwTitle, gpuInfo.name);
    head(0, L"Utilization", pc(sysGpu));
    head(1, L"Dedicated usage", szText(dedicated));
    head(2, L"Shared usage", szText(shared));
    section(L"GPU memory", L"Primary adapter limits");
    pair(L"Dedicated limit", gpuInfo.valid ? szText(gpuInfo.local) : NA, L"Shared limit",
         gpuInfo.valid ? szText(gpuInfo.shared) : NA);
    pair(L"Total usage", shared >= 0 && dedicated >= 0 ? szText(shared + dedicated) : NA, L"Combined limit",
         gpuInfo.valid ? szText(gpuInfo.local + gpuInfo.shared) : NA);
    section(L"GPU engines", L"Current load");
    int n = 0;
    each (i, 256)
        if (engineName[i][0])
            loadCell(n++, hwFmt(L"%d  %.15ls", i, engineName[i]), min(100., engineLoad[i]));
    if (!n)
        wide(L"Engine data", NA);
    section(L"Display adapter", NULL);
    pair(L"Driver version", gpuInfo.version, L"Driver date", gpuInfo.date);
    pair(L"Display mode", gpuInfo.mode, L"GPU temperature", gpuTemperature());
}
static const W *msText(double ms) {
    return ms >= 0 ? hwFmt(L"%.2f ms", ms) : NA;
}
static const W *opsText(double n) {
    return n >= 0 ? hwFmt(L"%.1f /s", n) : NA;
}
static void diskRows(void) {
    int count = 0;
    each (i, ALL_DISKS)
        if (*drives[i].name)
            count++;
    fmt(hwTitle, L"Physical disks    /    %d", count);
    head(0, L"Active time", pc(diskPct));
    head(1, L"Read speed", rateText(drate));
    head(2, L"Write speed", rateText(dwrite));
    DiskDetail *all = drives + ALL_DISKS;
    section(L"All disks", L"PhysicalDisk");
    pair(L"Avg. response", msText(all->latency), L"Queue length",
         all->queue >= 0 ? number(all->queue) : NA);
    pair(L"Read operations", opsText(all->iopsR), L"Write operations", opsText(all->iopsW));
    each (i, ALL_DISKS) {
        DiskDetail *d = drives + i;
        if (!*d->name)
            continue;
        DriveInfo *p = driveInfo + i;
        section(hwFmt(L"Disk %ls", d->name), p->system ? L"System disk" : p->volumes);
        wide(L"Model", p->model);
        pair(L"Bus", p->bus, L"Media (estimate)", p->media);
        pair(L"Seek penalty", p->seek, L"TRIM enabled", p->trim);
        pair(L"Capacity", p->capacity ? szText(p->capacity) : NA, L"Mounted volumes",
             p->total ? szText(p->total) : NA);
        pair(L"Free on volumes", p->total ? szText(p->free) : NA, L"Queue length",
             d->queue >= 0 ? number(d->queue) : NA);
        pair(L"Active time", pc(d->active), L"Avg. response", msText(d->latency));
        pair(L"Read speed", rateText(d->read), L"Write speed", rateText(d->write));
        pair(L"Read operations", opsText(d->iopsR), L"Write operations", opsText(d->iopsW));
    }
    if (!count)
        wide(L"Device data", NA);
}
static void networkRows(void) {
    fmt(hwTitle, L"%d active adapter%ls", na, na == 1 ? L"" : L"s");
    head(0, L"Receive", rateText(netRx));
    head(1, L"Send", rateText(netTx));
    head(2, L"Combined", rateText(netRx >= 0 && netTx >= 0 ? netRx + netTx : -1));
    section(L"Traffic", L"All active adapters");
    pair(L"Received", na ? szText(netIn) : NA, L"Sent", na ? szText(netOut) : NA);
    wide(L"Graph scale", hwFmt(L"%ls    /    Peak send or receive", rateText(netPeak)));
    each (i, na) {
        NetDetail *a = netDetail + i;
        section(a->name, a->type == IF_TYPE_IEEE80211         ? L"Wi-Fi"
                         : a->type == IF_TYPE_ETHERNET_CSMACD ? L"Ethernet"
                                                              : L"Network");
        wide(L"Adapter", a->model);
        pair(L"Receive", rateText(a->rx), L"Send", rateText(a->tx));
        pair(L"Receive link", bitRate(a->rxLink), L"Send link", bitRate(a->txLink));
        pair(L"Received", szText(a->in), L"Sent", szText(a->out));
        pair(L"Packets", number(a->packets), L"MTU", hwFmt(L"%lu B", a->mtu));
        pair(L"Errors", number(a->errors), L"Discarded", number(a->drops));
        bool match = a->luid.Value == localIP[i].luid.Value;
        pair(L"IPv4", match ? localIP[i].ip4 : NA, L"Interface index", number(a->index));
        wide(L"IPv6", match ? localIP[i].ip6 : NA);
    }
    if (!na)
        wide(L"Link status", L"No active hardware adapter");
}
static const W *packCapacity(ULONG n, bool relative) {
    return n != BATTERY_UNKNOWN_CAPACITY ? hwFmt(L"%lu %ls", n, relative ? L"units" : L"mWh") : NA;
}
static void batteryRows(void) {
    fmt(hwTitle, L"Power supply    /    %d battery pack%ls", nb, nb == 1 ? L"" : L"s");
    head(0, L"Charge", metricval[5]);
    head(1, L"Power source",
         power.ACLineStatus == 1   ? L"AC power"
         : power.ACLineStatus == 0 ? L"Battery"
                                   : NA);
    head(2, L"Time remaining",
         power.BatteryLifeTime != BATTERY_UNKNOWN_TIME
             ? hwFmt(L"%lu h %02lu min", power.BatteryLifeTime / 3600, power.BatteryLifeTime / 60 % 60)
             : NA);
    each (i, nb) {
        BATTERY_INFORMATION *p = &packs[i].info;
        BATTERY_STATUS *s = &packs[i].status;
        bool relative = p->Capabilities & BATTERY_CAPACITY_RELATIVE;
        section(hwFmt(L"Battery %d    /    %ls", i + 1, pc(100. * s->Capacity / p->FullChargedCapacity)),
                s->PowerState & BATTERY_CHARGING      ? L"Charging"
                : s->PowerState & BATTERY_DISCHARGING ? L"Discharging"
                                                      : L"Idle");
        pair(L"Remaining", packCapacity(s->Capacity, relative), L"Full charge",
             packCapacity(p->FullChargedCapacity, relative));
        bool design = p->DesignedCapacity && p->DesignedCapacity != BATTERY_UNKNOWN_CAPACITY;
        pair(L"Design capacity", design ? packCapacity(p->DesignedCapacity, relative) : NA,
             L"Full / design", design ? pc(100. * p->FullChargedCapacity / p->DesignedCapacity) : NA);
        pair(L"Voltage",
             s->Voltage && s->Voltage != BATTERY_UNKNOWN_VOLTAGE ? hwFmt(L"%.2f V", s->Voltage / 1000.)
                                                                 : NA,
             L"Power rate",
             (ULONG)s->Rate == BATTERY_UNKNOWN_RATE || relative ? NA : hwFmt(L"%+.2f W", s->Rate / 1000.));
        W chem[5] = {0};
        each (j, 4)
            if (p->Chemistry[j] >= 32 && p->Chemistry[j] <= 126)
                chem[j] = p->Chemistry[j];
        pair(L"Chemistry", chem, L"Charge cycles", knownNumber(p->CycleCount));
    }
    if (!nb) {
        section(L"Battery information", NULL);
        wide(L"Pack data", L"No battery pack reported");
    }
}
static void thermalRows(void) {
    copy(hwTitle, cpuZone >= 0 ? L"CPU temperature" : L"ACPI thermal zones");
    if (cpuZone >= 0)
        head(0, L"CPU temp (ACPI est.)", cpuEstimate());
    else
        head(0, L"Current", metricval[6]);
    Zone *z = graphZone >= 0 ? &zonesACPI[graphZone] : NULL;
    head(1, L"Zone minimum", z ? deg(z->low) : NA);
    head(2, L"Zone maximum", z ? deg(z->high) : NA);
    if (z && graphZone == cpuZone) {
        lead[0].tone = temperatureTone(z->current);
        lead[1].tone = temperatureTone(z->low);
        lead[2].tone = temperatureTone(z->high);
    }
    section(L"Firmware readings", L"Since launch");
    wide(L"Graph source", z ? z->name : NA);
    wide(L"Sensor type", cpuZone >= 0 ? L"ACPI zone    /    Package sensor unavailable"
                                      : L"ACPI thermal zone");
    each (i, knownZones) {
        Zone *a = zonesACPI + i;
        int first = hwCount;
        section(hwFmt(L"Zone %d    /    %ls", i + 1, a->name), deg(a->current));
        pair(L"Minimum", deg(a->low), L"Maximum", deg(a->high));
        if (i == cpuZone && hwCount >= first + 2) {
            // The minimum and maximum share a row in the two-column layout.
            hwRows[first].side[1].tone = temperatureTone(a->current);
            hwRows[first + 1].side[0].tone = temperatureTone(a->low);
            hwRows[hwCount - 1].side[hwCount == first + 2].tone = temperatureTone(a->high);
        }
    }
    section(L"Graphics", L"Primary display adapter");
    wide(L"GPU temperature", gpuTemperature());
}
static void systemRows(void) {
    copy(hwTitle, osName);
    head(0, L"Up time", metricval[7]);
    head(1, L"Processes", osProcesses());
    head(2, L"Threads", osThreads());
    section(L"Windows", L"x64");
    pair(L"Version", osRelease, L"OS build", revision ? hwFmt(L"%ls.%lu", osBuild, revision) : osBuild);
    pair(L"Handles", handlesText(), L"Page size", szText(sys.dwPageSize));
    section(L"Device", NULL);
    pair(L"Manufacturer", manufacturer, L"Model", deviceModel);
    wide(L"BIOS version", bios);
    wide(L"Processor", cpuName);
    wide(L"Graphics", display);
    pair(L"Cores", knownNumber(nphysical), L"Logical processors", number(sys.dwNumberOfProcessors));
    pair(L"Physical memory", szText(ramTotal), L"Available", szText(mem.ullAvailPhys));
    section(L"Hardware monitoring", sourceName());
    pair(L"CPU load", pc(busy), L"GPU load", pc(sysGpu));
    pair(L"Active network links", number(na), L"Battery packs", number(nb));
    pair(L"Thermal zones", number(knownZones), L"Disk activity", pc(diskPct));
}
static void buildHardware(void) {
    static const int maxPlot = 8;
    static void (*const builders[])(void) = {cpuRows,     memoryRows,  gpuRows,     diskRows,
                                             networkRows, batteryRows, thermalRows, systemRows};
    if (detail < 0 || detail >= N(builders))
        return;
    deviceInfo();
    hwPlot = detail == 7 ? 0 : CLAMP((Ht - 15) / 3, 2, maxPlot);
    hwCount = 0;
    builders[detail]();
    if (detail != 7)
        hwPlot = max(hwPlot, min(maxPlot, Ht - 9 - hwCount));
    hwVisible = max(0, Ht - hwPlot - 9);
    hwOffset = CLAMP(hwOffset, 0, hwMax());
}
