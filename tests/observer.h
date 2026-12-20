// SPDX-License-Identifier: GPL-3.0-only
// Test-only observer. Only messages to the process spawned below are allowed.
#define UNICODE
#include <windows.h>
#include <stdio.h>
#include <psapi.h>
#include <stdlib.h>
#include <string.h>
static DWORD pid;
static HWND window;
static BOOL CALLBACK scan(HWND h, LPARAM unused) {
    (void)unused;
    DWORD owner = 0;
    GetWindowThreadProcessId(h, &owner);
    if (owner != pid)
        return TRUE;
    WCHAR s[100];
    GetClassNameW(h, s, 100);
    if (!lstrcmpW(s, L"TaskmgrPPWindow")) {
        window = h;
        return FALSE;
    }
    return TRUE;
}

static int sendWindow(UINT msg, WPARAM key) {
    DWORD id = 0;
    GetWindowThreadProcessId(window, &id);
    if (id != pid)
        return 0;
    DWORD_PTR result;
    return SendMessageTimeoutW(window, msg, key, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 3000, &result) != 0;
}
static int press(WPARAM key) {
    return sendWindow(WM_KEYDOWN, key) && sendWindow(WM_KEYUP, key);
}
static double cpu(HANDLE h) {
    FILETIME c, e, k, u;
    if (!GetProcessTimes(h, &c, &e, &k, &u))
        return -1.;
    return (k.dwHighDateTime * 4294967296. + k.dwLowDateTime + u.dwHighDateTime * 4294967296. +
            u.dwLowDateTime) /
           10000.;
}
static double privateWS(HANDLE h) {
    DWORD size = 1024 * 1024;
    PSAPI_WORKING_SET_INFORMATION *ws = malloc(size);
    if (!ws || !QueryWorkingSet(h, ws, size)) {
        free(ws);
        return -1;
    }
    ULONG n = 0;
    for (SIZE_T i = 0; i < ws->NumberOfEntries; i++)
        if (!ws->WorkingSetInfo[i].Shared)
            n++;
    free(ws);
    SYSTEM_INFO sys;
    GetSystemInfo(&sys);
    return (double)n * sys.dwPageSize / 1048576.;
}
