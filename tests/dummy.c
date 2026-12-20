// SPDX-License-Identifier: GPL-3.0-only
#define UNICODE
#include <windows.h>
#include <string.h>
int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR args, int cmd) {
    (void)p;
    BOOL hold = strstr(args, "--hold") != NULL;
    BOOL prompt = strstr(args, "--dialog") != NULL;
    BOOL resident = FALSE;
    HWND dialog = NULL;
    (void)cmd;
    // A known resident allocation makes the single-process trim observable.
    const SIZE_T bytes = *args ? 1024u * 1024 : 32u * 1024 * 1024;
    volatile BYTE *pages = VirtualAlloc(NULL, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!pages)
        return 2;
    for (SIZE_T i = 0; i < bytes; i += 4096)
        pages[i] = (BYTE)(i / 4096);
    HWND win = CreateWindowW(L"STATIC", L"Taskmgr++ test child", WS_OVERLAPPEDWINDOW, 0, 0, 60, 20, NULL,
                             NULL, h, NULL);
    for (int i = 0; i < 600 && (resident || IsWindow(win)); i++) {
        MSG m;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
            if (prompt && m.message == WM_CLOSE && m.hwnd == win) {
                if (!dialog) {
                    dialog = CreateWindowW(L"STATIC", L"Test save prompt", WS_POPUP, 0, 0, 60, 20, win,
                                           NULL, h, NULL);
                    EnableWindow(win, FALSE);
                }
            } else if (dialog && (m.message == WM_APP + 1 || m.message == WM_APP + 2)) {
                DestroyWindow(dialog);
                dialog = NULL;
                EnableWindow(win, TRUE);
                if (m.message == WM_APP + 2)
                    DestroyWindow(win);
            } else if (hold && m.message == WM_APP + 3) {
                DestroyWindow(win);
                resident = TRUE;
            } else if (!hold || m.message != WM_CLOSE)
                DispatchMessageW(&m);
        }
        Sleep(50);
    }
    VirtualFree((void *)pages, 0, MEM_RELEASE);
    return 0;
}
