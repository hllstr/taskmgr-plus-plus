// SPDX-License-Identifier: GPL-3.0-only
// Optional shortcut for the Windows 10 19044 registration layout seen in QA.
// This layout is NOT a documented ABI. Reject unknown installations and use
// the full English dictionary instead. Never persist installation-specific IDs.
#define PERF_ROOT L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Perflib"
#define GPU_PROVIDER PERF_ROOT L"\\_V2Providers\\{5c3b2414-fd1d-44fb-8b00-e3194209dd1a}\\"
#define CPU_PROVIDER PERF_ROOT L"\\_V2Providers\\{383487a6-3676-4870-a4e7-d45b30c35629}\\"

static bool idDword(HKEY key, const W *sub, const W *name, DWORD *value) {
    DWORD n = sizeof(*value);
    return !RegGetValueW(key, sub, name, RRF_RT_REG_DWORD, NULL, value, &n) && n == sizeof(*value);
}

static void rawId(int field, DWORD index) {
    rawKey[field].id[0] = index;
    rawKey[field].count = 1;
}

static bool registeredSet(int set, const W *path, DWORD expected) {
    // Entries in rawFirst order, with PhysicalDisk handled separately.
    static const struct {
        DWORD slot, id, name, help;
    } field[R_FIELDS] = {[R_LOAD] = {1, 2, 10004, 20004},      [R_SHARED] = {2, 3, 10034, 20034},
                         [R_DEDICATED] = {1, 2, 10028, 20028}, [R_IDLE] = {0, 0, 5, 7},
                         [R_MHZ] = {17, 17, 73, 75},           [R_KELVIN] = {0, 0, 507, 505}};
    HKEY key;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &key))
        return false;
    DWORD first, last, n, records[35][14], size = sizeof(records), len;
    W name[64];
    len = sizeof(name);
    bool ok = !RegGetValueW(key, NULL, L"NeutralName", RRF_RT_REG_SZ, NULL, name, &len) &&
              len == (wcslen(rawLabel[set]) + 1) * sizeof(W) && !_wcsicmp(name, rawLabel[set]) &&
              idDword(key, NULL, L"First Counter", &first) && first > 1847 && !(first & 1) &&
              idDword(key, NULL, L"Last Counter", &last) && last > first && last - first == 2 * expected &&
              idDword(key, NULL, L"CounterCount", &n) && n == expected && n <= N(records) &&
              !RegGetValueW(key, NULL, L"CounterBlock", RRF_RT_REG_BINARY, NULL, records, &size) &&
              size == n * sizeof(records[0]);
    RegCloseKey(key);
    if (!ok)
        return false;
    rawId(set, first);
    for (int k = rawFirst[set]; k < rawFirst[set + 1]; k++) {
        DWORD slot = field[k].slot;
        if (slot >= n)
            return false;
        const DWORD *r = records[slot];
        if (r[0] != field[k].id || r[1] != rawType[k - R_FAMILY] || r[6] != field[k].name ||
            r[7] != field[k].help)
            return false;
        rawId(k, first + 2 * (slot + 1));
    }
    return true;
}

static bool rawLocalIds(void) {
    DWORD base;
    if (wcscmp(osBuild, L"19044") || !idDword(HKEY_LOCAL_MACHINE, PERF_ROOT, L"Base Index", &base) ||
        base != 1847)
        return false;
    memset(rawKey, 0, sizeof(rawKey));
    // PhysicalDisk is a V1 base object on this build. rawDecode verifies the
    // object, both idle precision fields and both bulk counters in live data.
    rawId(R_DISK, 234);
    rawId(R_QUIET, 1482);
    rawId(R_BASE, 1482);
    rawId(R_READ, 220);
    rawId(R_WRITE, 222);
    return registeredSet(R_GPU, GPU_PROVIDER L"{978c167d-4764-4d9c-9824-14747351dc81}", 2) &&
           registeredSet(R_VRAM, GPU_PROVIDER L"{be2139c7-ab81-424d-b107-d87f7c9322ac}", 3) &&
           registeredSet(R_CPU, CPU_PROVIDER L"{b4fc721a-0378-476f-89ba-a5a79f810b36}", 35) &&
           registeredSet(R_TEMP, CPU_PROVIDER L"{52bc5412-dac2-449c-8bc2-96443888fe6b}", 4) &&
           rawBuildQuery();
}
#undef PERF_ROOT
#undef GPU_PROVIDER
#undef CPU_PROVIDER
