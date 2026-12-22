// SPDX-License-Identifier: GPL-3.0-only
// Use an otherwise normal local process, without actions on other apps.
// The diagnostic includes its own counters. Compare resident totals separately.
// Match the offscreen DIB used by checks.exe, without writing any screenshots.
static void labDraw(void) {
    HDC ref = GetDC(win), dc = CreateCompatibleDC(ref);
    void *bits;
    BITMAPINFO bm = {0};
    bm.bmiHeader = (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), pxw, -pxh, 1, 32, BI_RGB};
    HBITMAP b = CreateDIBSection(dc, &bm, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ old = b ? SelectObject(dc, b) : NULL;
    labStep("GDI / create DIB");
    if (old) {
        PAINTSTRUCT ps = {0};
        ps.rcPaint = (RECT){0, 0, pxw, pxh};
        drawWindow(dc, ps);
        GdiFlush();
        labStep(desk.page_g == 0   ? "drawWindow / Processes"
                : desk.page_g == 1 ? "drawWindow / Performance"
                            : "drawWindow / Statistics");
        SelectObject(dc, old);
    } else
        labErrors++;
    if (b)
        DeleteObject(b);
    DeleteDC(dc);
    ReleaseDC(win, ref);
    labStep("GDI / release DIB");
}
static int labMeasure(FILE *out, const char *scenario) {
    pageTo(STATISTICS);
    metricsUI();
    paintGrid();
    labStep("Statistics");
    inspectView(18);
    paintGrid();
    U n = 0;
    for (unsigned i = 0; i < labSlots; i++)
        n += labInfo[i].bytes;
    fprintf(
        out,
        "# %s raw=%d local=%d v2=%d steps=%u errors=%u ok=%d priv=%llu other=%llu heap=%llu active=%llu "
        "sum=%llu free=%llu processes=%d\n",
        scenario, rawOn, rawLocal, v2Active, labSteps, labErrors, other.canSum, resident.priv, other.total,
        other.defaultBytes, other.busy, n, other.idle, count);
    for (unsigned i = 0; i < labSlots; i++) {
        LabStat *s = labInfo + i;
        if (s->bytes || s->all)
            fprintf(out, "%s,%s,%llu,%d,%llu,%llu\n", scenario, s->name, s->bytes, s->count, s->lg, s->all);
    }
    fflush(out);
    inspectView(18);
    return !other.canSum || n != other.busy || !other.valid || labErrors;
}
static int labScenario(void) {
    FILE *f = fopen("profile.csv", "w");
    if (!f)
        return 3;
    fprintf(f, "scenario,interval,other_busy_bytes,blocks,largest_part,all_heap_busy\n");
    labStep("diagnostic I/O");
    for (int i = 0; i < 12; i++) {
        housekeeping();
        Sleep(180);
    }
    int errors = labMeasure(f, "cold");
    static const char *const phases[PAGE_COUNT] = {
        "Processes",   "Performance", "App history", "startupData", "users",      "Details", "services",
        "connections", "System info", "events",      "settings",    "Statistics", "About"};
    for (int i = 0; i < PAGE_COUNT; i++) {
        pageTo(i);
        labStep(phases[i]);
        metricsUI();
        paintGrid();
        labStep("page drawing");
        if (i == 0 || i == 1 || i == STATISTICS)
            labDraw();
    }
    pageTo(0);
    labStep("Processes");
    for (int i = 0; i < 22; i++) {
        housekeeping();
        Sleep(50);
    }
    errors += labMeasure(f, "visited");
    pageTo(0);
    labStep("Processes");
    for (int i = 0; i < 25; i++) {
        housekeeping();
        Sleep(200);
    }
    errors += labMeasure(f, "settled");
    fclose(f);
    return errors != 0;
}
