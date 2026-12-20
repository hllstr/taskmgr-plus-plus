// SPDX-License-Identifier: GPL-3.0-only
// Release smoke test. Only messages to the process spawned below are allowed.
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
static DWORD gdiBase, handleBase, resourceErrors;
static int sample(HANDLE h, int cycle) {
    DWORD handles = 0;
    PROCESS_MEMORY_COUNTERS_EX mem = {sizeof(mem)};
    if (!GetProcessHandleCount(h, &handles) ||
        !GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS *)&mem, sizeof(mem)))
        return 0;
    DWORD gdi = GetGuiResources(h, GR_GDIOBJECTS);
    if (!gdi)
        return 0;
    if (!gdiBase) {
        gdiBase = gdi;
        handleBase = handles;
    }
    if (gdi > gdiBase + 2 || handles > handleBase + 48)
        resourceErrors++;
    printf("cycles=%d gdi=%lu handles=%lu commitMiB=%.2f totalWS=%.2f privateWS=%.3f\n", cycle, gdi,
           handles, mem.PrivateUsage / 1048576., mem.WorkingSetSize / 1048576., privateWS(h));
    fflush(stdout);
    return 1;
}
int main(int argc, char **argv) {
    // No command execution or process actions, only page navigation in the
    // instance launched below. An optional duration in seconds enables a soak.
    int duration = argc > 1 ? atoi(argv[1]) : 0;
    if (duration < 0 || duration > 86400)
        return 1;
    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {0};
    if (!CreateProcessW(L".\\Taskmgr++.exe", NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        return 2;
    pid = pi.dwProcessId;
    WaitForInputIdle(pi.hProcess, 5000);
    int rc = 3;
    for (int i = 0; i < 80 && !window; i++) {
        EnumWindows(scan, 0);
        if (!window)
            Sleep(30);
    }
    if (!window)
        goto cleanup;
    Sleep(2300);
    if (argc == 2 && !strcmp(argv[1], "--hardware")) {
        if (!press(VK_TAB) || !press(VK_RETURN))
            goto cleanup;
        for (int i = 0; i < 24; i++) {
            Sleep(650);
            printf("detail=%d ", i % 8);
            if (!sample(pi.hProcess, i) || !press(VK_END) || !press(VK_HOME) || !press(VK_RIGHT))
                goto cleanup;
        }
        if (!press(VK_ESCAPE))
            goto cleanup;
        rc = resourceErrors ? 5 : 0;
        goto cleanup;
    }
    if (argc == 2 && !strcmp(argv[1], "--heap")) {
        Sleep(2700);
        printf("Processes ");
        if (!sample(pi.hProcess, 0))
            goto cleanup;
        for (int i = 0; i < 11; i++) {
            if (!press(VK_TAB))
                goto cleanup;
            Sleep(90);
        }
        if (!press('O'))
            goto cleanup;
        Sleep(900);
        printf("Other ");
        if (!sample(pi.hProcess, 1) || !press(VK_ESCAPE) || !press(VK_TAB) || !press(VK_TAB))
            goto cleanup;
        Sleep(1300);
        printf("Return ");
        if (!sample(pi.hProcess, 2))
            goto cleanup;
        rc = resourceErrors ? 5 : 0;
        goto cleanup;
    }
    if (argc == 2 && !strcmp(argv[1], "--other")) {
        for (int i = 0; i < 11; i++)
            if (!press(VK_TAB))
                goto cleanup;
        Sleep(2500);
        printf("Statistics ");
        if (!sample(pi.hProcess, 0) || !press('O'))
            goto cleanup;
        Sleep(1000);
        printf("Other ");
        if (!sample(pi.hProcess, 0))
            goto cleanup;
        for (int j = 1; j <= 60; j++) {
            if (!press(VK_F5))
                goto cleanup;
            Sleep(400);
            if (j % 10 == 0 && !sample(pi.hProcess, j))
                goto cleanup;
        }
        if (!press(VK_ESCAPE))
            goto cleanup;
        Sleep(2500);
        printf("Return ");
        if (!sample(pi.hProcess, 60))
            goto cleanup;
        rc = resourceErrors ? 5 : 0;
        goto cleanup;
    }
    if (argc == 2 && !strcmp(argv[1], "--stats")) {
        SYSTEM_INFO sys;
        GetSystemInfo(&sys);
        // Start in Processes. Open Statistics via normal tab navigation.
        for (int stage = 0; stage < 5; stage++) {
            if (stage == 1) {
                for (int i = 0; i < 11; i++)
                    if (!press(VK_TAB))
                        goto cleanup;
            } else if (stage == 2) {
                if (!press('M'))
                    goto cleanup;
            } else if (stage == 3) {
                if (!press(VK_ESCAPE) || !press(VK_RETURN))
                    goto cleanup;
            } else if (stage == 4 && !press(VK_TAB))
                goto cleanup;
            Sleep(2000);
            const char *labels[] = {"Processes", "Statistics", "Map", "About", "Return"};
            int trials = stage == 1 ? 4 : stage == 0 ? 3 : 1;
            for (int n = 0; n < trials; n++) {
                ULONGLONG start = GetTickCount64();
                double t = cpu(pi.hProcess);
                if (WaitForSingleObject(pi.hProcess, 5000) != WAIT_TIMEOUT)
                    goto cleanup;
                printf("stage=%s cpu=%.3f ", labels[stage],
                       100. * (cpu(pi.hProcess) - t) /
                           ((GetTickCount64() - start) * sys.dwNumberOfProcessors));
                if (!sample(pi.hProcess, n + 1))
                    goto cleanup;
            }
        }
        rc = resourceErrors ? 5 : 0;
        goto cleanup;
    }
    if (argc == 2 && !strcmp(argv[1], "--pages")) {
        for (int j = 0; j < 14; j++) {
            if (j > 0 && !press(VK_TAB))
                goto cleanup;
            Sleep(3200);
            printf("page=%d ", j % 13);
            if (!sample(pi.hProcess, j))
                goto cleanup;
        }
        rc = resourceErrors ? 5 : 0;
        goto cleanup;
    }
    int completed = 0;
    ULONGLONG began = GetTickCount64();
    for (;;) {
        for (int n = 0; n < 13; n++) {
            if (!press(VK_TAB))
                goto cleanup;
            Sleep(14);
        }
        if (!press(VK_F8))
            goto cleanup;
        Sleep(20);
        if (!press(VK_F8))
            goto cleanup;
        for (int i = 0; i < 40; i++) {
            if (!sendWindow(WM_MOUSEWHEEL, MAKEWPARAM(0, i < 20 ? -120 : 120)))
                goto cleanup;
            Sleep(2);
        }
        if (!press(VK_ESCAPE))
            goto cleanup;
        completed++;
        if (completed % 5 == 0 && !sample(pi.hProcess, completed))
            goto cleanup;
        if (!duration && completed == 40)
            break;
        if (duration) {
            ULONGLONG elapsed = GetTickCount64() - began;
            if (elapsed >= 1000ULL * duration)
                break;
            if (WaitForSingleObject(pi.hProcess, 14000) != WAIT_TIMEOUT)
                goto cleanup;
        }
    }
    printf("duration=%.2f s, resource flags=%lu\n", (GetTickCount64() - began) / 1000., resourceErrors);
    rc = resourceErrors ? 5 : 0;
cleanup:
    if (window)
        sendWindow(WM_CLOSE, 0);
    if (WaitForSingleObject(pi.hProcess, 6000) != WAIT_OBJECT_0)
        rc = 4;
    else {
        DWORD status;
        GetExitCodeProcess(pi.hProcess, &status);
        if (status)
            rc = 6;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return rc;
}
