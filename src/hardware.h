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
    bool adjacent = d->luid.Value == m->InterfaceLuid.Value && d->stamp && now > d->stamp;
    d->rx = adjacent && m->InOctets >= d->in ? rate_bytes(m->InOctets, d->in, now - d->stamp) : -1;
    d->tx = adjacent && m->OutOctets >= d->out ? rate_bytes(m->OutOctets, d->out, now - d->stamp) : -1;
    d->stamp = now;
    d->luid = m->InterfaceLuid;
    d->index = m->InterfaceIndex;
    d->type = m->Type;
    d->mtu = m->Mtu;
    d->in = m->InOctets;
    d->out = m->OutOctets;
    d->rxLink = m->ReceiveLinkSpeed;
    d->txLink = m->TransmitLinkSpeed;
    d->errors = m->InErrors + m->OutErrors;
    d->drops = m->InDiscards + m->OutDiscards;
    d->packets = m->InUcastPkts + m->OutUcastPkts + m->InNUcastPkts + m->OutNUcastPkts;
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
    static const W model[] = L"ThinkPad X270";
    return !_wcsicmp(vendor, L"LENOVO") && !_wcsnicmp(family, model, N(model) - 1) &&
           (!family[N(model) - 1] || family[N(model) - 1] == L' ');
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
static bool cpuCandidate(const W *id, bool thinkpad) {
    const W *leaf = zoneLeaf(id);
    if (thinkpad)
        return !_wcsicmp(id, L"\\_TZ.THM0") || !_wcsicmp(id, L"\\_TZ_.THM0") || !_wcsicmp(id, L"THM0") ||
               !_wcsicmp(id, L"_TZ.THM0");
    // These are still ACPI zone labels, not CPU digital thermal sensors.
    return !_wcsicmp(leaf, L"CPU") || !_wcsicmp(leaf, L"CPUZ") || !_wcsicmp(leaf, L"TCPU") ||
           !_wcsicmp(leaf, L"CPU0");
}
static void beginThermalSample(void) {
    temp = -1;
    // Once associated, never fill a gap in this trace with a different zone.
    graphZone = cpuZone;
    each (i, knownZones)
        zonesACPI[i].current = -1000;
}
static int temperatureTone(double c) {
    return c >= 0 ? (int)temperature_level((int)(c + .5)) : 0;
}
static const W *cpuEstimate(void) {
    static W value[24];
    if (cpuZone < 0 || zonesACPI[cpuZone].current < 0)
        return NA;
    fmt(value, L"~%.0f °C", zonesACPI[cpuZone].current);
    return value;
}
static const W *gpuTemperature(void);
static void observeZone(const W *name, double c) {
    W id[68];
    if (!name || !*name || wcslen(name) >= N(id))
        return;
    copy(id, name);
    int i = 0;
    while (i < knownZones && _wcsicmp(zonesACPI[i].name, id))
        i++;
    if (i == N(zonesACPI))
        return;
    bool candidate = cpuCandidate(id, x270);
    if (candidate && !(c > 0 && c <= 125))
        return;
    Zone *z = zonesACPI + i;
    if (i == knownZones) {
        copy(z->name, id);
        z->low = z->high = c;
        knownZones++;
    }
    z->current = c;
    z->low = min(z->low, c);
    z->high = max(z->high, c);
    if (cpuZone < 0 && candidate)
        cpuZone = i;
    if (i == cpuZone || graphZone < 0) {
        graphZone = i;
        temp = c;
    }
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
    if (!_wcsicmp(name, L"_Total"))
        return ALL_DISKS;
    if (!iswdigit(*name))
        return -1;
    W *tail;
    unsigned long n = wcstoul(name, &tail, 10);
    return n < ALL_DISKS && (!*tail || *tail == L' ') ? (int)n : -1;
}
static void diskCounters(int i, const DiskRaw *a, const DiskRaw *b, U hz, double secs, bool same) {
    DiskDetail *d = &drives[i];
    if (b->have & 1)
        d->queue = b->queue;
    if (!same || !hz || secs <= 0)
        return;
    unsigned both = a->have & b->have;
    DWORD ops = b->ops - a->ops;
    if ((both & 6) == 6 && ops && b->time >= a->time && b->ops >= a->ops)
        d->latency = (double)(b->time - a->time) * 1000. / hz / ops;
    if ((both & 8) && b->reads >= a->reads)
        d->iopsR = (b->reads - a->reads) / secs;
    if ((both & 16) && b->writes >= a->writes)
        d->iopsW = (b->writes - a->writes) / secs;
}
static U cpuCache[3];
static int sockets;
static bool havePerformance;
