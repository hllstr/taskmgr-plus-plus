// SPDX-License-Identifier: GPL-3.0-only
// Cell renderer. Retain two character grids; GDI paints one clipped strip at a time.
typedef struct {
    W u;
    unsigned short c;
} Glyph;
typedef struct {
    int x, y, w, h, id;
} Hit;
static Glyph *front, *back;
static Hit zones[4096];
static int nz;
#include "self.h"

static int hitAt(int x, int y) {
    ABI_SIZE(Hit, Region);
    ABI_FIELD(Hit, Region, id);
    return hit_test(SLICE(Region, zones, nz), x, y);
}
gs_i32 utf16_into(sl_u16 out, sl_u8 source) {
    if (!out.len || !source.len)
        return 0;
    return MultiByteToWideChar(CP_UTF8, 0, (const char *)source.data, (int)source.len, (W *)out.data, (int)out.len);
}
static int copyUnits(sl_u16 dst, const W *src, size_t count) {
    size_t n = min((size_t)dst.len, count);
    if (n)
        memcpy(dst.data, src, n * sizeof(W));
    return (int)n;
}
#include "device_info.h"
#include "performance.h"
gs_i64 cpu_graph(void) {
    return cpuZone >= 0 && graphZone == cpuZone;
}
gs_i64 metric(gs_i64 k) {
    return (U)k < N(counters) ? counters[k] : 0;
}
static W memoryUsed[32];
void publish_metric(gs_i32 k, gs_i32 value, Words_g title, Words_g description) {
    if ((unsigned)k >= N(counters))
        return;
    counters[k] = value;
    copy(metricval[k], (W *)title.units_g.e);
    copy(summary[k], (W *)description.units_g.e);
}
static void metricsUI(void) {
    Dashboard_g data = {now / 1000, busy, ramPct, sysGpu, diskPct, netRx, netTx, netPeak,
                        power.BatteryLifePercent, power.ACLineStatus, nb, nphysical, sys.dwNumberOfProcessors,
                        pids, threadcount, knownZones, temp, frequency, ramUsed, ramTotal, drate, dwrite,
                        cpuZone >= 0};
    Words_g size = update_dashboard(data, nativeText(display), nativeText(cpuEstimate()),
                                   nativeText(cpuZone >= 0 ? zoneLeaf(zonesACPI[cpuZone].name) : NULL));
    copy(memoryUsed, (W *)size.units_g.e);
}
// Only state columns can carry a status. A process name is always plain text.
gs_i32 caption(gs_i32 row, gs_i32 col, sl_u16 out) {
    const W *s = L"";
    switch (row) {
    case -24: s = memoryUsed; break;
    case -23: s = cpuEstimate(); break;
    case -1: if ((unsigned)col < N(metricval)) s = metricval[col]; break;
    case -2: s = col == 3 ? emptymessage : col == 1 ? summary[7] : statline; break;
    case -4: if ((unsigned)col < N(summary)) s = summary[col]; break;
    case -5: if ((unsigned)col < ncol) s = cols[col]; break;
    }
    return copyUnits(out, s, wcslen(s));
}
#ifdef QA
static int statusLevel(int which, int col, const W *s) {
    return status_level(which, col, wideSpan(s));
}
#endif
static int mapOpts[MAXR + REDUCE_ROWS], shownOpts;
static void findOptions(void) {
    shownOpts = 0;
    each (i, no)
        if (overlay != PALETTE || !entry[0] ||
            FindStringOrdinal(FIND_FROMSTART, opts[i].text, -1, entry, -1, TRUE) >= 0)
            mapOpts[shownOpts++] = i;
    choice = CLAMP(choice, 0, max(0, shownOpts - 1));
}
// Borrow native strings for one frame. Goose selects the visible spans.
gs_i32 note_size(gs_i32 i) {
    return (int)wcslen(noteText[i]);
}
gs_u16 note_unit(gs_i32 i, gs_i32 pos) {
    return noteText[i][pos];
}
gs_i32 option_id(gs_i32 i) {
    return opts[mapOpts[i]].id;
}
uint8_t option_unchecked(gs_i32 i) {
    return i >= REDUCE_ROWS && !reduction.list[i - REDUCE_ROWS].selected;
}
gs_i32 popup_units(sl_u16 out, gs_i32 i, gs_i32 start, gs_i32 units) {
    if (start < 0 || units < 0)
        return 0;
    if (units)
        return i >= 0 && i < nbod ? copyUnits(out, noteText[i] + start, units) : 0;
    const W *s = i == -1 ? menuTitle : i == -2 ? entry :
                 i >= 0 && i < shownOpts ? opts[mapOpts[i]].text : L"";
    size_t n = wcslen(s);
    return (size_t)start < n ? copyUnits(out, s + start, n - start) : 0;
}
static void popupGrid(void) {
    findOptions();
    nz = 0;
    Popup_g p = {overlay, Wd, Ht, ox, oy, no, shownOpts, choice, baseopt, nbod, noteOffset, (int)wcslen(entry),
                 licenseText != NULL, task.force, task.retry, task.adminReview,
                 lastReduction.failed || lastReduction.skipped || lastReduction.stopped,
                 reduction.result.selected != 0};
    PopupView_g v = draw_popup(p, (sl_u32){(gs_u32 *)back, Wd * Ht}, SLICE(Region, zones, N(zones)), &nz);
    ow = v.width_g;
    oh = v.height_g;
    onscreen = v.lines_g;
    baseopt = v.first_g;
    notePage = v.page_g;
    noteLimit = v.limit_g;
    noteOffset = v.scroll_g;
}
static void writeStatus(void) {
    if (task.watching && !overlay) {
        copy(statline, task.progress);
        return;
    }
    if (now < noticeEnd) {
        copy(statline, notice);
        return;
    }
    if (query[0]) {
        fmt(statline, L"Filter  %.110ls    /    %d rows    Esc  Clear", query, nv);
        return;
    }
    Row *item = page == 3 ? selected() : NULL;
    Footer_g data = {page, nv, pids, threadcount, nm, refreshMs, span, graphmode,
                     item ? (int)item->val[1] : -1, eventKind, eventLevel, eventHours, eventOffset,
                     hwOffset, hwVisible, hwCount, reportOffset, Ht, reportRows(), freeze, holdUntil != 0,
                     detail >= 0, resident.valid && (!otherOpen || other.valid), mapOpen, otherOpen,
                     reportMax() > 0};
    Words_g line = status_text(data, nativeText(metricval[7]));
    copy(statline, (W *)line.units_g.e);
}
#ifdef BENCH
static RECT testArea;
static HDC testTarget;
static RECT testRows[400];
#endif
static bool wheelPending;
// Reuse only the previous viewport. Header, scrollbar and sidebar are stationary.
// The normal cell diff still repaints any sampled values that changed mid-scroll.
static void shiftTable(int delta) {
    if (hidden || mini || overlay || page == 1 || onReport())
        return;
    Scroll_g shift = scroll_plan(delta, Wd, Ht, sw);
    if (!shift.kept_g)
        return;
#ifdef BENCH
    int src = shift.src_g, dst = shift.dst_g, kept = shift.kept_g, cells = shift.width_g;
    if (!testTarget || !BitBlt(testTarget, sw * cw, dst * ch, cells * cw, kept * ch, testTarget, sw * cw,
                               src * ch, SRCCOPY))
        return;
#else
    RECT area = {sw * cw, 4 * ch, (Wd - 1) * cw, (Ht - 2) * ch};
    if (!IsWindowVisible(win) || GetUpdateRect(win, NULL, FALSE))
        return;
    if (ScrollWindowEx(win, 0, -delta * ch, &area, &area, NULL, NULL, SW_INVALIDATE) == ERROR)
        return;
#endif
    reuse_rows((sl_u32){(gs_u32 *)front, Wd * Ht}, Wd, sw, shift);
}
void invalidate_cells(gs_i32 l, gs_i32 y, gs_i32 r) {
    RECT rc = {l * cw, y * ch, r * cw, (y + 1) * ch};
    InvalidateRect(win, &rc, FALSE);
#ifdef BENCH
    UnionRect(&testArea, &testArea, &rc);
    UnionRect(&testRows[y], &testRows[y], &rc);
#endif
}
static void paintGrid(void) {
    if (!ready || hidden || !back || !front || !Wd || !Ht)
        return;
    changed = false;
    nz = 0;
    PaintPlan_g plan = plan_paint(page, Wd, Ht, top, collapse, mini, overlay != 0, wheelPending,
                                  detail, pressed, hot);
    if (plan.shift_g)
        shiftTable(plan.shift_g);
    wheelPending = false;
    if (plan.report_g)
        updateReport();
    sw = plan.next_g.sidebar_g;
    if (plan.hardware_g)
        buildHardware();
    writeStatus();
    Presentation_g state = {page, mini, nv, top, cur, ncol, first, detail, sortcol, desc, hot,
                            graphmode, span, IsZoomed(win), sw, freeze, panel, (I)ramTotal, hwOffset,
                            hwCount, hwPlot, hwVisible, cpu_graph(), thermalColors, plan.button_g, now,
                            cpuZone >= 0 ? zonesACPI[cpuZone].current : -1, cpuZone >= 0, *query != 0,
                            highlights, heat, folds, reportOffset, reportRows(), selfScale, sampleTime / 1000,
                            mapOpen, mapPrivate, otherOpen};
    nz = render_grid(Wd, Ht, (sl_u32){(gs_u32 *)back, Wd * Ht}, SLICE(Region, zones, N(zones)), state,
                     RECORDS, INTS(views, nv), (sl_u16){(gs_u16 *)arena, used}, INTS(widths, ncol),
                     KEYS(marks, nm), KEYS(collapsed, ncollapsed), DEPARTED, INTS(ngroup, N(ngroup)),
                     (Details_g *)&detailView, (ResidentBytes_g *)&resident, (HeapBreakdown_g *)&other,
                     SLICE(ModuleBytes, memoryMap, mapCount));
    if (overlay)
        popupGrid();
    Glyph *t = front;
    front = back;
    back = t;
    _Static_assert(sizeof(Glyph) == sizeof(gs_u32), "Grid stride");
    dirty_grid((sl_u32){(gs_u32 *)front, Wd * Ht}, (sl_u32){(gs_u32 *)back, Wd * Ht}, Wd, Ht);
}
static void pixels(HDC dc, int x, int y, int w, int h, COLORREF color) {
    RECT r = {x, y, x + w, y + h};
    SetDCBrushColor(dc, color);
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}
static bool customChar(W u) {
    return (u >= 0x2581 && u <= 0x2588) || (u >= 0x2800 && u < 0x2900) || u == L'▰' || u == L'⌄' ||
           u == L'▪' || u == L'▏' || u == L'▬';
}
static void symbol(HDC dc, int x, int y, W u, COLORREF color) {
    if (u == L'▬') {
        pixels(dc, x, y + ch / 3, cw, max(2, ch / 3), color);
    } else if (u >= 0x2581 && u <= 0x2588) {
        int hh = ((u - 0x2580) * ch + 4) / 8;
        pixels(dc, x, y + ch - hh, max(1, cw - 1), hh, color);
    } else if (u >= 0x2800 && u < 0x2900) {
        int mask[] = {1, 2, 4, 64, 8, 16, 32, 128}, q = max(1, cw / 4);
        each (j, 8)
            if ((u - 0x2800) & mask[j])
                pixels(dc, x + cw / 5 + (j / 4) * cw / 2, y + ch / 10 + (j % 4) * ch / 4, q, q, color);
    } else if (u == L'▰') {
        int size = max(1, cw / 4);
        each (j, 3)
            pixels(dc, x + j * (size + 1), y + ch * 3 / 4 - (j + 1) * ch / 6, size, (j + 1) * ch / 6,
                   color);
    } else if (u == L'⌄') {
        for (int i = 0; i < 3; i++)
            pixels(dc, x + cw / 2 - 3 + i, y + ch / 2 - 1 + i, 7 - i * 2, 1, color);
    } else if (u == L'▪')
        pixels(dc, x + 1, y + ch / 2 - cw / 3, cw - 2, cw - 2, color);
    else
        pixels(dc, x, y + 2, max(1, cw / 4), ch - 4, color);
}
static void drawWindow(HDC dc, PAINTSTRUCT ps) {
    if (front && font && Wd && Ht) {
        HGDIOBJ old = SelectObject(dc, font);
        HFONT activeFont = font;
        SetBkMode(dc, OPAQUE);
        int d[1024];
        W s[1024];
        each (i, Wd)
            d[i] = cw;
        const int firstCell = max(0, ps.rcPaint.left / cw),
                  last = min(Wd, (ps.rcPaint.right + cw - 1) / cw);
        for (int y = max(0, ps.rcPaint.top / ch); y < min(Ht, (ps.rcPaint.bottom + ch - 1) / ch); y++) {
            RECT stripe = {firstCell * cw, y * ch, last * cw, (y + 1) * ch};
            if (!RectVisible(dc, &stripe))
                continue;
            Glyph *a = front + y * Wd;
            int from = firstCell;
            int to = last;
            while (from < to) {
                int c = a[from].c, j = from;
                bool hasSymbols = false;
                while (j < to && a[j].c == c) {
                    W u = a[j].u;
                    if (customChar(u)) {
                        hasSymbols = true;
                        u = L' ';
                    }
                    s[j - from] = u;
                    j++;
                }
                RECT r = {from * cw, y * ch, j * cw, (y + 1) * ch};
                if (!RectVisible(dc, &r)) {
                    from = j;
                    continue;
                }
                bool emph =
                    c == 3 || c == 9 || c == 14 || c == 17 || (c >= 32 && c <= 39) || c == 58 || c == 59;
                HFONT desired = (emph && strongFont) ? strongFont : font;
                if (desired != activeFont) {
                    SelectObject(dc, desired);
                    activeFont = desired;
                }
                SetBkColor(dc, paper[c]);
                SetTextColor(dc, ink[c]);
                ExtTextOutW(dc, r.left, r.top + (ch - fontHeight) / 2, ETO_OPAQUE | ETO_CLIPPED, &r, s,
                            j - from, d);
                if (hasSymbols)
                    for (int k = from; k < j; k++)
                        if (customChar(a[k].u))
                            symbol(dc, k * cw, r.top, a[k].u, ink[c]);
                from = j;
            }
        }
        SetBkColor(dc, paper[0]);
        RECT edge = {Wd * cw, 0, pxw, pxh};
        ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &edge, NULL, 0, NULL);
        edge = (RECT){0, Ht * ch, pxw, pxh};
        ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &edge, NULL, 0, NULL);
        SelectObject(dc, old);
    }
}
static void paintWindow(void) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(win, &ps);
    drawWindow(dc, ps);
    EndPaint(win, &ps);
}
