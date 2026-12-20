// SPDX-License-Identifier: GPL-3.0-only
// One-time or infrequent, read-only device queries. No WMI or helper processes.
static struct {
    unsigned slots, used, speed, type, form, clock, maximum;
    U installed;
    bool unknown;
} firmware;
static WORD hwWord(const BYTE *p) {
    WORD w;
    memcpy(&w, p, 2);
    return w;
}
static unsigned hwSpeed(const BYTE *p, int len, int at, int ext) {
    if (len < at + 2)
        return 0;
    WORD v = hwWord(p + at);
    if (v != 0xffff)
        return v;
    DWORD d = 0;
    if (len >= ext + 4)
        memcpy(&d, p + ext, 4);
    return d & 0x7fffffff;
}
static void readFirmware(void) {
    memset(&firmware, 0, sizeof(firmware));
    ULONGLONG kb;
    if (GetPhysicallyInstalledSystemMemory(&kb))
        firmware.installed = kb * 1024;
    DWORD sig = 0x52534d42; // RSMB
    UINT n = GetSystemFirmwareTable(sig, 0, NULL, 0);
    if (n < 8 || n > 4 * 1024 * 1024)
        return;
    BYTE *buf = malloc(n);
    if (!buf)
        return;
    if (GetSystemFirmwareTable(sig, 0, buf, n) == n) {
        DWORD bytes;
        memcpy(&bytes, buf + 4, 4);
        WORD arrays[32];
        int count = 0;
        // First locate system memory arrays, then ignore video and flash devices.
        if (bytes <= n - 8)
            each (pass, 2) {
                const BYTE *p = buf + 8, *end = p + bytes;
                while (end - p >= 4 && p[0] != 127) {
                    int len = p[1];
                    if (len < 4 || len > end - p) {
                        firmware.unknown = true;
                        break;
                    }
                    if (!pass && p[0] == 16 && len >= 6 && p[5] == 3 && count < N(arrays))
                        arrays[count++] = hwWord(p + 2);
                    if (!pass && p[0] == 4 && len >= 25 && (p[24] & 0x40)) {
                        WORD m = hwWord(p + 20), c = hwWord(p + 22);
                        if (m != 0xffff)
                            firmware.maximum = m;
                        if (c != 0xffff)
                            firmware.clock = c;
                    }
                    if (pass && p[0] == 17 && len >= 19) {
                        bool system = false;
                        each (i, count)
                            if (arrays[i] == hwWord(p + 4))
                                system = true;
                        if (system) {
                            firmware.slots++;
                            WORD size = hwWord(p + 12);
                            if (size == 0xffff)
                                firmware.unknown = true;
                            else if (size) {
                                unsigned speed = hwSpeed(p, len, 32, 88);
                                if (!firmware.used) {
                                    firmware.speed = speed;
                                    firmware.type = p[18];
                                    firmware.form = p[14];
                                } else {
                                    if (firmware.speed != speed)
                                        firmware.speed = 0;
                                    if (firmware.type != p[18])
                                        firmware.type = 0;
                                    if (firmware.form != p[14])
                                        firmware.form = 0;
                                }
                                firmware.used++;
                            }
                        }
                    }
                    p += len;
                    while (end - p >= 2 && (p[0] || p[1]))
                        p++;
                    if (end - p < 2) {
                        firmware.unknown = true;
                        break;
                    }
                    p += 2;
                }
            }
    }
    free(buf);
}
static void regText(W *dst, int n, const W *path, const W *key) {
    DWORD cb = n * sizeof(W);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, path, key, RRF_RT_REG_SZ, NULL, dst, &cb) != ERROR_SUCCESS ||
        !*dst)
        lstrcpynW(dst, NA, n);
}
#define HWREG(dst, path, key) regText(dst, N(dst), path, key)
static struct {
    W name[128], version[48], date[32], mode[48];
    U local, shared;
    bool valid;
} gpuInfo;
// The bundled MinGW kit lacks these D3DKMT types. Resolve the Windows
// exports dynamically and close the adapter on every successful open.
typedef struct {
    W name[32];
    UINT handle;
    LUID luid;
    UINT source;
} DisplayOpen;
typedef struct {
    UINT handle, type;
    void *data;
    UINT size;
} DisplayQuery;
typedef struct {
    UINT index;
    U clock, maxClock, maxClockOC, memoryBandwidth, pcieBandwidth;
    ULONG reservedFan, power, temperature;
    BYTE state;
} AdapterPerf;
_Static_assert(sizeof(AdapterPerf) == 64 && offsetof(AdapterPerf, temperature) == 56, "WDDM x64 layout");
static bool displayQuery(const W *name, UINT type, void *out, UINT size) {
    HMODULE m = GetModuleHandleW(L"gdi32.dll");
    if (!m)
        return false;
    LONG(WINAPI * openAdapter)(DisplayOpen *) =
        (void *)GetProcAddress(m, "D3DKMTOpenAdapterFromGdiDisplayName");
    LONG(WINAPI * query)(DisplayQuery *) = (void *)GetProcAddress(m, "D3DKMTQueryAdapterInfo");
    LONG(WINAPI * closeAdapter)(UINT *) = (void *)GetProcAddress(m, "D3DKMTCloseAdapter");
    DisplayOpen open = {0};
    copy(open.name, name);
    if (!openAdapter || !query || !closeAdapter || openAdapter(&open))
        return false;
    DisplayQuery request = {open.handle, type, out, size};
    bool ok = query(&request) == 0;
    closeAdapter(&open.handle);
    return ok;
}
static bool primaryDisplay(DISPLAY_DEVICEW *d) {
    for (DWORD i = 0; EnumDisplayDevicesW(NULL, i, d, 0); i++)
        if (d->StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE)
            return true;
    return false;
}
static bool validGpuReading(UINT version, bool success, ULONG tenths) {
    return version >= 2400 && success && tenths > 0 && tenths <= 1500;
}
static U nextGpuTemp;
static const W *gpuTemperature(void) {
    // Only requested on the GPU, Thermal or System info screens. No persistent
    // handle, extra thread, elevated privileges or third-party driver.
    static W value[24] = NA;
    if (now < nextGpuTemp)
        return value;
    nextGpuTemp = now + 60000;
    copy(value, NA);
    DISPLAY_DEVICEW d = {sizeof(d)};
    UINT version = 0;
    if (!primaryDisplay(&d) || !displayQuery(d.DeviceName, 13, &version, sizeof(version)) || version < 2400)
        return value; // KMTQAITYPE_DRIVERVERSION
    AdapterPerf p = {0};
    bool ok = displayQuery(d.DeviceName, 62, &p, sizeof(p)); // KMTQAITYPE_ADAPTERPERFDATA
    if (validGpuReading(version, ok, p.temperature)) {
        fmt(value, L"%.1f °C", p.temperature / 10.);
        nextGpuTemp = now + 2000;
    } else if (ok) {
        nextGpuTemp = now + 10000;
    }
    return value;
}
static void readGraphics(void) {
    memset(&gpuInfo, 0, sizeof(gpuInfo));
    DISPLAY_DEVICEW d = {sizeof(d)};
    copy(gpuInfo.name, display);
    if (primaryDisplay(&d)) {
        copy(gpuInfo.name, d.DeviceString);
        static const W prefix[] = L"\\Registry\\Machine\\";
        if (!_wcsnicmp(d.DeviceKey, prefix, N(prefix) - 1)) {
            HWREG(gpuInfo.version, d.DeviceKey + N(prefix) - 1, L"DriverVersion");
            HWREG(gpuInfo.date, d.DeviceKey + N(prefix) - 1, L"DriverDate");
        }
        DEVMODEW mode = {0};
        mode.dmSize = sizeof(mode);
        if (EnumDisplaySettingsW(d.DeviceName, ENUM_CURRENT_SETTINGS, &mode))
            fmt(gpuInfo.mode, L"%lu x %lu  /  %lu Hz", mode.dmPelsWidth, mode.dmPelsHeight,
                mode.dmDisplayFrequency);
        struct {
            U video, system, shared;
        } s = {0};
        if (displayQuery(d.DeviceName, 3, &s, sizeof(s))) {
            gpuInfo.valid = true;
            gpuInfo.local = s.video + s.system;
            gpuInfo.shared = s.shared;
        }
    }
}
typedef struct {
    W model[100], volumes[36];
    const W *bus, *media, *seek, *trim;
    U capacity, free, total;
    bool system;
} DriveInfo;
static DriveInfo driveInfo[ALL_DISKS];
static const W *busName(STORAGE_BUS_TYPE t) {
    switch (t) {
    case BusTypeNvme:
        return L"NVMe";
    case BusTypeUsb:
        return L"USB";
    case BusTypeSata:
        return L"SATA";
    case BusTypeAta:
        return L"ATA";
    case BusTypeSd:
        return L"SD";
    case BusTypeScsi:
        return L"SCSI";
    case BusTypeSas:
        return L"SAS";
    case BusTypeRAID:
        return L"RAID";
    case BusTypeVirtual:
    case BusTypeFileBackedVirtual:
        return L"Virtual";
    default:
        return NA;
    }
}
static void readDrives(void) {
    memset(driveInfo, 0, sizeof(driveInfo));
    // Physical disk index comes from the performance instance, never a drive letter.
    each (i, ALL_DISKS) {
        if (!drives[i].name[0])
            continue;
        DriveInfo *d = &driveInfo[i];
        W path[80];
        fmt(path, L"\\\\.\\PhysicalDrive%d", i);
        HANDLE h = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        DWORD got = 0;
        STORAGE_PROPERTY_QUERY req = {StorageDeviceProperty, PropertyStandardQuery};
        _Alignas(8) BYTE data[2048] = {0};
        STORAGE_DEVICE_DESCRIPTOR *desc = (void *)data;
        STORAGE_BUS_TYPE bus = BusTypeUnknown;
        if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &req, sizeof(req), data, sizeof(data), &got,
                            NULL) &&
            got >= sizeof(*desc)) {
            bus = desc->BusType;
            d->bus = busName(bus);
            DWORD p = desc->ProductIdOffset;
            if (p && p < got && memchr(data + p, 0, got - p)) {
                MultiByteToWideChar(CP_ACP, 0, (char *)data + p, -1, d->model, N(d->model) - 1);
                int n = (int)wcslen(d->model);
                while (n && d->model[n - 1] == ' ')
                    d->model[--n] = 0;
            }
        }
        DEVICE_SEEK_PENALTY_DESCRIPTOR seek = {0};
        req.PropertyId = StorageDeviceSeekPenaltyProperty;
        if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &req, sizeof(req), &seek, sizeof(seek), &got,
                            NULL) &&
            got >= sizeof(seek))
            d->seek = seek.IncursSeekPenalty ? L"Yes" : L"No";
        DEVICE_TRIM_DESCRIPTOR trim = {0};
        req.PropertyId = StorageDeviceTrimProperty;
        if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &req, sizeof(req), &trim, sizeof(trim), &got,
                            NULL) &&
            got >= sizeof(trim))
            d->trim = trim.TrimEnabled ? L"Yes" : L"No";
        // Restrict the estimate to direct drives and require corroborating evidence for SSDs.
        if (d->seek && (bus == BusTypeSata || bus == BusTypeAta || bus == BusTypeNvme)) {
            if (!seek.IncursSeekPenalty && (bus == BusTypeNvme || (d->trim && trim.TrimEnabled)))
                d->media = L"SSD";
            else if (seek.IncursSeekPenalty && bus != BusTypeNvme)
                d->media = L"HDD";
        }
        if (DeviceIoControl(h, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, NULL, 0, data, sizeof(data), &got, NULL) &&
            got >= offsetof(DISK_GEOMETRY_EX, Data))
            d->capacity = ((DISK_GEOMETRY_EX *)data)->DiskSize.QuadPart;
        CloseHandle(h);
    }
    DWORD mask = GetLogicalDrives();
    each (i, 26)
        if (mask & (1u << i)) {
            W root[] = L"A:\\", dev[] = L"\\\\.\\A:";
            root[0] = dev[4] = (W)('A' + i);
            if (GetDriveTypeW(root) != DRIVE_FIXED)
                continue;
            HANDLE h =
                CreateFileW(dev, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            if (h == INVALID_HANDLE_VALUE)
                continue;
            STORAGE_DEVICE_NUMBER n;
            DWORD got = 0;
            bool ok =
                DeviceIoControl(h, IOCTL_STORAGE_GET_DEVICE_NUMBER, NULL, 0, &n, sizeof(n), &got, NULL);
            CloseHandle(h);
            if (!ok || got < sizeof(n) || n.DeviceType != FILE_DEVICE_DISK || n.DeviceNumber >= ALL_DISKS)
                continue;
            DriveInfo *d = &driveInfo[n.DeviceNumber];
            size_t pos = wcslen(d->volumes);
            if (pos + 4 < N(d->volumes))
                swprintf(d->volumes + pos, N(d->volumes) - pos, L"%lc: ", root[0]);
            if (towupper(systemDir[0]) == root[0])
                d->system = true;
            ULARGE_INTEGER total, freeBytes;
            if (GetDiskFreeSpaceExW(root, NULL, &total, &freeBytes)) {
                d->total += total.QuadPart;
                d->free += freeBytes.QuadPart;
            }
        }
}
static struct {
    NET_LUID luid;
    W ip4[20], ip6[52];
} localIP[16];
static void readIP(void) {
    memset(localIP, 0, sizeof(localIP));
    MIB_UNICASTIPADDRESS_TABLE *t = NULL;
    if (GetUnicastIpAddressTable(AF_UNSPEC, &t) != NO_ERROR || !t)
        return;
    each (j, na) {
        localIP[j].luid = netDetail[j].luid;
        each (i, t->NumEntries) {
            MIB_UNICASTIPADDRESS_ROW *a = t->Table + i;
            if (a->InterfaceLuid.Value != localIP[j].luid.Value || a->DadState != IpDadStatePreferred ||
                a->SkipAsSource)
                continue;
            if (a->Address.si_family == AF_INET && !*localIP[j].ip4)
                InetNtopW(AF_INET, &a->Address.Ipv4.sin_addr, localIP[j].ip4, N(localIP[j].ip4));
            if (a->Address.si_family == AF_INET6 && !*localIP[j].ip6)
                InetNtopW(AF_INET6, &a->Address.Ipv6.sin6_addr, localIP[j].ip6, N(localIP[j].ip6));
        }
    }
    FreeMibTable(t);
}
static W osName[96], osRelease[32], deviceModel[96], bios[64], manufacturer[96];
static DWORD revision;
static void readSystem(void) {
    const W *os = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    const W *hw = L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    HWREG(osName, os, L"ProductName");
    HWREG(osRelease, os, L"DisplayVersion");
    if (_wtoi(osBuild) >= 22000 && !wcsncmp(osName, L"Windows 10", 10))
        osName[9] = L'1';
    HWREG(deviceModel, hw, L"SystemProductName");
    HWREG(manufacturer, hw, L"SystemManufacturer");
    HWREG(bios, hw, L"BIOSVersion");
    DWORD len = sizeof(revision);
    revision = 0;
    RegGetValueW(HKEY_LOCAL_MACHINE, os, L"UBR", RRF_RT_REG_DWORD, NULL, &revision, &len);
}
static U nextInfo[8];
static DWORD lastDiskMask;
static void deviceInfo(void) {
    DWORD mask = 0;
    if (detail == 3) {
        each (i, ALL_DISKS)
            if (drives[i].name[0])
                mask |= 1u << i;
        if (mask != lastDiskMask) {
            lastDiskMask = mask;
            nextInfo[3] = 0;
        }
    }
    if (now < nextInfo[detail])
        return;
    nextInfo[detail] = now + (detail == 4 ? 5000 : detail == 3 ? 15000 : 60000);
    if (detail == 0 || detail == 1)
        readFirmware();
    if (detail == 2)
        readGraphics();
    if (detail == 3)
        readDrives();
    if (detail == 4)
        readIP();
    if (detail == 7)
        readSystem();
}
