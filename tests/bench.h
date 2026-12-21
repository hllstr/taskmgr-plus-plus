// SPDX-License-Identifier: GPL-3.0-only
// Test-only GDI target. The additional bitmap is allocated after measuring memory.
static int cmpSamples(const void *a, const void *b) {
    double x = *(double *)a, y = *(double *)b;
    return (x > y) - (x < y);
}
static double cpuUS(void) {
    FILETIME a, b, c, d;
    GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d);
    return (t64(c) + t64(d)) * 0.1;
}
static double privateMiB(void) {
    int i = findProc(GetCurrentProcessId());
    return i >= 0 && pr[i].priv ? pr[i].mem / 1048576. : -1;
}
static int run_bench(void) {
    FILE *f = fopen("bench.log", "w");
    if (!f)
        return 3;
    fprintf(f, "init_to_grid_ms=%llu grid=%dx%d processors=%lu rows=%d\n", GetTickCount64() - firstStart,
            Wd, Ht, sys.dwNumberOfProcessors, count);
    fflush(f);
    for (int i = 0; i < 60; i++) {
        housekeeping();
        Sleep(50);
    }
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    HDC ref = GetDC(win), dc = CreateCompatibleDC(ref);
    HBITMAP img = NULL;
    HGDIOBJ old = NULL;
    each (phase, 2) {
        int ns = 0, nl = 0, ncycles = 0, turns = 0;
        LONGLONG input = 0, refreshTicks = 0, paint = 0;
        double samples[90] = {0}, lat[2400] = {0};
        U t = GetTickCount64(), tick = t, start = t;
        double cpu = cpuUS(), initial = cpu;
        double maxWS = 0;
        U until = t + (phase ? 30000 : 60000);
        int i = 0;
        if (phase) {
            img = CreateCompatibleBitmap(ref, pxw, pxh);
            old = SelectObject(dc, img);
            PAINTSTRUCT firstPaint = {0};
            firstPaint.rcPaint = (RECT){0, 0, pxw, pxh};
            drawWindow(dc, firstPaint);
            testTarget = dc;
            memset(testRows, 0, sizeof(testRows));
        }
        while ((t = GetTickCount64()) < until) {
            LARGE_INTEGER a, b, dispatched, updated;
            QueryPerformanceCounter(&a);
            if (phase)
                procedure(win, WM_MOUSEWHEEL, MAKEWPARAM(0, ((i++ / 28) % 2 == 0) ? -120 : 120), 0);
            QueryPerformanceCounter(&dispatched);
            housekeeping();
            QueryPerformanceCounter(&updated);
            RECT r = testArea;
            if (!IsRectEmpty(&r)) {
                SetRectEmpty(&testArea);
                if (phase) {
                    PAINTSTRUCT ps = {0};
                    ps.rcPaint = r;
                    HRGN clip = CreateRectRgn(0, 0, 0, 0);
                    each (i, Ht)
                        if (!IsRectEmpty(&testRows[i])) {
                            HRGN part = CreateRectRgnIndirect(&testRows[i]);
                            CombineRgn(clip, clip, part, RGN_OR);
                            DeleteObject(part);
                        }
                    SelectClipRgn(dc, clip);
                    DeleteObject(clip);
                    drawWindow(dc, ps);
                    SelectClipRgn(dc, NULL);
                    GdiFlush();
                } else {
                    HDC wh = GetDC(win);
                    PAINTSTRUCT ps = {0};
                    ps.rcPaint = r;
                    drawWindow(wh, ps);
                    GdiFlush();
                    ReleaseDC(win, wh);
                }
                ValidateRect(win, NULL);
                ncycles++;
                memset(testRows, 0, sizeof(testRows));
            }
            QueryPerformanceCounter(&b);
            input += dispatched.QuadPart - a.QuadPart;
            refreshTicks += updated.QuadPart - dispatched.QuadPart;
            paint += b.QuadPart - updated.QuadPart;
            turns++;
            if (phase && nl < N(lat))
                lat[nl++] = 1000. * (b.QuadPart - a.QuadPart) / freq.QuadPart;
            if (t - tick >= 1000) {
                double c = cpuUS();
                samples[ns++] = (c - cpu) / (10. * (t - tick) * sys.dwNumberOfProcessors);
                cpu = c;
                tick = t;
            }
            maxWS = max(maxWS, privateMiB());
            Sleep(phase ? 30 : 49);
        }
        double avg = (cpuUS() - initial) / (10. * (t - start) * sys.dwNumberOfProcessors);
        qsort(samples, ns, sizeof(double), cmpSamples);
        qsort(lat, nl, sizeof(double), cmpSamples);
        PROCESS_MEMORY_COUNTERS_EX stats = {sizeof(stats)};
        GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&stats, sizeof(stats));
        fprintf(f,
                "phase=%s elapsed=%llu frames=%d privateWs=%.2f peakPrivateWs=%.2f totalWS=%.2f "
                "commit=%.2f avgCPU=%.3f p95CPU=%.3f maxCPU=%.3f p95inputMS=%.3f maxinputMS=%.3f GDI=%lu\n",
                phase ? "scroll" : "idle", t - start, ncycles, privateMiB(), maxWS,
                stats.WorkingSetSize / 1048576., stats.PrivateUsage / 1048576., avg, samples[ns * 95 / 100],
                samples[max(0, ns - 1)], lat[nl * 95 / 100], lat[max(0, nl - 1)],
                GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS));
        double us = 1000000. / (freq.QuadPart * (double)max(turns, 1));
        fprintf(f, "turns=%d meanInputUs=%.2f meanUpdateUs=%.2f meanPaintUs=%.2f\n",
                turns, input * us, refreshTicks * us, paint * us);
        fflush(f);
    }
    if (old)
        SelectObject(dc, old);
    if (img)
        DeleteObject(img);
    DeleteDC(dc);
    ReleaseDC(win, ref);
    fclose(f);
    return 0;
}
