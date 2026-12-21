// SPDX-License-Identifier: GPL-3.0-only
// Additional observations kept alongside the existing system samples.
// Device descriptions are queried only when the relevant detail is open.
typedef struct {
    W name[72], model[92];
    U in, out, rxLink, txLink, errors, drops, stamp, packets;
    DWORD index, type, mtu;
    NET_LUID luid;
    double rx, tx;
} NetDetail;
static NetDetail netDetail[16];
static void observeLink(int slot, const MIB_IF_ROW2 *m) {
    NetDetail *d = &netDetail[slot];
    LinkSample_g sample = {m->InterfaceLuid.Value, now, m->InOctets, m->OutOctets, m->InErrors, m->OutErrors,
                           m->InDiscards, m->OutDiscards, m->InUcastPkts, m->OutUcastPkts, m->InNUcastPkts,
                           m->OutNUcastPkts};
    LinkRates_g ratesNow = link_rates(sample, d->luid.Value, d->stamp, d->in, d->out);
    d->rx = ratesNow.rx_g;
    d->tx = ratesNow.tx_g;
    d->stamp = now;
    d->luid = m->InterfaceLuid;
    d->index = m->InterfaceIndex;
    d->type = m->Type;
    d->mtu = m->Mtu;
    d->in = m->InOctets;
    d->out = m->OutOctets;
    d->rxLink = m->ReceiveLinkSpeed;
    d->txLink = m->TransmitLinkSpeed;
    d->errors = ratesNow.errors_g;
    d->drops = ratesNow.drops_g;
    d->packets = ratesNow.packets_g;
    copy(d->name, m->Alias);
    copy(d->model, m->Description);
}
typedef struct {
    BATTERY_INFORMATION info;
    BATTERY_STATUS status;
} Pack;
static Pack packs[12];
typedef struct {
    W name[68];
    double current, low, high;
} Zone;
static Zone zonesACPI[32];
// THM0 is just a firmware name. Associate it with the CPU area only on
// the ThinkPad family whose _TMP was inspected (EC.TMP0). Even there,
// this is a zone estimate and must never be presented as a package sensor.
static int knownZones, graphZone = -1, cpuZone = -1;
static bool x270;
static bool isX270(const W *vendor, const W *family) {
    return thinkpad_x270(wideSpan(vendor), wideSpan(family));
}
static void identifyThermals(void) {
    const W *key = L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    W vendor[64] = {0}, family[96] = {0};
    DWORD a = sizeof(vendor), b = sizeof(family);
    x270 = !RegGetValueW(HKEY_LOCAL_MACHINE, key, L"SystemManufacturer", RRF_RT_REG_SZ, NULL, vendor, &a) &&
           !RegGetValueW(HKEY_LOCAL_MACHINE, key, L"SystemFamily", RRF_RT_REG_SZ, NULL, family, &b) &&
           isX270(vendor, family);
}
static const W *zoneLeaf(const W *id) {
    const W *dot = wcsrchr(id, L'.');
    return dot ? dot + 1 : id;
}
#ifdef QA
static bool cpuCandidate(const W *id, bool thinkpad) {
    return cpu_candidate(wideSpan(id), thinkpad);
}
#endif
ABI_SIZE(Zone, ThermalSample);
ABI_FIELD(Zone, ThermalSample, name);
ABI_FIELD(Zone, ThermalSample, current);
ABI_FIELD(Zone, ThermalSample, low);
ABI_FIELD(Zone, ThermalSample, high);
#define ZONES SLICE(ThermalSample, zonesACPI, N(zonesACPI))
static Zones_g thermalState(void) {
    return (Zones_g){knownZones, cpuZone, graphZone, temp};
}
static void applyThermal(Zones_g s) {
    knownZones = s.known_g;
    cpuZone = s.cpu_g;
    graphZone = s.graph_g;
    temp = s.temp_g;
}
static void beginThermalSample(void) {
    applyThermal(reset_zones(ZONES, thermalState()));
}
#ifdef QA
static int temperatureTone(double c) {
    return c >= 0 ? (int)temperature_level((int)(c + .5)) : 0;
}
#endif
static const W *cpuEstimate(void) {
    static W value[24];
    if (cpuZone < 0 || zonesACPI[cpuZone].current < 0)
        return NA;
    fmt(value, L"~%.0f °C", zonesACPI[cpuZone].current);
    return value;
}
static W gpuValue[24] = NA;
static const W *gpuTemperature(void);
static void observeZone(const W *name, double c) {
    if (!name)
        return;
    int i = 0;
    while (i < knownZones && _wcsicmp(zonesACPI[i].name, name))
        i++;
    applyThermal(observe_zone(ZONES, thermalState(), i, wideSpan(name), c, x270));
}
typedef struct {
    U time;
    DWORD ops, reads, writes, queue;
    unsigned have;
} DiskRaw;
typedef struct {
    double active, read, write, latency, iopsR, iopsW;
    I queue;
    W name[96];
} DiskDetail;
enum { ALL_DISKS = 18 };
static DiskDetail drives[ALL_DISKS + 1];
static void clearDiskDetails(void) {
    each (i, N(drives))
        drives[i] = (DiskDetail){-1, -1, -1, -1, -1, -1, -1};
}
static int diskIndex(const W *name) {
    return disk_index(wideSpan(name), ALL_DISKS);
}
static void diskCounters(int i, const DiskRaw *a, const DiskRaw *b, U hz, double secs, bool same) {
    ABI_SIZE(DiskRaw, DiskSample);
    ABI_SIZE(DiskDetail, Drive);
    ABI_FIELD(DiskRaw, DiskSample, have);
    ABI_FIELD(DiskDetail, Drive, latency);
    ABI_FIELD(DiskDetail, Drive, queue);
    disk_rates((Drive_g *)&drives[i], (DiskSample_g *)a, (DiskSample_g *)b, hz, secs, same);
}
static U cpuCache[3];
static int sockets;
static bool havePerformance;
