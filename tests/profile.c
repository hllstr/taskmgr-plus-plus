// SPDX-License-Identifier: GPL-3.0-only
// Run from an isolated portable directory. Use only the child we start here.
#include "observer.h"
static HANDLE child;
static LARGE_INTEGER frequency;
static SYSTEM_INFO systemInfo;
static double milliseconds(void) {
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    return 1000. * q.QuadPart / frequency.QuadPart;
}
static int launch(void) {
    STARTUPINFOW startup = {sizeof(startup)};
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {0};
    window = NULL;
    if (!CreateProcessW(L".\\Taskmgr++.exe", NULL, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &pi))
        return 0;
    pid = pi.dwProcessId;
    child = pi.hProcess;
    CloseHandle(pi.hThread);
    WaitForInputIdle(child, 5000);
    for (int i = 0; !window && i < 100; i++) {
        EnumWindows(scan, 0);
        if (!window)
            Sleep(10);
    }
    return window && sendWindow(WM_NULL, 0);
}
static int finish(void) {
    if (!child)
        return 0;
    DWORD status = 1;
    if (window)
        sendWindow(WM_CLOSE, 0);
    int ok = WaitForSingleObject(child, 6000) == WAIT_OBJECT_0 &&
             GetExitCodeProcess(child, &status) && !status;
    CloseHandle(child);
    child = NULL;
    return ok;
}
static int byTime(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}
static void latency(double *values, int n) {
    qsort(values, n, sizeof(double), byTime);
    printf(" n=%d p50=%.4f p95=%.4f p99=%.4f", n, values[(n-1)/2],
           values[(95*n-1)/100], values[(99*n-1)/100]);
}
// Hidden window message round-trip time excludes desktop composition and
// any asynchronous work that the UI loop performs after returning.
static int run_stage(const char *label, int seconds, int wheel, int tabs, int active) {
    static double latencyMs[10000];
    int n = 0, samples = 0;
    double ws = 0, peak = 0, commit = 0, total = 0;
    DWORD handles = 0, gdi = 0;
    Sleep(1200);
    double start = milliseconds(), initial = cpu(child), sampleAt = start, pulseAt = start;
    if (initial < 0)
        return 0;
    while (tabs ? n < tabs : milliseconds() < start + seconds * 1000.) {
        if (WaitForSingleObject(child, 0) != WAIT_TIMEOUT)
            return 0;
        double t = milliseconds();
        if (t >= sampleAt) {
            PROCESS_MEMORY_COUNTERS_EX mem = {sizeof(mem)};
            DWORD h = 0;
            double resident = privateWS(child);
            DWORD graphics = GetGuiResources(child, GR_GDIOBJECTS);
            if (resident <= 0 || !GetProcessHandleCount(child, &h) || !graphics ||
                !GetProcessMemoryInfo(child, (PROCESS_MEMORY_COUNTERS *)&mem, sizeof(mem)))
                return 0;
            samples++;
            ws += resident;
            peak = max(peak, resident);
            commit += mem.PrivateUsage / 1048576.;
            total += mem.WorkingSetSize / 1048576.;
            handles = max(handles, h);
            gdi = max(gdi, graphics);
            sampleAt += 500;
        }
        if (active && t >= pulseAt) {
            if (!sendWindow(WM_MOUSEWHEEL, 0))
                return 0;
            pulseAt += 2000;
        }
        if (tabs || wheel) {
            if (n >= 10000)
                return 0;
            double sent = milliseconds();
            if (tabs ? !press(VK_TAB) : !sendWindow(WM_MOUSEWHEEL, MAKEWPARAM(0, n / 28 % 2 ? 120 : -120)))
                return 0;
            latencyMs[n++] = milliseconds() - sent;
            Sleep(tabs ? 4 : 30);
        } else {
            Sleep(50);
        }
    }
    double elapsed = milliseconds() - start, used = cpu(child);
    if (used < initial || !samples)
        return 0;
    printf("stage=%s ms=%.1f cpu=%.4f private=%.4f peak=%.4f total=%.4f commit=%.4f handles=%lu gdi=%lu",
           label, elapsed, 100. * (used - initial) / (elapsed * systemInfo.dwNumberOfProcessors),
           ws / samples, peak, total / samples, commit / samples, handles, gdi);
    if (n)
        latency(latencyMs, n);
    puts("");
    fflush(stdout);
    return 1;
}
static int navigate(int tabs) {
    for (int i = 0; i < tabs; i++)
        if (!press(VK_TAB))
            return 0;
    return 1;
}
static int exercise(int seconds, int idleOnly) {
    Sleep(5300);
    if (!run_stage("idle", seconds, 0, 0, 0))
        return 0;
    if (idleOnly)
        return 1;
    if (!run_stage("active", seconds, 0, 0, 1) ||
        !run_stage("scroll", min(120, seconds), 1, 0, 0) || !navigate(1) ||
        !run_stage("performance", seconds, 0, 0, 1) || !navigate(10) ||
        !run_stage("statistics", seconds, 0, 0, 1) || !navigate(2) || !press(VK_F8) ||
        !run_stage("mini", seconds, 0, 0, 1) || !press(VK_F8) ||
        !run_stage("tabs", 0, 0, 1000, 0) || !navigate(1))
        return 0;
    // 1000 modulo 13 is 12. One final Tab restores the Processes page.
    return sendWindow(WM_ACTIVATE, WA_INACTIVE) && run_stage("background", seconds, 0, 0, 0) &&
           sendWindow(WM_SIZE, SIZE_MINIMIZED) && run_stage("minimized", seconds, 0, 0, 0);
}
int main(int argc, char **argv) {
    GetSystemInfo(&systemInfo);
    QueryPerformanceFrequency(&frequency);
    if (argc == 2 && !strcmp(argv[1], "--startup")) {
        double times[30];
        for (int i = 0; i < 30; i++) {
            double start = milliseconds();
            int ok = launch();
            times[i] = milliseconds() - start;
            if (!finish() || !ok)
                return 2;
        }
        printf("stage=startup");
        latency(times, 30);
        puts("");
        return 0;
    }
    int idleOnly = argc == 3 && !strcmp(argv[1], "--idle");
    if (argc > 2 && !idleOnly)
        return 1;
    int seconds = idleOnly ? atoi(argv[2]) : argc == 2 ? atoi(argv[1]) : 15;
    if (seconds < 5 || seconds > 300)
        return 1;
    int success = launch() && exercise(seconds, idleOnly);
    return finish() && success ? 0 : 3;
}
