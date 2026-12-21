// SPDX-License-Identifier: GPL-3.0-only
// Loaded on demand by the UI thread. Resolve only fixed system libraries.
// Keep one reference per module for the lifetime of the process. A missing
// export leaves the entire adapter unavailable, never partially callable.
#define SYSTEM_PROC(proc) static __typeof__(&proc) api_##proc
#define RESOLVE_PROC(proc) (api_##proc = (__typeof__(&proc))GetProcAddress(lib, #proc))

SYSTEM_PROC(PdhOpenQueryW);
SYSTEM_PROC(PdhAddEnglishCounterW);
SYSTEM_PROC(PdhCollectQueryData);
SYSTEM_PROC(PdhGetFormattedCounterArrayW);
SYSTEM_PROC(PdhGetFormattedCounterValue);
SYSTEM_PROC(PdhCloseQuery);
static bool performanceCounters(void) {
    static HMODULE loaded;
    if (loaded)
        return true;
    HMODULE lib = LoadLibraryExW(L"pdh.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!lib)
        return false;
    if (!RESOLVE_PROC(PdhOpenQueryW) ||
        !RESOLVE_PROC(PdhAddEnglishCounterW) ||
        !RESOLVE_PROC(PdhCollectQueryData) ||
        !RESOLVE_PROC(PdhGetFormattedCounterArrayW) ||
        !RESOLVE_PROC(PdhGetFormattedCounterValue) ||
        !RESOLVE_PROC(PdhCloseQuery)) {
        FreeLibrary(lib);
        return false;
    }
    loaded = lib;
    return true;
}

SYSTEM_PROC(ShellExecuteW);
SYSTEM_PROC(SHGetFolderPathW);
static bool shellApi(void) {
    static HMODULE loaded;
    if (loaded)
        return true;
    HMODULE lib = LoadLibraryExW(L"shell32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!lib)
        return false;
    if (!RESOLVE_PROC(ShellExecuteW) ||
        !RESOLVE_PROC(SHGetFolderPathW)) {
        FreeLibrary(lib);
        return false;
    }
    loaded = lib;
    return true;
}

SYSTEM_PROC(WTSEnumerateSessionsW);
SYSTEM_PROC(WTSQuerySessionInformationW);
SYSTEM_PROC(WTSFreeMemory);
static bool sessionsApi(void) {
    static HMODULE loaded;
    if (loaded)
        return true;
    HMODULE lib = LoadLibraryExW(L"wtsapi32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!lib)
        return false;
    if (!RESOLVE_PROC(WTSEnumerateSessionsW) ||
        !RESOLVE_PROC(WTSQuerySessionInformationW) ||
        !RESOLVE_PROC(WTSFreeMemory)) {
        FreeLibrary(lib);
        return false;
    }
    loaded = lib;
    return true;
}

SYSTEM_PROC(EvtQuery);
SYSTEM_PROC(EvtSeek);
SYSTEM_PROC(EvtCreateRenderContext);
SYSTEM_PROC(EvtNext);
SYSTEM_PROC(EvtRender);
SYSTEM_PROC(EvtClose);
static bool eventApi(void) {
    static HMODULE loaded;
    if (loaded)
        return true;
    HMODULE lib = LoadLibraryExW(L"wevtapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!lib)
        return false;
    if (!RESOLVE_PROC(EvtQuery) ||
        !RESOLVE_PROC(EvtSeek) ||
        !RESOLVE_PROC(EvtCreateRenderContext) ||
        !RESOLVE_PROC(EvtNext) ||
        !RESOLVE_PROC(EvtRender) ||
        !RESOLVE_PROC(EvtClose)) {
        FreeLibrary(lib);
        return false;
    }
    loaded = lib;
    return true;
}

SYSTEM_PROC(SetupDiGetClassDevsW);
SYSTEM_PROC(SetupDiEnumDeviceInterfaces);
SYSTEM_PROC(SetupDiGetDeviceInterfaceDetailW);
SYSTEM_PROC(SetupDiDestroyDeviceInfoList);
static bool setupApi(void) {
    static HMODULE loaded;
    if (loaded)
        return true;
    HMODULE lib = LoadLibraryExW(L"setupapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!lib)
        return false;
    if (!RESOLVE_PROC(SetupDiGetClassDevsW) ||
        !RESOLVE_PROC(SetupDiEnumDeviceInterfaces) ||
        !RESOLVE_PROC(SetupDiGetDeviceInterfaceDetailW) ||
        !RESOLVE_PROC(SetupDiDestroyDeviceInfoList)) {
        FreeLibrary(lib);
        return false;
    }
    loaded = lib;
    return true;
}

SYSTEM_PROC(CM_Get_Device_Interface_List_SizeW);
SYSTEM_PROC(CM_Get_Device_Interface_ListW);
static bool configManager(void) {
    static HMODULE loaded;
    if (loaded)
        return true;
    HMODULE lib = LoadLibraryExW(L"cfgmgr32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!lib)
        return false;
    if (!RESOLVE_PROC(CM_Get_Device_Interface_List_SizeW) || !RESOLVE_PROC(CM_Get_Device_Interface_ListW)) {
        FreeLibrary(lib);
        return false;
    }
    loaded = lib;
    return true;
}
#undef SYSTEM_PROC
#undef RESOLVE_PROC
