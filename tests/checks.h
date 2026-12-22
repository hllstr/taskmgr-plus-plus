// SPDX-License-Identifier: GPL-3.0-only
static const W *qaNote(int i) {
    if (i < 0 || i >= book.lines_g)
        return L"";
    if (licenseText)
        return licenseText + book.offsets_g.e[i];
    return (W *)book.notes_g.e[i].units_g.e;
}
// Headless build: exercise production models against local Windows APIs.
// No modifications to services, startup, user data or unrelated processes.
#include "fixtures.h"
static FILE *report;
static int errors;
#define CHECK(expr)                                                                                        \
    do {                                                                                                   \
        bool ok_ = (expr);                                                                                 \
        fprintf(report, "%s  %s\n", ok_ ? "PASS" : "FAIL", #expr);                                         \
        if (!ok_)                                                                                          \
            errors++;                                                                                      \
        fflush(report);                                                                                    \
    } while (0)
static void snapshot(const char *name) {
    HDC ref = GetDC(win), dc = CreateCompatibleDC(ref);
    void *bits;
    BITMAPINFO bm = {0};
    bm.bmiHeader = (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), pxw, -pxh, 1, 32, BI_RGB};
    HBITMAP b = CreateDIBSection(dc, &bm, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!b) {
        DeleteDC(dc);
        ReleaseDC(win, ref);
        return;
    }
    HGDIOBJ old = SelectObject(dc, b);
    PAINTSTRUCT ps = {0};
    ps.rcPaint = (RECT){0, 0, pxw, pxh};
    drawWindow(dc, ps);
    GdiFlush();
    FILE *f = fopen(name, "wb");
    if (f) {
        DWORD n = pxw * pxh * 4;
        BITMAPFILEHEADER header = {0x4D42, n + 54, 0, 0, 54};
        fwrite(&header, 14, 1, f);
        fwrite(&bm.bmiHeader, 40, 1, f);
        fwrite(bits, n, 1, f);
        fclose(f);
    }
    SelectObject(dc, old);
    DeleteObject(b);
    DeleteDC(dc);
    ReleaseDC(win, ref);
}
static void meters(const char *name) {
    PROCESS_MEMORY_COUNTERS_EX v = {sizeof(v)};
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&v, sizeof(v));
    fprintf(report, "%s: ws %.2f private-commit %.2f MiB GDI %lu\n", name, v.WorkingSetSize / 1048576.,
            v.PrivateUsage / 1048576., GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS));
    fflush(report);
}
#include "reduce_checks.h"
static void licenseChecks(void) {
    int width = Wd, height = Ht;
    each (small, 2) {
        if (small) {
            Wd = 74;
            Ht = 17;
        }
        inputKey(VK_HOME);
        paintGrid();
        bool developer = true;
        each (k, 6)
            developer &= front[6 * Wd + sw + 27 + k].u == L"hllstr"[k];
        CHECK(developer && !wcscmp((W *)report_label(50).units_g.e, L"hllstr"));
        if (small)
            snapshot("about-small.bmp");
        inputKey(VK_END);
        paintGrid();
        int link = hitAt(sw + 5, 3 + 19 - reportState.offset_g);
        CHECK(reportRows() == 20 && link == 19);
        if (!small)
            hit(link, false);
        else
            inputKey('L');
        paintGrid();
        CHECK(overlay == MENU && book.count_g == 5 && opts[0].id == A_LICENSE_TASKMGR &&
              opts[1].id == A_LICENSE_GOOSE && opts[2].id == A_LICENSE_LLVM && opts[3].id == A_LICENSE_MINGW);
        CHECK(book.lines_g == 3 && wcsstr(qaNote(0), L"2026 hllstr and contributors"));
        CHECK(book.lines_g == 3 && wcsstr(qaNote(1), L"GPL v3 only") && wcsstr(qaNote(2), L"No warranty"));
        if (!small)
            snapshot("licenses.bmp");
        const W *tails[] = {L"why-not-lgpl.html", L"limitations under the License.", L"SOFTWARE.",
                            L"Lesser General Public License for more details."};
        int minimum[] = {670, 200, 278, 250};
        each (i, N(tails)) {
            if (i) {
                menuOpen(PALETTE, -1, -1);
                copy(entry, L"Licenses");
                findOptions();
                CHECK(shownOpts == 1 && opts[mapOpts[0]].id == 19);
                choose();
                each (j, i)
                    inputKey(VK_DOWN);
            }
            inputKey(VK_RETURN);
            paintGrid();
            CHECK(licenseText && noteLimit > 100 && book.lines_g >= minimum[i]);
            if (!small && !i)
                snapshot("license-text.bmp");
            inputKey(VK_NEXT);
            CHECK(noteOffset == notePage);
            inputKey(VK_END);
            paintGrid();
            CHECK(noteOffset == noteLimit);
            bool tail = false;
            each (j, book.lines_g)
                if (wcsstr(qaNote(j), tails[i]))
                    tail = true;
            CHECK(tail);
            inputKey(VK_ESCAPE);
            CHECK(!overlay && !licenseText && desk.page_g == ABOUT);
        }
        inputKey(VK_HOME);
    }
    Wd = width;
    Ht = height;
    paintGrid();
    inputKey(VK_F1);
    paintGrid();
    CHECK(overlay == HELP && book.lines_g == 16 && wcsstr(qaNote(14), L"Statistics") &&
          wcsstr(qaNote(15), L"exit"));
    snapshot("help.bmp");
    inputKey(VK_ESCAPE);
}
static void popupChecks(void) {
    int width = Wd, height = Ht;
    Wd = 74;
    Ht = 17;
    inputKey(VK_F1);
    paintGrid();
    CHECK(overlay == HELP && noteLimit > 0 && noteOffset == 0);
    inputKey(VK_END);
    paintGrid();
    CHECK(noteOffset == noteLimit && choice == 0);
    inputKey(VK_UP);
    CHECK(noteOffset == noteLimit - 1);
    inputKey(VK_HOME);
    CHECK(!noteOffset);
    inputKey(VK_ESCAPE);

    startPopup(PROPERTIES, L"QA properties", -1, -1);
    // Mark the last character to verify the full command survives wrapping.
    wmemset(cmdline, L'x', N(cmdline) - 2);
    cmdline[N(cmdline) - 2] = L'Ω';
    cmdline[N(cmdline) - 1] = 0;
    explain(cmdline);
    option(A_DISMISS, L"Close");
    option(A_CMDLINE, L"Copy command line");
    paintGrid();
    CHECK(noteLimit > 400 && noteOffset == 0);
    inputKey(VK_NEXT);
    CHECK(noteOffset == notePage);
    inputKey(VK_PRIOR);
    CHECK(!noteOffset);
    inputKey(VK_DOWN);
    inputKey(VK_END);
    paintGrid();
    CHECK(choice == 1 && noteOffset == noteLimit);
    procedure(win, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
    CHECK(choice == 1 && noteOffset == noteLimit - 3);
    inputKey(VK_END);
    Wd = width;
    Ht = height;
    paintGrid();
    CHECK(noteOffset == noteLimit);
    bool lastChar = false;
    each (i, Wd * Ht)
        if (front[i].u == L'Ω')
            lastChar = true;
    CHECK(lastChar);
    inputKey(VK_ESCAPE);
    cmdline[0] = 0;
    menuOpen(PALETTE, -1, -1);
    copy(entry, L"Refresh");
    findOptions();
    CHECK(!noteOffset && !noteLimit && shownOpts == 1 && opts[mapOpts[0]].id == A_RELOAD);
    clearPopup();
}
#include "task_checks.h"
static void dummyTest(void) {
    W test[640];
    fmt(test, L"%ls\\qa-child.exe", folder);
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi = {0};
    if (!CreateProcessW(test, NULL, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, folder, &si, &pi)) {
        CHECK(false);
        return;
    }
    WaitForInputIdle(pi.hProcess, 2000);
    Sleep(100);
    discover();
    int i = findProc(pi.dwProcessId);
    CHECK(i >= 0);
    if (i >= 0) {
        Process *p = &pr[i];
        U expected = created(pi.hProcess);
        CHECK(p->pid == pi.dwProcessId && p->start == expected && expected > 0);
        if (p->pid == pi.dwProcessId && p->start == expected && expected) {
            CHECK(allowed(p));
            reductionChecks(p,pi.hProcess);
            reviewChecks(p);
            suspendOwned(p);
            CHECK(nh > 0);
            CHECK(resumeOwned(p->key) > 0);
            // Exercise a long confirmation list using only the verified dummy identity.
            nm = 1000;
            each (k, nm)
                marks[k] = p->key;
            beginTask(A_BULK, NULL);
            findOptions();
            CHECK(overlay == TASK_REVIEW && choice == 0 && task.count == 1000 && shownOpts == task.count + 2);
            choice = shownOpts - 1;
            paintGrid();
            CHECK(baseopt > 0 && choice == baseopt + onscreen - 1);
            CHECK(opts[mapOpts[choice]].id == A_DISMISS);
            inputKey(VK_ESCAPE);
            CHECK(!overlay && opts == localOpts && WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT);
            nm = 0;
            beginTask(A_FORCE, p);
            CHECK(task.count == 1 && overlay == TASK_REVIEW);
            clearPopup();
            CHECK(WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT);
            U old = p->start;
            p->start = old + 1;
            CHECK(!allowed(p));
            p->start = old;
            beginTask(A_FORCE, p);
            CHECK(pickTaskOption(A_TASK_KILL));
            CHECK(WaitForSingleObject(pi.hProcess, 3000) == WAIT_OBJECT_0);
            pollTask(GetTickCount64() + 5000);
            CHECK(!overlay && !task.items);
            memset(taskTestIds, 0, sizeof(taskTestIds));
        }
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}
#include "temperature_colors.h"
// Deterministic, test-only preview. All process labels and metrics are synthetic.
static void themeChecks(void) {
    fprintf(report, "Typeface %ls  size %d  cell %dx%d  textHeight %d\n", resolvedFace, prefs.font_g, cw, ch,
            fontHeight);
    CHECK(signal_level(0, 69) == 1 && signal_level(1, 70) == 2 && signal_level(2, 89) == 2 &&
          signal_level(3, 90) == 3);
    CHECK(signal_level(5, 10) == 3 && signal_level(5, 11) == 2 && signal_level(5, 25) == 2 &&
          signal_level(5, 26) == 1);
    CHECK(signal_level(4, 90) == 0 && signal_level(6, 95) == 0 && signal_level(5, -1) == 0);
    CHECK(statusLevel(9, 1, L"Warning") == 2 && statusLevel(9, 1, L"Error") == 3 &&
          statusLevel(9, 1, L"Critical") == 3);
    CHECK(statusLevel(6, 1, L"Running") == 1 && statusLevel(6, 1, L"Stopped") == 0);
    CHECK(statusLevel(0, 1, L"Not responding") == 3 && statusLevel(0, 1, L"Restricted") == 0);
    CHECK(heat_level(2, 25, 0) == 2 && heat_level(3, 250, 1000) == 3 && heat_level(6, 0, 0) == 0);
    CHECK(heat_level(3, 100, 1000) == 2 && heat_level(3, 10, 1000) == 1);
    CHECK(font && strongFont && ch >= fontHeight && resolvedFace[0]);
    DWORD objects = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    setOption(6);
    CHECK(ink[33] != ink[34] && ink[34] != ink[35]);
    setOption(0);
    CHECK(!_wcsicmp(iniName, L"Carbon Classic") && ink[33] == ink[35]);
    setOption(0);
    CHECK(!_wcsicmp(iniName, L"Slate"));
    setOption(6);
    zoomFont(1);
    CHECK(prefs.font_g == 15);
    zoomFont(-1);
    CHECK(prefs.font_g == 14);
    zoomFont(-1);
    zoomFont(0);
    CHECK(prefs.font_g == 14);
    each (k, 9) {
        setOption(9);
        paintGrid();
    }
    setOption(6);
    CHECK(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) <= objects + 1);
    noticeEnd = 0;
    temperatureColorsCheck();
    pageTo(1);
    each (i, 60) {
        counters[0] = 14 + (int)(10 * sin(i * .32) + 6 * cos(i * .83)) + (i % 15 == 7 ? 41 : 0) +
                      (i > 38 && i < 44 ? 67 : 0);
        counters[0] = CLAMP(counters[0], 2, 99);
        counters[1] = (int)(62 + sin(i * .21) * 4 + i * .25);
        counters[2] = (int)(13 + sin(i * .36) * 8 + 6 * cos(i * .61)) + (i > 24 && i < 31 ? 30 : 0);
        counters[2] = max(1, counters[2]);
        counters[3] = (i > 53 ? 85 : i > 49 ? 42 : 2) + (i % 19 == 3 ? 20 : 0) + (i % 4);
        counters[4] = (int)(20 + 12 * sin(i * .6)) + (i % 17 == 3 ? 48 : 0);
        counters[5] = 60 - i / 12;
        counters[6] = 46 + (int)(3 * sin(i * .18)) + i / 10;
        counters[7] = -1;
        remember();
    }
    // Keep the test-only CPU caption and top bar in sync with the demo tile.
    double savedZoneTemp = cpuZone >= 0 ? zonesACPI[cpuZone].current : -1;
    if (cpuZone >= 0)
        zonesACPI[cpuZone].current = 50.85;
    int v[] = {32, 76, 18, 92, 28, 56, 51, -1};
    copy(memoryUsed, L"5.9 GB");
    memcpy(counters, v, sizeof(v));
    const W *sample[] = {L"32%", L"76%", L"18%", L"92%", L"1.4 MB/s", L"56%", L"51.0 °C", L"0d 02:48:07"};
    const W *sub[] = {cpuZone >= 0 ? L"~51 °C ACPI est.   2 cores   4 logical" : L"2 cores    4 logical processors", L"5.9 GB / 7.8 GB",
                      L"Intel(R) HD Graphics 520",        L"R 41.3 MB/s    W 6.2 MB/s",
                      L"↓ 1.3 MB/s    ↑ 102 KB/s",        L"On battery    2 packs",
                      L"ACPI thermal zones",     L"144 processes    1584 threads"};
    each (i, 8) {
        copy(metricval[i], sample[i]);
        copy(summary[i], sub[i]);
    }
    paintGrid();
    CHECK(front[Wd * 2 + 2].c == 33 && front[Wd * 2 + 2 + Wd / 6].c == 34 &&
          front[Wd * 2 + 2 + 2 * (Wd / 6)].c == 35);
    snapshot("demo-performance.bmp");
    desk.page_g = 0;
    desk.first_g = 1;
    desk.cursor_g = 3;
    desk.column_g = desk.descending_g = folds = 0;
    nv = nrows = 0;
    used = 1;
    desk.selected_g = 0;
    pids = 144;
    threadcount = 1584;
    ramTotal = 8ULL << 30;
    columns("Name|Status|CPU|Memory|Disk|Network|GPU|GPU engine|Power usage|Power usage trend", 31, 16, 9,
            13, 12, 12, 9, 20, 16, 22);
    const W *namesDemo[] = {
        L"Calculator",      L"Editor (4)",          L"File Explorer",          L"Media player",
        L"Notes",           L"Taskmgr++",           L"Web browser (8)",        L"Audio service",
        L"Cloud sync",      L"Device manager",      L"Font service",           L"Game launcher",
        L"Index service",   L"Local assistant",     L"Print spooler",          L"Update agent",
        L"Window host",     L"Console Window Host", L"Desktop Window Manager", L"Runtime Broker",
        L"Service Host (6)"};
    int mb[] = {14, 246, 53, 130, 9, 6, 1042, 8, 66, 7, 4, 41, 14, 17, 8, 27, 11, 3, 30, 6, 45};
    double cpu[] = {0, 1.1, .2, 3.2, 0, .3, 26.1, 0, .6, 0, 0, 0, .1, 0, 0, .1, 0, 0, .3, 0, 0};
    ngroup[0] = 7;
    ngroup[1] = 10;
    ngroup[2] = 4;
    each (i, N(mb)) {
        Row *r = appendRow(i + 1, namesDemo[i]);
        r->group = i < 7 ? 0 : i < 17 ? 1 : 2;
        if (i == 0)
            r->flash = 1;
        if (i == 6)
            r->flash = 2;
        r->child = i == 1 || i == 6 || i == 20 ? -1 : 0;
        if (i == 4)
            cell(r, 1, L"Not responding");
        printcol(r, 2, cpu[i], L"%.1f%%", cpu[i]);
        bytescol(r, 3, mb[i] * 1048576., false);
        cell(r, 4, i == 6 ? L"40 MB/s" : i == 8 ? L"7.5 MB/s" : L"0 B/s");
        cell(r, 5, i == 6 ? L"1.1 MB/s" : i == 8 ? L"307 KB/s" : L"0 B/s");
        double gpu = i == 3 ? 13.2 : i == 6 ? 4.8 : 0;
        printcol(r, 6, gpu, L"%.1f%%", gpu);
    }
    rebuildView();
    paintGrid();
    snapshot("demo-processes.bmp");
    // Split the three aggregate demo rows into individual readings for the flat preview.
    Row groupedRows[N(mb)];
    memcpy(groupedRows, rows, sizeof(groupedRows));
    const int parts[][8] = {{158, 56, 20, 12}, {452, 210, 139, 89, 66, 48, 24, 14}, {18, 10, 7, 5, 3, 2}};
    const int parent[] = {1, 6, 20};
    const W *apps[] = {L"Editor", L"Web browser", L"Service Host"};
    each (k, N(parent)) {
        int id = parent[k];
        for (int j = 0; j < N(parts[k]) && parts[k][j]; j++) {
            Row *r = j ? appendRow(100 + nrows, apps[k]) : &rows[id];
            r->child = 0;
            cell(r, 0, apps[k]);
            bytescol(r, 3, parts[k][j] * 1048576., false);
            printcol(r, 2, cpu[id] * parts[k][j] / mb[id], L"%.1f%%", cpu[id] * parts[k][j] / mb[id]);
            if (j) {
                bytescol(r, 4, 0, true);
                bytescol(r, 5, 0, true);
                printcol(r, 6, 0, L"0.0%%");
            }
        }
    }
    desk.column_g = 3;
    desk.descending_g = 1;
    rebuildView();
    paintGrid();
    CHECK(nv == nrows && at(0) == rows + 6 && at(2) == rows + 1);
    snapshot("demo-sorted.bmp");
    desk.column_g = desk.descending_g = 0;
    nrows = N(mb);
    memcpy(rows, groupedRows, sizeof(groupedRows));
    exits[0] = (ExitRow){.position = 10, .pid = 123, .key = 987654321, .until = now + 3000};
    copy(exits[0].name, L"Photo viewer");
    rebuildView();
    interact(now);
    paintGrid();
    snapshot("demo-highlight.bmp");
    unlock_order(&desk);
    exitCursor = clear_departures(DEPARTED);
    rebuildView();
    int zoomChecks[] = {12, 15, 17, 22};
    each (i, N(zoomChecks)) {
        prefs.font_g = zoomChecks[i];
        setFont();
        syncLayout();
        noticeEnd = 0;
        paintGrid();
        bool visible = false;
        for (int y = 4; y < Ht - 2; y++)
            for (int x = sw; x + 14 < Wd; x++) {
                if (front[y * Wd + x].u != 'N')
                    continue;
                bool matches = true;
                for (int k = 0; k < 14; k++)
                    if (front[y * Wd + x + k].u != L"Not responding"[k] || front[y * Wd + x + k].c != 27)
                        matches = false;
                if (matches)
                    visible = true;
            }
        CHECK(visible);
        if (i == 2)
            snapshot("demo-zoom.bmp");
    }
    setOption(6);
    pageTo(10);
    noticeEnd = 0;
    paintGrid();
    CHECK(nrows == 13 && rows[0].ref == 0 && rows[1].ref == 9 && rows[2].ref == 3 && rows[12].ref == 5);
    snapshot("demo-settings.bmp");
    if (cpuZone >= 0)
        zonesACPI[cpuZone].current = savedZoneTemp;
    W originalCfg[N(cfg)];
    copy(originalCfg, cfg);
    fmt(cfg, L"%ls\\qa-settings-%lu.ini", folder, GetCurrentProcessId());
    if (GetFileAttributesW(cfg) == INVALID_FILE_ATTRIBUTES) {
        setOption(0);
        setOption(9);
        zoomFont(1);
        int storedFace = faceIndex;
        prefs.adaptive_g = prefs.freeze_g = prefs.highlights_g = false;
        config(true);
        setOption(6);
        config(false);
        CHECK(!prefs.adaptive_g && !prefs.freeze_g && !prefs.highlights_g);
        CHECK(prefs.font_g == 15 && faceIndex == storedFace && !_wcsicmp(iniName, L"Carbon Classic"));
        CHECK(WritePrivateProfileStringW(L"Appearance", L"Font", L"999", cfg));
        CHECK(WritePrivateProfileStringW(L"Graphs", L"Seconds", L"99999", cfg));
        CHECK(WritePrivateProfileStringW(L"Graphs", L"Style", L"100", cfg));
        config(false);
        CHECK(prefs.font_g == 22 && prefs.seconds_g == 600 && prefs.style_g == 2);
        DeleteFileW(cfg);
    }
    copy(cfg, originalCfg);
}

static void monitorChecks(void) {
    CHECK(age_seconds(0, 100) == -1 && age_seconds(999, 100) == -1 && age_seconds(9, 10000009) == 1);
    W stamp[48];
    lifetime(stamp, N(stamp), 90061);
    CHECK(!wcscmp(stamp, L"1d 01:01:01"));
    lifetime(stamp, N(stamp), -1);
    CHECK(!wcscmp(stamp, NA));
    CHECK(!load_jump(-1, 95, 20) && load_jump(1, 21, 20) && !load_jump(12, 27, 20));
    CHECK(pace(0) == 250 && pace(1) == 1000 && pace(2) == 2000 && pace(3) == 5000);
    U testTime = GetTickCount64();
    lastInput = testTime;
    hidden = background = false;
    prefs.adaptive_g = true;
    CHECK(cadence(testTime + 4999) == 0 && cadence(testTime + 5000) == 1);
    background = true;
    CHECK(cadence(testTime) == 2);
    hidden = true;
    CHECK(cadence(testTime) == 3);
    prefs.adaptive_g = false;
    CHECK(cadence(testTime) == 4);
    hidden = background = false;
    prefs.adaptive_g = true;
    pageTo(5);
    CHECK(ncol == 12 && !wcscmp(cols[4], L"Uptime"));
    int me = findProc(GetCurrentProcessId());
    if (me >= 0) {
        CHECK(rows[me].val[4] >= 0);
        properties(&pr[me]);
        CHECK(inspectedSince == pr[me].start);
        clearPopup();
    }
    // Exercise a scheduler timeline without changing the system clock.
    int samples = 0;
    for (U t = 100001000000ULL; t < 100011800000ULL; t += 250) {
        int mode = (t / 60000) % 4;
        int mask = (int)schedule(t, mode);
        if (mask & 1)
            samples++;
        if (next_delay(t) > pace(mode)) {
            CHECK(false);
            break;
        }
    }
    CHECK(samples > 0 && samples < 43200);
    fprintf(report, "Virtual 3h scheduler ticks %d samples %d\n", 43200, samples);
    // A disappeared record is inert even if another row reuses its PID.
    now = GetTickCount64();
    unlock_order(&desk);
    exitCursor = clear_departures(DEPARTED);
    nrows = nv = 0;
    used = 1;
    desk.selected_g = 0;
    desk.column_g = 2;
    desk.descending_g = 1;
    Row *a = appendRow(90001, L"A"), *b = appendRow(90002, L"B");
    a->pid = 501;
    b->pid = 502;
    a->val[2] = 20;
    b->val[2] = 10;
    rebuildView();
    CHECK(at(0) == a);
    interact(now);
    CHECK(order_locked(desk) && !desk.frozen_g);
    a->val[2] = 0;
    rebuildView();
    CHECK(at(0) == a && at(1) == b);
    changed |= expire_hold(&desk, now + 1700, true);
    CHECK(order_locked(desk));
    changed |= expire_hold(&desk, now + 1700, false);
    rebuildView();
    CHECK(!order_locked(desk) && at(0) == b);
    interact(now);
    hit(5, false);
    changed |= expire_hold(&desk, now + 3000, false);
    CHECK(desk.frozen_g && order_locked(desk) && !desk.hold_g);
    hit(5, false);
    CHECK(!order_locked(desk));
    prefs.freeze_g = false;
    interact(now);
    CHECK(!desk.hold_g);
    prefs.freeze_g = true;
    Process old = {.pid = 502, .key = 90002, .arrivedUntil = now + 3000, .burstUntil = now + 4000};
    copy(old.name, L"gone.exe");
    CHECK(pulseOf(&old) == 1);
    old.arrivedUntil = 0;
    CHECK(pulseOf(&old) == 2);
    interact(now);
    retire(&old);
    b->key = 90102;
    rebuildView();
    CHECK(!at(0) && exitIndex(view_index(INTS(views, nv), 0)) >= 0 && at(1) == a);
    hit(1000, false);
    CHECK(!selected() && !folds);
    now += 3100;
    retireOldRows();
    rebuildView();
    CHECK(!at(0) && view_index(INTS(views, nv), 0) == -100);
    changed |= release_hold(&desk);
    rebuildView();
    CHECK(at(0) == b && at(0)->key != old.key);
    exitCursor = clear_departures(DEPARTED);
    now = GetTickCount64();
    pageTo(0);
}

static int captureStatistics(void) {
    report = fopen("capture.log", "w");
    if (!report)
        return 3;
    pageTo(STATISTICS);
    U start = GetTickCount64(), prior = 0;
    int samples = 0;
    while (GetTickCount64() - start < 65000) {
        housekeeping();
        if (reportState.captured_g != prior) {
            prior = reportState.captured_g;
            U total = 0;
            each (i, MEM_CLASSES)
                total += resident.bytes[i];
            if (!resident.valid || resident.priv != total ||
                resident.priv + resident.shareable != resident.total)
                errors++;
            fprintf(report, "sample=%d private=%llu shareable=%llu total=%llu\n", ++samples, resident.priv,
                    resident.shareable, resident.total);
            fflush(report);
        }
        Sleep(30);
    }
    CHECK(samples >= 30);
    snapshot("live-statistics.bmp");
    hit(16, false);
    paintGrid();
    snapshot("live-map.bmp");
    pageTo(ABOUT);
    paintGrid();
    snapshot("live-about.bmp");
    fprintf(report, "Samples=%d failures=%d\n", samples, errors);
    fclose(report);
    return errors ? 1 : 0;
}
#include "v2_checks.h"
#include "detail_checks.h"
// Exercise the same header commands as mouse clicks without touching live handles.
static void processSortChecks(void) {
    Process sample[] = {
        {.pid = 101, .name = L"Editor.exe", .cpu = 1, .mem = 20, .gpu = 0},
        {.pid = 102, .ppid = 101, .name = L"Editor.exe", .group = 1, .cpu = 3, .mem = 80, .gpu = 15},
        {.pid = 103, .name = L"Host.exe", .group = 2, .cpu = 9, .mem = 60, .gpu = 2},
        {.pid = 104, .name = L"Worker.exe", .group = 1, .cpu = 0, .mem = 10, .gpu = 5},
        {.pid = 105, .name = L"Idle.exe", .group = 1, .cpu = -1, .mem = -1, .gpu = -1}};
    each (i, N(sample)) {
        sample[i].start = sample[i].key = 10001 + i;
        if (sample[i].mem > 0)
            sample[i].mem *= 1048576.;
    }
    Process *saved = pr;
    int savedCount = count, savedFolds = folds, savedPins = np, savedOpen = ncollapsed;
    U oldPin = pins[0], oldOpen = collapsed[0];
    pr = sample;
    count = N(sample);
    ncollapsed = 0;
    folds = 2;
    np = 1;
    pins[0] = sample[3].key;
    pageTo(0);
    CHECK(nrows == count + 1 && nv == 5 && at(1) && at(1)->child == -1);
    paintGrid();
    int memoryX = 0;
    while (memoryX < Wd && hitAt(memoryX, 3) != 73)
        memoryX++;
    CHECK(memoryX < Wd);
    hit(hitAt(memoryX, 3), false);
    CHECK(desk.descending_g && nrows == count && nv == count && at(0) == rows + 1 && at(1) == rows + 2 &&
          at(2) == rows && at(3) == rows + 3 && at(4) == rows + 4 && !at(0)->child && at(3)->pin);
    hit(73, false);
    rebuildView();
    CHECK(!desk.descending_g && at(0) == rows + 3 && at(3) == rows + 1 && at(4) == rows + 4);
    hit(72, false);
    rebuildView();
    CHECK(at(0) == rows + 2 && at(3) == rows + 3 && at(4) == rows + 4);
    hit(72, false);
    rebuildView();
    CHECK(at(0) == rows + 3 && at(4) == rows + 4);
    hit(76, false);
    rebuildView();
    CHECK(at(0) == rows + 1 && at(3) == rows && at(4) == rows + 4);
    for (int c = 4; c <= 5; c++) {
        bytescol(rows + 1, c, 0, true);
        bytescol(rows + 2, c, 1024, true);
        hit(70 + c, false);
        rebuildView();
        CHECK(at(0) == rows + 2 && at(1) == rows + 1 && nv == count);
        hit(70 + c, false);
        rebuildView();
        CHECK(at(0) == rows + 1 && at(1) == rows + 2 && nv == count);
    }
    copy(query, L"Editor");
    buildRows();
    CHECK(nv == 2 && nrows == count);
    query[0] = 0;
    paintGrid();
    CHECK(hitAt(sw + 2, 3) == 70);
    hit(hitAt(sw + 2, 3), false);
    CHECK(!desk.descending_g && nv == 5 && view_index(INTS(views, nv), 0) == -1 && view_index(INTS(views, nv), 2) == -2 && view_index(INTS(views, nv), 3) == -3 &&
          at(1) && at(1)->child == -1 && at(1)->val[3] == 100 * 1048576.);
    folds = 0;
    collapsed[ncollapsed++] = rows[count].key;
    buildRows();
    hit(71, false);
    CHECK(nv == count && nrows == count);
    hit(70, false);
    CHECK(nv == count + 4 && at(2) == rows && at(3) == rows + 1 && at(5) == rows + 3);
    pr = saved;
    count = savedCount;
    folds = savedFolds;
    np = savedPins;
    pins[0] = oldPin;
    ncollapsed = savedOpen;
    collapsed[0] = oldOpen;
    pageTo(0);
}
static void memoryHeaderChecks(void) {
    double usedBefore = ramUsed, totalBefore = ramTotal, pctBefore = ramPct;
    int width = Wd;
    const struct {
        int cells, mb, pct;
        bool small;
        const W *expected;
    } cases[] = {{74, 789, 10, false, L"789 MB (10%)"}, {78, 1126, 15, false, L"1.1 GB (15%)"},
                 {78, 1023, 100, false, L"1023 MB 100%"}, {92, 1024, 25, true, L"1.0 GB (25%)"},
                 {64, 3072, 50, true, L"3.0 GB (50%)"}, {74, 0, 0, false, NA}};
    each (i, N(cases)) {
        Wd = min(width, cases[i].cells);
        mini = cases[i].small;
        ramUsed = cases[i].mb * 1048576.;
        ramPct = cases[i].pct;
        ramTotal = ramPct ? ramUsed * 100 / ramPct : 0;
        metricsUI();
        paintGrid();
        int step = Wd / (Wd < 78 ? 4 : Wd < 100 ? 5 : 6);
        bool ok = hitAt(step + 2, 2) == 51 && front[2 * Wd + 2 * step].u == L'│';
        for (int j = 0; cases[i].expected[j]; j++)
            ok &= front[2 * Wd + step + 2 + j].u == cases[i].expected[j];
        CHECK(ok);
    }
    mini = false;
    Wd = width;
    ramUsed = usedBefore;
    ramTotal = totalBefore;
    ramPct = pctBefore;
    metricsUI();
    paintGrid();
}
#include "core_checks.h"
static int run_checks(void) {
    if (wcsstr(GetCommandLineW(), L" --performance"))
        return captureHardware();
    if (wcsstr(GetCommandLineW(), L" --statistics"))
        return captureStatistics();
    report = fopen("checks.log", "w");
    if (!report)
        return 3;
    fprintf(report, "First grid %llu ms. %d x %d. processes %d\n", GetTickCount64() - firstStart, Wd, Ht,
            count);
    fflush(report);
    coreChecks();
    CHECK(rate_bytes(100, 50, 250) == 200.);
    CHECK(percent_ticks(2, 8) == 25.);
    CHECK(!quitting);
    CHECK(nv > 0 && desk.page_g == 0);
    CHECK(findProc(GetCurrentProcessId()) >= 0);
    int me = findProc(GetCurrentProcessId());
    fprintf(report, "Native inventory %d\n", nativeInventory);
    if (me >= 0) {
        CHECK(pr[me].start == created(GetCurrentProcess()) && pr[me].mem > 0);
        CHECK(!allowed(&pr[me]));
    }
    meters("initial");
    for (int n = 0; n < 12; n++) {
        housekeeping();
        Sleep(180);
    }
    fprintf(report,
            "samplers: CPU %.1f RAM %.2f GPU %.1f Disk %.2f Thermal %.1f battery %d active interfaces %d\n",
            busy, ramPct, sysGpu, diskPct, temp, nb, na);
    fflush(report);
    CHECK(busy >= 0 && ramTotal > 0);
    CHECK(pdReady);
    fprintf(report, "Source: %s\n", rawOn ? "direct performance data" : "PDH fallback");
    if (rawOn) {
        fprintf(report, "Counter lookup local=%d v2=%d\n", rawLocal, v2Active);
        RawFrame *last = &rawFrame[rawLast];
        CHECK(!rawDecode(last, sizeof(PERF_DATA_BLOCK) - 1, false, v2Active));
        CHECK(!rawDecode(last, ((PERF_DATA_BLOCK *)last->bytes)->TotalByteLength - 1, false, v2Active));
        CHECK(last->table[R_CPU].count > 0 && frequency > 0);
        CHECK(rawFind(&last->table[R_CPU], L"_Total") != NULL);
        CHECK(rawFind(&last->table[R_CPU], L"_NoSuchCore") == NULL);
        CHECK(cores[0] >= 0 && cores[0] <= 100);
        CHECK(!last->table[R_DISK].count || (diskPct >= 0 && drate >= 0 && dwrite >= 0));
        CHECK(!last->table[R_VRAM].count || (shared >= 0 && dedicated >= 0));
        fprintf(report, "GPU instances=%d disk lines=%d cores=%d MHz=%.0f\n", last->table[R_GPU].count,
                numDisks, last->table[R_CPU].count, frequency);
    }
    meters("sampled");
    each (i, PAGE_COUNT) {
        pageTo(i);
        metricsUI();
        paintGrid();
        fprintf(report, "page %d rows %d\n", i, nv);
        CHECK(!wcsstr(statline, L"Private RAM target") && !wcsstr(statline, L"Right-click for actions"));
        if (i == 3 && selected() && now >= noticeEnd)
            CHECK(wcsstr(statline, selected()->val[1] ? L"Review" : L"Windows Startup Apps"));
        if (i == 10)
            CHECK(!wcscmp(value(&rows[12], 1), L"config.ini") &&
                  wcsstr(value(&rows[12], 2), L"Taskmgr++.exe"));
        fflush(report);
        CHECK(ncol > 0 && nz > 0);
        if (i == 0)
            snapshot("processes.bmp");
        if (i == 1)
            snapshot("performance.bmp");
        if (i == STATISTICS) {
            snapshot("statistics.bmp");
            CHECK(reportRows() == 20 && !wcsstr(statline, L"target"));
            CHECK(wcsstr((W *)report_label(5).units_g.e, L"% of total") && wcsstr((W *)report_label(6).units_g.e, L"% of total"));
            CHECK(resident.valid && resident.priv && resident.total == resident.priv + resident.shareable);
            U sum = 0;
            each (k, MEM_CLASSES)
                sum += resident.bytes[k];
            CHECK(sum == resident.priv);
            CHECK(resident.bytes[MEM_PROCESSES] > 0 && resident.bytes[MEM_ROWS] > 0);
            CHECK(resident_point(reportState.captured_g / 1000, 0) == resident.priv && selfScale >= resident.priv);
            fprintf(report, "Statistics private=%.3f total=%.3f MiB\n", resident.priv / MIB,
                    resident.total / MIB);
            CHECK(hitAt(45, Ht - 1) == 16);
            CHECK(hitAt(sw + 3, 22) == 18);
            inputKey('O');
            paintGrid();
            CHECK(otherVisible() && !mapVisible() && other.valid);
            U otherSum = 0;
            each (g, O_COUNT) {
                fprintf(report, "Group %d %ls %llu KiB\n", g, (W *)report_label(70 + g).units_g.e, other.bytes[g] / 1024);
                otherSum += other.bytes[g];
            }
            CHECK(otherSum == resident.bytes[MEM_OTHER] && otherSum == other.total);
            CHECK(other.defaultBytes ==
                  other.bytes[O_BUSY] + other.bytes[O_MIXED] + other.bytes[O_FREE] + other.bytes[O_REGION]);
            CHECK(!other.canSum || other.busy + other.idle <= other.defaultBytes);
            CHECK(!other.canSum || other.busy == other.bySize[0] + other.bySize[1] + other.bySize[2]);
            fprintf(
                report,
                "Other live %llu KiB of private %llu KiB. Default %llu KiB. Segments %u walked=%d sum=%d\n",
                other.total / 1024, resident.priv / 1024, other.defaultBytes / 1024, other.regions,
                other.walked, other.canSum);
            fprintf(report, "Detail %ls / %ls\n", (W *)report_label(65).units_g.e, (W *)report_label(66).units_g.e);
            CHECK(reportRows() == 21);
            snapshot("other-private.bmp");
            U frozen = reportState.captured_g;
            paintGrid();
            CHECK(frozen == reportState.captured_g);
            inputKey(VK_F5);
            paintGrid();
            CHECK(otherVisible() && other.valid && !reportState.requested_g);
            inputKey(VK_ESCAPE);
            paintGrid();
            CHECK(!otherVisible() && !mapVisible());
            hit(18, false);
            paintGrid();
            CHECK(otherVisible() && other.valid);
            hit(16, false);
            paintGrid();
            CHECK(mapVisible() && mapCount > 0 && mapCount <= N(memoryMap));
            snapshot("memory-map.bmp");
            U privateSum = 0, shareableSum = 0;
            bool sorted = true;
            each (k, mapCount) {
                privateSum += memoryMap[k].priv;
                shareableSum += memoryMap[k].shareable;
                if (k > 0 && compareMap(&memoryMap[k - 1], &memoryMap[k]) > 0)
                    sorted = false;
            }
            CHECK(sorted && !reportState.view_g.private_only_g);
            CHECK(privateSum == resident.priv && shareableSum == resident.shareable);
            fprintf(report, "Map rows=%d private=%llu shareable=%llu total=%llu\n", mapCount, privateSum,
                    shareableSum, resident.total);
            U snap = reportState.captured_g;
            inputKey('S');
            paintGrid();
            CHECK(reportState.view_g.private_only_g && reportState.captured_g == snap);
            inputKey(VK_END);
            paintGrid();
            CHECK(reportState.offset_g == reportMax());
            inputKey(VK_HOME);
            paintGrid();
            CHECK(reportState.offset_g == 0);
            inputKey(VK_F5);
            CHECK(reportState.requested_g);
            paintGrid();
            CHECK(!reportState.requested_g && resident.valid && mapVisible());
            inputKey(VK_ESCAPE);
            paintGrid();
            CHECK(!mapVisible() && desk.page_g == STATISTICS);
            U beforeMini = reportState.captured_g;
            changeMini();
            paintGrid();
            CHECK(mini && reportState.captured_g == beforeMini);
            changeMini();
            paintGrid();
            int savedW = Wd, savedH = Ht;
            if (savedW >= 74 && savedH >= 17) {
                Wd = 74;
                Ht = 17;
                paintGrid();
                CHECK(hitAt(2, 15) == 32 && hitAt(2, 14) == 31);
                inputKey(VK_END);
                paintGrid();
                CHECK(reportState.offset_g > 0 && reportState.offset_g == reportMax());
                inputKey(VK_HOME);
                Wd = savedW;
                Ht = savedH;
                paintGrid();
            }
            inputKey(VK_RETURN);
            paintGrid();
            CHECK(desk.page_g == ABOUT && wcsstr((W *)report_label(36).units_g.e, APP_VERSION));
            inputKey(VK_RETURN);
            paintGrid();
            CHECK(desk.page_g == STATISTICS && !mapVisible());
            hit(12, false);
            bool statFound = false, aboutFound = false;
            each (k, book.count_g) {
                statFound |= opts[k].id == 31;
                aboutFound |= opts[k].id == 32;
            }
            CHECK(statFound && aboutFound);
            clearPopup();
        }
        if (i == ABOUT) {
            snapshot("about.bmp");
            licenseChecks();
        }
    }
    processSortChecks();
    memoryHeaderChecks();
    hit(5, false);
    CHECK(desk.frozen_g);
    int before = nv;
    buildRows();
    CHECK(before == nv);
    hit(5, false);
    hit(72, false);
    rebuildView();
    CHECK(desk.column_g == 2 && desk.descending_g);
    copy(query, L"__qa_non_existent_name_1234__");
    buildRows();
    CHECK(nv == 0);
    detailChecks();
    pageTo(0);
    hit(12, false);
    paintGrid();
    CHECK(overlay == PALETTE);
    clearPopup();
    inputKey(VK_F8);
    paintGrid();
    CHECK(mini && Ht == 4);
    int expand = hitAt(Wd - 7, 3);
    CHECK(expand == 6);
    hit(expand, false);
    paintGrid();
    CHECK(!mini);
    if (mini)
        changeMini();
    pageTo(0);
    paintGrid();
    CHECK(hitAt(Wd - 2, 0) == 3);
    CHECK(hitAt(2, 3) == 4);
    int oldWidth = sw;
    hit(4, false);
    paintGrid();
    CHECK(sw != oldWidth || Wd < 90);
    hit(4, false);
    hit(5, false);
    paintGrid();
    CHECK(desk.frozen_g);
    hit(5, false);
    startPopup(SEARCH, L"Search", -1, -1);
    copy(entry, L"checks.exe");
    choose();
    buildRows();
    CHECK(nv > 0);
    inputKey(VK_ESCAPE);
    buildRows();
    CHECK(!query[0]);
    pageTo(6);
    if (selected()) {
        menuOpen(MENU, -1, -1);
        action(A_SERVICE_RESTART);
        CHECK(overlay == CONFIRM);
        clearPopup();
    }
    pageTo(10);
    int mode = prefs.style_g;
    setOption(1);
    CHECK(prefs.style_g != mode);
    prefs.style_g = mode;
    pageTo(0);
    DWORD nobj = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    for (int cycle = 0; cycle < 15; cycle++) {
        changeMini();
        paintGrid();
        changeMini();
        paintGrid();
    }
    CHECK(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) <= nobj + 1);
    CHECK(schedule(100000000000ULL, 2) != 0 && next_delay(100000000000ULL) == 2000);
    CHECK(schedule(100000000001ULL, 0) != 0 && next_delay(100000000001ULL) == 250);
    meters("all-pages");
    popupChecks();
    dummyTest();
    groupChecks(false);
    groupChecks(true);
    monitorChecks();
    themeChecks();
    v2Checks();
    if (rawOn && rawLocal) {
        // Cross-check every object and field against the original table. Force
        // the startup fallback without writing to system or user settings.
        DWORD ids[R_FIELDS];
        each (i, R_FIELDS)
            ids[i] = rawKey[i].id[0];
        rawClose();
        W build[N(osBuild)];
        copy(build, osBuild);
        copy(osBuild, L"unknown");
        CHECK(!rawLocalIds());
        CHECK(rawInit() && !rawLocal);
        copy(osBuild, build);
        each (i, R_FIELDS) {
            fprintf(report, "Local field %d (%ls), index %lu\n", i, rawLabel[i], ids[i]);
            CHECK(rawMatches(i, ids[i]));
        }
        CHECK(rawOn && rawRead(&rawFrame[1], false));
    }
    if (rawOn) {
        // Simulate an incompatible provider. Production should switch to PDH.
        rawKey[R_GPU].count = 0;
        slowCounters();
        CHECK(!rawOn && q && !rawFrame[0].bytes && !rawFrame[1].bytes);
        Sleep(1100);
        now = GetTickCount64();
        slowCounters();
        CHECK(frequency > 0 && diskPct >= 0);
    }
    fprintf(report, "Failures: %d\n", errors);
    fclose(report);
    return errors ? 1 : 0;
}
