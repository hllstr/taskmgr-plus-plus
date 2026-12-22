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
static const W *noteLine(int i) {
    return i >= 0 && i < nbod && i < N(noteText) && noteText[i] ? noteText[i] : L"";
}
static const Option *visibleOption(int i) {
    if (i < 0 || i >= shownOpts || i >= N(mapOpts))
        return NULL;
    int index = mapOpts[i];
    return index >= 0 && index < no && index < optionCapacity ? &opts[index] : NULL;
}
gs_i32 note_size(gs_i32 i) {
    return (int)wcslen(noteLine(i));
}
gs_u16 note_unit(gs_i32 i, gs_i32 pos) {
    const W *s = noteLine(i);
    return pos >= 0 && (size_t)pos < wcslen(s) ? s[pos] : 0;
}
gs_i32 option_id(gs_i32 i) {
    const Option *o = visibleOption(i);
    return o ? o->id : A_DISMISS;
}
uint8_t option_unchecked(gs_i32 i) {
    return reduction.list && i >= REDUCE_ROWS && i - REDUCE_ROWS < reduction.count &&
           !reduction.list[i - REDUCE_ROWS].selected;
}
gs_i32 popup_units(sl_u16 out, gs_i32 i, gs_i32 start, gs_i32 units) {
    if (start < 0 || units < 0 || out.len <= 0)
        return 0;
    const Option *o = units ? NULL : visibleOption(i);
    const W *s = units ? noteLine(i) : i == -1 ? menuTitle : i == -2 ? entry : o ? o->text : L"";
    size_t n = wcslen(s);
    if ((size_t)start >= n || (size_t)units > n - start)
        return 0;
    return copyUnits(out, s + start, units ? (size_t)units : n - start);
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
    if (transient_status((sl_u16){(gs_u16 *)statline, N(statline)}, task.watching, overlay != 0,
                         now, noticeEnd, wideSpan(task.progress), wideSpan(notice), wideSpan(query), nv))
        return;
    Row *item = desk.page_g == 3 ? selected() : NULL;
    Footer_g data = {desk.page_g, nv, pids, threadcount, nm, refreshMs, span, graphmode,
                     item ? (int)item->val[1] : -1, eventKind, eventLevel, eventHours, eventOffset,
                     hwOffset, hwVisible, hwCount, reportOffset, Ht, reportRows(), desk.frozen_g, desk.hold_g != 0,
                     desk.detail_g >= 0, resident.valid && (!otherVisible() || other.valid), mapVisible(), otherVisible(),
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
    if (hidden || mini || overlay || desk.page_g == 1 || is_report(desk.page_g))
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
    PaintPlan_g plan = plan_paint(desk.page_g, Wd, Ht, desk.top_g, desk.sidebar_g, mini, overlay != 0, wheelPending,
                                  desk.detail_g, pressed, hot);
    if (plan.shift_g)
        shiftTable(plan.shift_g);
    wheelPending = false;
    if (plan.report_g)
        updateReport();
    sw = plan.next_g.sidebar_g;
    if (plan.hardware_g)
        buildHardware();
    writeStatus();
    Presentation_g state = {desk.page_g, mini, nv, desk.top_g, desk.cursor_g, ncol, desk.first_g, desk.detail_g, desk.column_g, desk.descending_g, hot,
                            graphmode, span, IsZoomed(win), sw, desk.frozen_g, desk.panel_g, (I)ramTotal, hwOffset,
                            hwCount, hwPlot, hwVisible, cpu_graph(), thermalColors, plan.button_g, now,
                            cpuZone >= 0 ? zonesACPI[cpuZone].current : -1, cpuZone >= 0, *query != 0,
                            highlights, heat, folds, reportOffset, reportRows(), selfScale, sampleTime / 1000,
                            mapVisible(), inspection.private_only_g, otherVisible()};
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
typedef struct {
    HDC dc;
    HFONT current;
    int spacing[1024];
} PaintSession;

uint8_t gdi_text(gs_u64 token, gs_i32 x, gs_i32 y, gs_u32 style, uint8_t bold, sl_u16 text) {
    PaintSession *p = (PaintSession *)(uintptr_t)token;
    if (style >= N(ink) || text.len <= 0 || text.len > N(p->spacing))
        return false;
    RECT clip = {x, y, x + (int)text.len * cw, y + ch};
    if (!RectVisible(p->dc, &clip))
        return false;
    HFONT desired = bold && strongFont ? strongFont : font;
    if (desired != p->current) {
        SelectObject(p->dc, desired);
        p->current = desired;
    }
    SetBkColor(p->dc, paper[style]);
    SetTextColor(p->dc, ink[style]);
    ExtTextOutW(p->dc, x, y + (ch - fontHeight) / 2, ETO_OPAQUE | ETO_CLIPPED, &clip,
                (const W *)text.data, (UINT)text.len, p->spacing);
    return true;
}
void gdi_rect(gs_u64 token, gs_i32 x, gs_i32 y, gs_i32 w, gs_i32 h, gs_u32 style) {
    PaintSession *p = (PaintSession *)(uintptr_t)token;
    if (style >= N(ink))
        return;
    RECT r = {x, y, x + w, y + h};
    SetDCBrushColor(p->dc, ink[style]);
    FillRect(p->dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}
static void drawWindow(HDC dc, PAINTSTRUCT ps) {
    if (!front || !font || !Wd || !Ht)
        return;
    PaintSession target;
    target.dc = dc;
    target.current = font;
    W text[N(target.spacing)];
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, OPAQUE);
    int firstCell = max(0, ps.rcPaint.left / cw);
    int last = min(Wd, (ps.rcPaint.right + cw - 1) / cw);
    each (i, last - firstCell)
        target.spacing[i] = cw;
    for (int y = max(0, ps.rcPaint.top / ch); y < min(Ht, (ps.rcPaint.bottom + ch - 1) / ch); y++) {
        RECT stripe = {firstCell * cw, y * ch, last * cw, (y + 1) * ch};
        if (last > firstCell && RectVisible(dc, &stripe))
            paint_strip((uintptr_t)&target, stripe.left, stripe.top, cw, ch,
                        (sl_u32){(gs_u32 *)(front + y * Wd + firstCell), last - firstCell},
                        (sl_u16){(gs_u16 *)text, N(text)});
    }
    SetBkColor(dc, paper[0]);
    RECT edge = {Wd * cw, 0, pxw, pxh};
    ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &edge, NULL, 0, NULL);
    edge = (RECT){0, Ht * ch, pxw, pxh};
    ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &edge, NULL, 0, NULL);
    SelectObject(dc, old);
}
static void paintWindow(void) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(win, &ps);
    drawWindow(dc, ps);
    EndPaint(win, &ps);
}
