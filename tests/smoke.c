// SPDX-License-Identifier: GPL-3.0-only
// Release smoke test. Only messages to the process spawned below are allowed.
#define UNICODE
#include <windows.h>
#include <stdio.h>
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
static void key(WPARAM k) {
    DWORD owner = 0;
    GetWindowThreadProcessId(window, &owner);
    if (owner == pid) {
        PostMessageW(window, WM_KEYDOWN, k, 0);
        PostMessageW(window, WM_KEYUP, k, 0);
        Sleep(240);
    }
}
int main(void) {
    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {0};
    ULONGLONG start = GetTickCount64();
    if (!CreateProcessW(L".\\Taskmgr++.exe", NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        return 2;
    pid = pi.dwProcessId;
    WaitForInputIdle(pi.hProcess, 5000);
    for (int i = 0; i < 80 && !window; i++) {
        EnumWindows(scan, 0);
        if (!window)
            Sleep(30);
    }
    printf("Native GUI initialized = %d, elapsed %llu ms\n", window != NULL, GetTickCount64() - start);
    int rc = 3;
    if (window) {
        RECT a, b, c;
        GetClientRect(window, &a);
        key(VK_F8);
        GetClientRect(window, &b);
        DWORD owner = 0;
        GetWindowThreadProcessId(window, &owner);
        if (owner == pid && b.bottom < a.bottom) {
            // Center of Expand on the bottom row of the 92 x 4 mini window.
            LPARAM pt = MAKELPARAM(b.right * 85 / 92, b.bottom * 7 / 8);
            PostMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, pt);
            PostMessageW(window, WM_LBUTTONUP, 0, pt);
            Sleep(240);
        }
        GetClientRect(window, &c);
        printf("F8 then click Expand: %ld -> %ld -> %ld\n", a.bottom, b.bottom, c.bottom);
        for (int i = 0; i < 13; i++)
            key(VK_TAB);
        key(VK_F1);
        key(VK_ESCAPE);
        key(VK_F10);
        if (WaitForSingleObject(pi.hProcess, 4000) == WAIT_OBJECT_0) {
            DWORD status;
            GetExitCodeProcess(pi.hProcess, &status);
            printf("Exit %lu\n", status);
            if (!status && a.bottom > b.bottom && c.bottom == a.bottom)
                rc = 0;
        }
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return rc;
}
