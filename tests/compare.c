// SPDX-License-Identifier: GPL-3.0-only
// Compare only instances spawned by this test. No escalation, registry edits or force termination.
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#define UNICODE
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static DWORD owner;
static HWND mainWindow;
static int visible;
static BOOL CALLBACK findWindow(HWND h, LPARAM data) {
    DWORD id = 0;
    GetWindowThreadProcessId(h, &id);
    if (id != owner || GetWindow(h, GW_OWNER) != NULL ||
        (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW))
        return TRUE;
    RECT r;
    GetWindowRect(h, &r);
    if (r.right - r.left < 100 || r.bottom - r.top < 60)
        return TRUE;
    if (!mainWindow || IsWindowVisible(h)) {
        mainWindow = h;
        visible = IsWindowVisible(h);
    }
    return TRUE;
}
static BOOL alreadyRunning(void) {
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (h == INVALID_HANDLE_VALUE)
        return TRUE;
    PROCESSENTRY32W e = {sizeof(e)};
    int found = !Process32FirstW(h, &e);
    if (!found)
        do {
            if (!_wcsicmp(e.szExeFile, L"Taskmgr.exe")) {
                found = TRUE;
                break;
            }
        } while (Process32NextW(h, &e));
    CloseHandle(h);
    return found;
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
static int sample(int native) {
    WCHAR path[MAX_PATH];
    if (native) {
        if (alreadyRunning()) {
            puts("Taskmgr already running or not verifiable. Skipping.");
            return 3;
        }
        GetSystemDirectoryW(path, MAX_PATH);
        lstrcatW(path, L"\\Taskmgr.exe");
    } else
        GetFullPathNameW(L".\\Taskmgr++.exe", MAX_PATH, path, NULL);
    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {0};
    if (!CreateProcessW(path, NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        printf("Cannot start %ls (%lu)\n", native ? L"Taskmgr" : L"Taskmgr++", GetLastError());
        return 2;
    }
    owner = pi.dwProcessId;
    mainWindow = NULL;
    int rc = 1;
    WaitForInputIdle(pi.hProcess, 5000);
    if (WaitForSingleObject(pi.hProcess, 5500) == WAIT_TIMEOUT) {
        EnumWindows(findWindow, 0);
        printf("target=%s pid=%lu window=%d visible=%d\n", native ? "Windows" : "PP", owner,
               mainWindow != NULL, visible);
        fflush(stdout);
        SYSTEM_INFO sys;
        GetSystemInfo(&sys);
        for (int i = 0; i < 3; i++) {
            ULONGLONG start = GetTickCount64();
            double first = cpu(pi.hProcess);
            if (WaitForSingleObject(pi.hProcess, 10000) != WAIT_TIMEOUT)
                break;
            double delta = cpu(pi.hProcess) - first, ms = GetTickCount64() - start;
            PROCESS_MEMORY_COUNTERS mem = {sizeof(mem)};
            GetProcessMemoryInfo(pi.hProcess, &mem, sizeof(mem));
            printf("target=%s trial=%d cpu=%.3f privateWS=%.2f totalWS=%.2f\n", native ? "Windows" : "PP",
                   i + 1, 100. * delta / (ms * sys.dwNumberOfProcessors), privateWS(pi.hProcess),
                   mem.WorkingSetSize / 1048576.);
            fflush(stdout);
        }
        DWORD pid = 0;
        if (mainWindow)
            GetWindowThreadProcessId(mainWindow, &pid);
        if (pid == owner && WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT)
            PostMessageW(mainWindow, WM_CLOSE, 0, 0);
        rc = WaitForSingleObject(pi.hProcess, 4000) == WAIT_OBJECT_0 ? 0 : 4;
    } else
        puts("Test instance exited before measurement.");
    printf("closed=%d\n", rc != 4);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return rc;
}
int main(int argc, char **argv) {
    int res = sample(0);
    if (res)
        return res;
    if (argc == 2 && !strcmp(argv[1], "--local"))
        return 0;
    return sample(1);
}
