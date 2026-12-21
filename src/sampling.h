// SPDX-License-Identifier: GPL-3.0-only
// Native sources; every rate uses the elapsed sampling interval.
typedef struct {
    DWORD pid, ppid, threads;
    U key, start, time, arrivedUntil, burstUntil;
    HANDLE handle;
    HWND window;
    int group, active, history;
    W name[32];
    uint32_t longSlot;
    double cpu, mem, gpu, read, write;
    U rb, wb;
    U capturedAt, capturedTime, capturedRead, capturedWrite;
    W engine[24];
    bool hung, fresh, priv;
} Process;
typedef struct {
    W name[32];
    uint32_t longSlot;
    U ticks;
    double rd, wr, peak;
    int running;
} Usage;
// Use inline names for common short executables. Two independent, sparsely
// committed tables cover the full 259 UTF-16 units even when history is full.
// Slot numbers are one-based so a zeroed record always uses its inline name.
typedef W LongName[260];
static LongName *processNames, *historyNames;
static uint32_t storeName(W shortName[32], LongName *bank, int index, const W *name) {
    if (wcslen(name) < 32) {
        lstrcpynW(shortName, name, 32);
        return 0;
    }
    if (index < 0 || index >= MAXR ||
        !VirtualAlloc(bank[index], sizeof(LongName), MEM_COMMIT, PAGE_READWRITE))
        ExitProcess(8);
    copy(bank[index], name);
    shortName[0] = 0;
    return index + 1;
}
static const W *processName(const Process *p) {
    return p->longSlot ? processNames[p->longSlot - 1] : p->name;
}
static const W *historyName(const Usage *u) {
    return u->longSlot ? historyNames[u->longSlot - 1] : u->name;
}
static Process *pr;
static int count, gen;
static U wallClock;
typedef struct {
    U key, until;
    DWORD pid;
    int position;
    W name[96];
} ExitRow;
typedef struct {
    U key, net, io;
    double netRate, diskRate;
} Rates;
#include "bridge.h"
static ExitRow exits[64];
static int exitCursor;
static void clearExits(void) {
    memset(exits, 0, sizeof(exits));
    exitCursor = 0;
}
static void retire(Process *p) {
    if (highlights && orderedPage() && ready && !hidden && !mini) {
        int i = retired_slot(RECORDS, INTS(views, nv), p->key);
        if (i >= 0) {
            ExitRow *x = &exits[exitCursor++ % N(exits)];
            *x = (ExitRow){.key = p->key, .until = now + 3000, .pid = p->pid, .position = i};
            copy(x->name, processName(p));
        }
    }
    if (p->handle)
        CloseHandle(p->handle);
}
static void removeProcess(int index) {
    retire(pr + index);
    if (index == --count)
        return;
    pr[index] = pr[count];
    if (pr[index].longSlot)
        pr[index].longSlot = storeName(pr[index].name, processNames, index, processName(pr + count));
}
static void lifetime(W *buf, int len, I seconds) {
    if (seconds < 0) {
        lstrcpynW(buf, NA, len);
        return;
    }
    if (seconds >= 86400)
        swprintf(buf, len, L"%lldd %02lld:%02lld:%02lld", seconds / 86400, seconds / 3600 % 24,
                 seconds / 60 % 60, seconds % 60);
    else
        swprintf(buf, len, L"%02lld:%02lld:%02lld", seconds / 3600, seconds / 60 % 60, seconds % 60);
}
static Usage *usage;
static int nu;
static DWORD pids = 0;
static int threadcount;
static U cpuClock, cpuIdle, startNet, netIn, netOut, lastMeasure;
static double busy = -1, ramPct, ramTotal, ramUsed, netRx = -1, netTx = -1, netPeak = 1024, sysGpu = -1,
              shared = -1, dedicated = -1, diskPct = -1, drate = -1, dwrite = -1, temp = -1;
static MEMORYSTATUSEX mem = {sizeof(mem)};
static PERFORMANCE_INFORMATION perfinfo = {sizeof(perfinfo)};
static SYSTEM_INFO sys;
static W systemDir[300], cpuName[200], display[200], osBuild[128];
static double cores[256], frequency = -1, engineLoad[256];
static W engineName[256][28];
#include "hardware.h"
static ULONG_PTR coreMask[64];
static int nphysical;
static void coreLayout(void) {
    DWORD size = 0;
    GetLogicalProcessorInformation(NULL, &size);
    if (!size)
        return;
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION *set = malloc(size);
    if (set && GetLogicalProcessorInformation(set, &size)) {
        each (i, size / sizeof(*set)) {
            if (set[i].Relationship == RelationProcessorCore && nphysical < 64)
                coreMask[nphysical++] = set[i].ProcessorMask;
            if (set[i].Relationship == RelationProcessorPackage)
                sockets++;
            if (set[i].Relationship == RelationCache && set[i].Cache.Level >= 1 &&
                set[i].Cache.Level <= 3 && set[i].Cache.Type != CacheTrace)
                cpuCache[set[i].Cache.Level - 1] += set[i].Cache.Size;
        }
    }
    free(set);
}
static int numDisks;
static W batteryText[12][180];
static int nb;
static SYSTEM_POWER_STATUS power;
static int na;
static int findProc(DWORD pid) {
    return by_pid(SAMPLES, pid);
}
static Process *procByKey(U key) {
    int i = by_key(SAMPLES, key);
    return i >= 0 ? pr + i : NULL;
}
static U procId(DWORD pid, U start) {
    return process_key(pid, start);
}
static U created(HANDLE h) {
    FILETIME c, e, k, u;
    return h && GetProcessTimes(h, &c, &e, &k, &u) ? t64(c) : 0;
}
static bool begins(const W *s, const W *q) {
    return !_wcsnicmp(s, q, wcslen(q));
}
static BOOL CALLBACK seeWindow(HWND h, LPARAM ctx) {
    (void)ctx;
    if (!IsWindowVisible(h) || (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) ||
        !GetWindowTextLengthW(h))
        return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    int j = findProc(pid);
    if (j < 0 || pr[j].window)
        return TRUE;
    pr[j].window = h;
    pr[j].hung = IsHungAppWindow(h) != 0;
    return TRUE;
}
static int usageOf(const W *s) {
    each (i, nu)
        if (!_wcsicmp(historyName(usage + i), s))
            return i;
    if (nu >= MAXR)
        return -1;
    growTable(usage, nu, sizeof(*usage));
    usage[nu].longSlot = storeName(usage[nu].name, historyNames, nu, s);
    return nu++;
}
// Read one bounded process snapshot on Windows x64. If its layout is
// unavailable, retain Toolhelp and the standard PDH process counters.
static bool nativeInventory;
static void ingest(const PROCESSENTRY32W *entry, U birth, I physical,
                   const SYSTEM_PROCESS_INFORMATION *stats) {
    const PROCESSENTRY32W e = *entry;
    if (e.th32ProcessID == 0)
        return;
    pids++;
    threadcount += e.cntThreads;
    int j = findProc(e.th32ProcessID);
    if (j >= 0 && replaced(pr[j].start, birth, !wcscmp(processName(pr + j), e.szExeFile),
                            !birth && pr[j].handle && WaitForSingleObject(pr[j].handle, 0) == WAIT_OBJECT_0)) {
        removeProcess(j);
        j = -1;
    }
    if (j < 0) {
        if (count >= MAXR)
            return;
        growTable(pr, count, sizeof(*pr));
        j = count++;
        Process *p = &pr[j];
        *p = (Process){.pid = e.th32ProcessID};
        p->longSlot = storeName(p->name, processNames, j, e.szExeFile);
        p->history = usageOf(e.szExeFile);
        p->handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, p->pid);
        p->start = created(p->handle);
        if (birth && p->start && p->start != birth) {
            CloseHandle(p->handle);
            count--;
            return;
        }
        if (!p->start)
            p->start = birth;
        W path[768];
        DWORD cap = N(path);
        bool systemImage = p->handle && QueryFullProcessImageNameW(p->handle, 0, path, &cap) &&
                           begins(path, systemDir);
        first_sample((Sample_g *)p, procId(p->pid, p->start), now, gen, highlights, systemImage);
    }
    Observation_g observation = {e.th32ParentProcessID, e.cntThreads, birth, physical};
    if (stats) {
        observation.captured_g = true;
        observation.ticks_g = (U)stats->KernelTime.QuadPart + (U)stats->UserTime.QuadPart;
        observation.read_g = stats->IoCounters.ReadTransferCount;
        observation.write_g = stats->IoCounters.WriteTransferCount;
    }
    observe_process((Sample_g *)(pr + j), observation, now, gen, highlights);
}
static bool walkNative(void) {
    typedef LONG(NTAPI * InfoFn)(ULONG, PVOID, ULONG, PULONG);
    static InfoFn query;
    static ULONG capacityBytes = 384 * 1024;
    if (!query)
        query = (InfoFn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation");
    if (!query)
        return false;
    // The MinGW x64 layout calls WorkingSetPrivateSize Reserved[0].
    _Static_assert(offsetof(SYSTEM_PROCESS_INFORMATION, Reserved) == 8 &&
                       offsetof(SYSTEM_PROCESS_INFORMATION, UniqueProcessId) == 80,
                   "unexpected layout");
    BYTE *buf = NULL;
    ULONG usedBytes = 0;
    for (int i = 0; i < 3; i++) {
        buf = VirtualAlloc(NULL, capacityBytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!buf)
            return false;
        LONG s = query(SystemProcessInformation, buf, capacityBytes, &usedBytes);
        if (s >= 0)
            break;
        VirtualFree(buf, 0, MEM_RELEASE);
        buf = NULL;
        if ((ULONG)s != 0xc0000004u || usedBytes > 32 * 1024 * 1024)
            return false;
        capacityBytes = usedBytes + 65536;
    }
    if (!buf)
        return false;
    bool ok = false, verified = false;
    if (usedBytes > capacityBytes)
        goto done;
    for (ULONG ofs = 0;;) {
        if (ofs > usedBytes || usedBytes - ofs < sizeof(SYSTEM_PROCESS_INFORMATION))
            goto done;
        SYSTEM_PROCESS_INFORMATION *p = (void *)(buf + ofs);
        ULONG n = p->NextEntryOffset;
        UINT_PTR name = (UINT_PTR)p->ImageName.Buffer;
        if (p->ImageName.Length &&
            ((p->ImageName.Length & 1) || name < (UINT_PTR)buf || p->ImageName.Length > usedBytes ||
             name > (UINT_PTR)buf + usedBytes - p->ImageName.Length))
            goto done;
        if ((DWORD)(UINT_PTR)p->UniqueProcessId == GetCurrentProcessId()) {
            if (p->Reserved[0].QuadPart <= 0 || p->CreateTime.QuadPart != (I)created(GetCurrentProcess()))
                goto done;
            verified = true;
        }
        if (!n)
            break;
        if (n % 8 || n < sizeof(*p) || n > usedBytes - ofs) {
            ok = false;
            goto done;
        }
        ofs += n;
    }
    if (!verified)
        goto done;
    ok = true;
    gen++;
    threadcount = 0;
    pids = 0;
    PROCESSENTRY32W e = {sizeof(e)};
    for (ULONG ofs = 0;;) {
        SYSTEM_PROCESS_INFORMATION *p = (void *)(buf + ofs);
        e.th32ProcessID = (DWORD)(UINT_PTR)p->UniqueProcessId;
        e.th32ParentProcessID = (DWORD)(UINT_PTR)p->InheritedFromUniqueProcessId;
        e.cntThreads = p->NumberOfThreads;
        int countName = min(p->ImageName.Length / 2, N(e.szExeFile) - 1);
        if (countName)
            memcpy(e.szExeFile, p->ImageName.Buffer, countName * sizeof(W));
        e.szExeFile[countName] = 0;
        if (!countName)
            copy(e.szExeFile, L"System");
        ingest(&e, p->CreateTime.QuadPart, p->Reserved[0].QuadPart, p);
        if (!p->NextEntryOffset)
            break;
        ofs += p->NextEntryOffset;
    }
done:
    VirtualFree(buf, 0, MEM_RELEASE);
    return ok;
}
static void discover(void) {
    nativeInventory = walkNative();
    MEMSTEP("discover / walkNative");
    if (!nativeInventory) {
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE)
            return;
        PROCESSENTRY32W e = {sizeof(e)};
        if (!Process32FirstW(snap, &e)) {
            CloseHandle(snap);
            return;
        }
        gen++;
        threadcount = 0;
        pids = 0;
        do {
            ingest(&e, 0, -1, NULL);
        } while (Process32NextW(snap, &e));
        CloseHandle(snap);
        each (i, count)
            pr[i].priv = false;
    }
    for (int i = count - 1; i >= 0; i--)
        if (pr[i].active != gen) {
            removeProcess(i);
        }
    EnumWindows(seeWindow, 0);
    MEMSTEP("discover / EnumWindows");
    count_running(SAMPLES, SLICE(Totals, usage, nu));
    nm = prune_keys(KEYS(marks, nm), SAMPLES);
    np = prune_keys(KEYS(pins, np), SAMPLES);
}
static void measure(void) {
    FILETIME id, kt, ut, timestamp;
    GetSystemTimeAsFileTime(&timestamp);
    wallClock = t64(timestamp);
    U total = 0;
    if (GetSystemTimes(&id, &kt, &ut)) {
        U clock = t64(kt) + t64(ut), idle = t64(id);
        if (clock > cpuClock && cpuClock) {
            total = clock - cpuClock;
            busy = 100. - percent_ticks(idle - cpuIdle, total);
        }
        cpuClock = clock;
        cpuIdle = idle;
    }
    if (GlobalMemoryStatusEx(&mem)) {
        ramTotal = mem.ullTotalPhys;
        ramUsed = ramTotal - mem.ullAvailPhys;
        ramPct = 100. * ramUsed / ramTotal;
    }
    if (page == 1 || page == 8)
        havePerformance = GetPerformanceInfo(&perfinfo, sizeof(perfinfo)) != 0;
    each (i, count) {
        Process *p = &pr[i];
        if (!p->handle)
            continue;
        FILETIME c, e, k, u;
        bool cached = p->capturedAt == now && nativeInventory;
        if (!cached && !GetProcessTimes(p->handle, &c, &e, &k, &u))
            continue;
        U tick = cached ? p->capturedTime : t64(k) + t64(u);
        if (!p->priv) {
            PROCESS_MEMORY_COUNTERS m = {sizeof(m)};
            if (GetProcessMemoryInfo(p->handle, &m, sizeof(m)))
                p->mem = m.WorkingSetSize;
        }
        IO_COUNTERS io = {0};
        if (cached) {
            io.ReadTransferCount = p->capturedRead;
            io.WriteTransferCount = p->capturedWrite;
        }
        bool valid = cached || GetProcessIoCounters(p->handle, &io);
        account((Sample_g *)p, SLICE(Totals, usage, nu), tick, total, now, lastMeasure,
                highlights, valid, io.ReadTransferCount, io.WriteTransferCount);
    }
    lastMeasure = now;
    MEMSTEP("measure / process metrics");
    // The interface inventory changes far less often than its byte counters.
    static U nextScan;
    static NET_LUID adapters[32];
    static int adapterCount;
    if (now >= nextScan) {
        MIB_IF_TABLE2 *tab = NULL;
        if (GetIfTable2Ex(MibIfTableNormal, &tab) == NO_ERROR && tab) {
            int n = 0;
            each (i, tab->NumEntries) {
                MIB_IF_ROW2 *a = &tab->Table[i];
                if (n < N(adapters) && a->Type != IF_TYPE_SOFTWARE_LOOPBACK &&
                    a->OperStatus == IfOperStatusUp && a->InterfaceAndOperStatusFlags.HardwareInterface) {
                    if (n >= adapterCount || adapters[n].Value != a->InterfaceLuid.Value)
                        startNet = 0;
                    adapters[n++] = a->InterfaceLuid;
                }
            }
            if (n != adapterCount)
                startNet = 0;
            adapterCount = n;
            FreeMibTable(tab);
        }
        nextScan = now + 5000;
        MEMSTEP("measure / GetIfTable2Ex");
    }
    {
        U rx = 0, tx = 0;
        na = 0;
        each (i, adapterCount) {
            MIB_IF_ROW2 entry = {0};
            MIB_IF_ROW2 *a = &entry;
            a->InterfaceLuid = adapters[i];
            if (GetIfEntry2(a) != NO_ERROR || a->OperStatus != IfOperStatusUp)
                continue;
            rx += a->InOctets;
            tx += a->OutOctets;
            if (na < N(netDetail))
                observeLink(na++, a);
        }
        each (i, N(netDetail))
            if (i >= na)
                netDetail[i].stamp = 0;
        Bandwidth_g link = bandwidth(na != 0, now, startNet, rx, tx, netIn, netOut, netPeak);
        netRx = link.rx_g;
        netTx = link.tx_g;
        netPeak = link.peak_g;
        startNet = now;
        netIn = rx;
        netOut = tx;
    }
}
static PDH_HQUERY q, thermalQ;
static PDH_HCOUNTER pd[12];
static bool pdReady;
static void initPdh(void) {
    const W *paths[] = {L"\\Process(*)\\ID Process",
                        L"\\Process(*)\\Working Set - Private",
                        L"\\GPU Engine(*)\\Utilization Percentage",
                        L"\\GPU Adapter Memory(*)\\Shared Usage",
                        L"\\GPU Adapter Memory(*)\\Dedicated Usage",
                        L"\\Processor Information(*)\\% Processor Time",
                        L"\\Processor Information(_Total)\\Processor Frequency",
                        L"\\PhysicalDisk(*)\\% Idle Time",
                        L"\\PhysicalDisk(*)\\Disk Read Bytes/sec",
                        L"\\PhysicalDisk(*)\\Disk Write Bytes/sec",
                        L"\\Thermal Zone Information(*)\\Temperature"};
    if (!performanceCounters() || api_PdhOpenQueryW(NULL, 0, &q))
        return;
    if (api_PdhOpenQueryW(NULL, 0, &thermalQ))
        thermalQ = NULL;
    each (i, N(paths))
        if ((i >= 2 || !nativeInventory) &&
            api_PdhAddEnglishCounterW(i == 10 && thermalQ ? thermalQ : q, paths[i], 0, &pd[i]))
            pd[i] = NULL;
    api_PdhCollectQueryData(q);
}
static PDH_FMT_COUNTERVALUE_ITEM_W *allValues(int i, DWORD *size) {
    DWORD b = 0;
    *size = 0;
    if (!pd[i] ||
        api_PdhGetFormattedCounterArrayW(pd[i], PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &b, size, NULL) !=
            (PDH_STATUS)PDH_MORE_DATA ||
        !b) {
        *size = 0;
        return NULL;
    }
    PDH_FMT_COUNTERVALUE_ITEM_W *items = malloc(b);
    if (!items || api_PdhGetFormattedCounterArrayW(pd[i], PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &b, size, items)) {
        free(items);
        *size = 0;
        return NULL;
    }
    return items;
}
static void sensorValue(int k, const W *s, double v) {
    if (k == 2) {
        const W *e = wcsstr(s, L"_eng_"), *t = wcsstr(s, L"_engtype_");
        int engine = e ? _wtoi(e + 5) : 0;
        if (engine >= 0 && engine < 256) {
            engineLoad[engine] += v;
            if (t)
                copy(engineName[engine], t + 9);
            sysGpu = min(100., max(sysGpu, engineLoad[engine]));
        }
        int j = begins(s, L"pid_") ? findProc(_wtoi(s + 4)) : -1;
        if (j >= 0 && v > pr[j].gpu) {
            pr[j].gpu = min(v, 100.);
            fmt(pr[j].engine, L"GPU 0 - %.12ls", t ? t + 9 : L"Engine");
        }
    } else if (k == 3)
        shared = max(0., shared) + v;
    else if (k == 4)
        dedicated = max(0., dedicated) + v;
    else if (k == 5) {
        const W *p = wcsrchr(s, L',');
        if (p && iswdigit(p[1])) {
            int c = _wtoi(p + 1);
            if (c >= 0 && c < 256)
                cores[c] = CLAMP(v, 0., 100.);
        }
    } else if (k == 10) {
        if (v > 180 && v < 500) {
            observeZone(s, v - 273.15);
        }
    } else if (k >= 7 && k <= 9) {
        int diskNo = diskIndex(s);
        if (diskNo >= 0) {
            DiskDetail *d = drives + diskNo;
            copy(d->name, s);
            if (k == 7)
                d->active = CLAMP(100. - v, 0., 100.);
            if (k == 8)
                d->read = v;
            if (k == 9)
                d->write = v;
        }
        if (!_wcsicmp(s, L"_Total")) {
            if (k == 7)
                diskPct = CLAMP(100. - v, 0., 100.);
            if (k == 8)
                drate = v;
            if (k == 9)
                dwrite = v;
        }
    }
}
#include "raw.h"
static void initCounters(void) {
    if (!nativeInventory || !rawInit())
        initPdh();
}
static void slowCounters(void) {
    static U nextThermal;
    bool sampleTemp = !adaptive || page == 1 || page == 8 || now >= nextThermal;
    if (!rawOn && !thermalQ)
        sampleTemp = true;
    if (sampleTemp)
        beginThermalSample();
    if (rawOn && v2Active && nativeInventory) {
        if (!v2Read(&rawFrame[1 - rawLast], sampleTemp)) {
            // Keep the previous UI reading until we have two legacy samples.
            // Never calculate a rate across two different collection paths.
            v2Stop();
            if (rawRead(&rawFrame[rawLast], true))
                return;
            rawClose();
            initPdh();
            return;
        }
    } else if (rawOn && (!nativeInventory || !rawRead(&rawFrame[1 - rawLast], sampleTemp))) {
        // Keep the previous UI sample while PDH collects its initial baseline.
        rawClose();
        initPdh();
        return;
    }
    if (!rawOn && (!q || api_PdhCollectQueryData(q)))
        return;
    begin_gpu(SAMPLES, nativeInventory, highlights);

    memset(engineName, 0, sizeof(engineName));
    memset(engineLoad, 0, sizeof(engineLoad));
    clearDiskDetails();
    numDisks = 0;
    shared = dedicated = sysGpu = diskPct = drate = dwrite = -1;
    if (sampleTemp)
        nextThermal = now + 5000;
    if (rawOn) {
        rawPublish(&rawFrame[rawLast], &rawFrame[1 - rawLast], sampleTemp);
        rawLast = 1 - rawLast;
    } else {
        DWORD n = 0, nmem = 0;
        PDH_FMT_COUNTERVALUE_ITEM_W *ids = allValues(0, &n), *ws = allValues(1, &nmem);
        each (i, nativeInventory ? 0 : min(n, nmem)) {
            if (!ids || !ws || ids[i].FmtValue.CStatus > 1 || ws[i].FmtValue.CStatus > 1 ||
                wcscmp(ids[i].szName, ws[i].szName))
                continue;
            int j = findProc((DWORD)ids[i].FmtValue.doubleValue);
            if (j >= 0) {
                if (highlights && load_jump(pr[j].mem, ws[i].FmtValue.doubleValue, 67108864.))
                    pr[j].burstUntil = now + 2000;
                pr[j].mem = ws[i].FmtValue.doubleValue;
                pr[j].priv = true;
            }
        }
        free(ws);
        free(ids);

        if (sampleTemp && thermalQ && api_PdhCollectQueryData(thermalQ))
            sampleTemp = false;
        for (int k = 2; k <= (sampleTemp ? 10 : 9); k++) {
            if (k == 6) {
                PDH_FMT_COUNTERVALUE v;
                if (pd[k] && !api_PdhGetFormattedCounterValue(pd[k], PDH_FMT_DOUBLE, NULL, &v) &&
                    v.CStatus <= 1)
                    frequency = v.doubleValue;
                continue;
            }
            PDH_FMT_COUNTERVALUE_ITEM_W *a = allValues(k, &n);
            each (i, n) {
                if (a[i].FmtValue.CStatus > 1)
                    continue;

                sensorValue(k, a[i].szName, a[i].FmtValue.doubleValue);
            }
            free(a);
        }
    }
    finish_gpu(SAMPLES, now);
    each (i, ALL_DISKS)
        if (drives[i].name[0])
            numDisks++;
    pdReady = true;
}
static void observeBattery(const W *path) {
    HANDLE h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    ULONG tag = 0, wait = 0;
    DWORD got;
    if (DeviceIoControl(h, IOCTL_BATTERY_QUERY_TAG, &wait, sizeof(wait), &tag, sizeof(tag), &got,
                        NULL) &&
        tag) {
        BATTERY_QUERY_INFORMATION b = {0};
        b.BatteryTag = tag;
        b.InformationLevel = BatteryInformation;
        BATTERY_INFORMATION data = {0};
        BATTERY_WAIT_STATUS req = {0};
        req.BatteryTag = tag;
        BATTERY_STATUS st = {0};
        if (DeviceIoControl(h, IOCTL_BATTERY_QUERY_INFORMATION, &b, sizeof(b), &data, sizeof(data),
                            &got, NULL) &&
            DeviceIoControl(h, IOCTL_BATTERY_QUERY_STATUS, &req, sizeof(req), &st, sizeof(st), &got,
                            NULL) &&
            data.FullChargedCapacity > 0 && data.FullChargedCapacity != BATTERY_UNKNOWN_CAPACITY &&
            st.Capacity != BATTERY_UNKNOWN_CAPACITY) {
            packs[nb] = (Pack){data, st};
            fmt(batteryText[nb], L"Battery %d    %.0f%%    %lu / %lu %ls    %ls", nb + 1,
                100. * st.Capacity / data.FullChargedCapacity, st.Capacity, data.FullChargedCapacity,
                (data.Capabilities & BATTERY_CAPACITY_RELATIVE) ? L"units" : L"mWh",
                (st.PowerState & BATTERY_CHARGING)      ? L"Charging"
                : (st.PowerState & BATTERY_DISCHARGING) ? L"Discharging"
                                                        : L"Idle");
            nb++;
        }
    }
    CloseHandle(h);
}
static void setupBatteries(GUID *battery) {
    if (!setupApi())
        return;
    HDEVINFO dev = api_SetupDiGetClassDevsW(battery, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    MEMSTEP("batteries / SetupDiGetClassDevsW");
    if (dev == INVALID_HANDLE_VALUE)
        return;
    SP_DEVICE_INTERFACE_DATA d = {sizeof(d)};
    for (DWORD i = 0; nb < N(batteryText) && api_SetupDiEnumDeviceInterfaces(dev, NULL, battery, i, &d); i++) {
        DWORD len = 0;
        api_SetupDiGetDeviceInterfaceDetailW(dev, &d, NULL, 0, &len, NULL);
        if (len < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W))
            continue;
        SP_DEVICE_INTERFACE_DETAIL_DATA_W *p = malloc(len);
        if (!p)
            break;
        p->cbSize = sizeof(*p);
        if (api_SetupDiGetDeviceInterfaceDetailW(dev, &d, p, len, NULL, NULL))
            observeBattery(p->DevicePath);
        free(p);
    }
    api_SetupDiDestroyDeviceInfoList(dev);
}
// Configuration Manager returns a MULTI_SZ in UTF-16 units. Most laptops fit
// in the stack buffer. Retry the size query if a pack arrives mid-enumeration.
static bool presentBatteries(GUID *battery) {
    if (!configManager())
        return false;
    W local[512];
    ULONG size = N(local);
    each (attempt, 3) {
        W *list = size <= N(local) ? local : malloc(size * sizeof(W));
        if (!list)
            return false;
        list[0] = list[size - 1] = 0;
        CONFIGRET status = api_CM_Get_Device_Interface_ListW(battery, NULL, list, size,
                                                            CM_GET_DEVICE_INTERFACE_LIST_PRESENT);
        if (status == CR_SUCCESS) {
            list[size - 1] = 0;
            for (const W *p = list; p < list + size && *p && nb < N(packs); p += wcslen(p) + 1)
                observeBattery(p);
        }
        if (list != local)
            free(list);
        if (status != CR_BUFFER_SMALL)
            return status == CR_SUCCESS;
        if (api_CM_Get_Device_Interface_List_SizeW(&size, battery, NULL, CM_GET_DEVICE_INTERFACE_LIST_PRESENT)
                != CR_SUCCESS || !size || size > 1024 * 1024)
            break;
    }
    return false;
}
static void batteries(void) {
    nb = 0;
    memset(&power, 255, sizeof(power));
    GetSystemPowerStatus(&power);
    GUID battery = {0x72631e54, 0x78a4, 0x11d0, {0xbc, 0xf7, 0, 0xaa, 0, 0xb7, 0xb3, 0x2a}};
    if (!presentBatteries(&battery))
        setupBatteries(&battery);
    MEMSTEP("batteries / device queries");
}
static void initSources(void) {
    pr = tableMemory(MAXR * sizeof(*pr));
    usage = tableMemory(MAXR * sizeof(*usage));
    rows = tableMemory(MAXR * sizeof(*rows));
    processNames = tableMemory(MAXR * sizeof(LongName));
    historyNames = tableMemory(MAXR * sizeof(LongName));
    capacity = 4096;
    arena = calloc(capacity, sizeof(W));
    MEMSTEP("initSources / arena");
    if (!pr || !usage || !rows || !arena || !processNames || !historyNames)
        ExitProcess(8);
    clearDiskDetails();
    GetNativeSystemInfo(&sys);
    coreLayout();
    identifyThermals();
    MEMSTEP("coreLayout");
    GetWindowsDirectoryW(systemDir, N(systemDir));
    lstrcatW(systemDir, L"\\");
    DWORD sz = sizeof(cpuName);
    RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                 L"ProcessorNameString", RRF_RT_REG_SZ, NULL, cpuName, &sz);
    sz = sizeof(osBuild);
    RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                 L"CurrentBuildNumber", RRF_RT_REG_SZ, NULL, osBuild, &sz);
    DISPLAY_DEVICEW dd = {sizeof(dd)};
    MEMSTEP("CPU and OS registry");
    if (EnumDisplayDevicesW(NULL, 0, &dd, 0))
        copy(display, dd.DeviceString);
    MEMSTEP("EnumDisplayDevicesW");
    each (i, 256)
        cores[i] = -1;
    memset(&power, 255, sizeof(power));
    discover();
    measure();
    MEMSTEP("measure");
}
