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
void zone(gs_i64 x, gs_i64 y, gs_i64 w, gs_i64 h, gs_i64 id) {
    if (nz < N(zones))
        zones[nz++] = (Hit){(int)x, (int)y, (int)w, (int)h, (int)id};
}
void box(gs_i64 x, gs_i64 y, gs_i64 w, gs_i64 h, gs_i64 color) {
    clear_cells((sl_u32){(gs_u32 *)back, Wd * Ht}, Wd, x, y, w, h, color);
}
static void label(int x, int y, int w, int c, const W *t) {
    if (t)
        text_cells((sl_u32){(gs_u32 *)back, Wd * Ht}, Wd, x, y, w, c, (sl_u16){(gs_u16 *)t, wcslen(t)});
}
void draw_txt(gs_i64 x, gs_i64 y, gs_i64 w, gs_i64 c, sl_u8 t) {
    W s[2048];
    decodeText(s, N(s), t);
    label(x, y, w, c, s);
}
#include "device_info.h"
#include "performance.h"
gs_i64 datum(gs_i64 k) {
    switch (k) {
    case 0:
        return page;
    case 1:
        return mini;
    case 2:
        return nv;
    case 3:
        return top;
    case 4:
        return cur;
    case 5:
        return ncol;
    case 6:
        return first;
    case 7:
        return detail;
    case 8:
        return sortcol;
    case 9:
        return desc;
    case 10:
        return hot;
    case 11:
        return graphmode;
    case 12:
        return span;
    case 13:
        return IsZoomed(win);
    case 14:
        return sw;
    case 15:
        return freeze;
    case 17:
        return panel;
    case 18:
        return (I)ramTotal;
    case 19:
        return hwOffset;
    case 20:
        return hwCount;
    case 21:
        return hwPlot;
    case 22:
        return hwVisible;
    case 23:
        return cpuZone >= 0 && graphZone == cpuZone;
    case 24:
        return thermalColors;
    default:
        return 0;
    }
}
gs_i64 metric(gs_i64 k) {
    return k < 8 ? counters[k] : 0;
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
static int statusLevel(int which, int col, const W *s) {
    return status_level(which, col, (sl_u16){(gs_u16 *)s, wcslen(s)});
}
void field(gs_i64 x, gs_i64 y, gs_i64 w, gs_i64 style, gs_i64 row, gs_i64 col) {
    const W *t = L"";
    W tmp[900] = {0};
    if (row == -24) {
        if (!wcscmp(memoryUsed, NA) || counters[1] < 0)
            t = NA;
        else {
            int length = (int)(wcslen(memoryUsed) + wcslen(metricval[1]));
            fmt(tmp, length + 3 < w ? L"%ls (%ls)" : L"%ls %ls", memoryUsed, metricval[1]);
            t = tmp;
        }
    } else if (row == -23) {
        if (cpuZone >= 0) {
            if (w >= 11 && zonesACPI[cpuZone].current >= 0) {
                fmt(tmp, L"ACPI ~%.0f°C", zonesACPI[cpuZone].current);
                t = tmp;
            } else
                t = cpuEstimate();
        }
    } else if (row == -1)
        t = metricval[col];
    else if (row == -2) {
        t = col == 3 ? emptymessage : col == 1 ? summary[7] : statline;
    } else if (row <= -19 && row >= -22) {
        t = hwString(-19 - row, col);
        if (thermalColors && col >= 0 && col < hwCount && (row == -20 || row == -22)) {
            int tone = hwRows[col].side[row == -22].tone;
            if (tone)
                style = (style == 8 ? 32 : 24) + tone;
        }
    } else if (row == -4) {
        t = summary[col];
        if (col == 0 && thermalColors && cpuZone >= 0) {
            int tone = temperatureTone(zonesACPI[cpuZone].current);
            if (tone) {
                // Tint only the estimate prefix. Clock and core counts stay neutral.
                label((int)x, (int)y, (int)w, (int)style, t);
                label((int)x, (int)y, (int)w, (style == 20 ? 36 : 32) + tone, cpuEstimate());
                return;
            }
        }
    } else if (row == -5)
        t = cols[col];
    else if (row == -6 && col >= 0 && col < N(selfText))
        t = selfText[col];
    else if (row == -7 && col >= 0 && col < MEM_CLASSES)
        t = memoryLabels[col];
    else if (row == -8 && col >= 0 && col < N(activityLabels))
        t = activityLabels[col];
    else if (row <= -13 && row >= -18) {
        otherValue(tmp, N(tmp), col, -13 - row);
        t = tmp;
    } else if (row <= -9 && row >= -12) {
        mapValue(tmp, N(tmp), col, -9 - row);
        t = tmp;
    } else if (row >= 0) {
        int i = viewRow(row);
        if (i <= -100) { /* exits never resolve to a live Record */
            int dead = exitIndex(i);
            if (!col) {
                if (dead >= 0 && exits[dead].until > now) {
                    fmt(tmp, L"- %ls", exits[dead].name);
                    t = tmp;
                    style = 62;
                } else
                    t = L"  Exited";
            } else if (col == 1 && dead >= 0) {
                if (!page)
                    t = L"Exited";
                else {
                    fmt(tmp, L"%lu", exits[dead].pid);
                    t = tmp;
                }
                style = 62;
            }
        } else if (i < 0) {
            int g = -1 - i;
            const W *s[] = {L"Apps", L"Background processes", L"Windows processes"};
            fmt(tmp, L"%lc %ls (%d)", (folds & (1 << g)) && !query[0] ? L'›' : L'⌄', s[g], ngroup[g]);
            t = tmp;
        } else {
            Row *r = rows + i;
            t = value(r, (int)col);
            if (col && (style == 0 || style == 4 || style == 12)) {
                int level = thermalColors && col == 1 && r->valueTone ? r->valueTone
                                                                      : statusLevel(page, (int)col, t);
                style = cell_tint(style, level, false);
            }
            if (!col && (page == 0 || page == 5)) {
                bool marked = has(marks, nm, r->key) >= 0;
                bool expanded = r->child < 0 && (*query || has(collapsed, ncollapsed, r->key) >= 0);
                int flash = highlights && !marked ? r->flash : 0;
                if (flash)
                    style = cell_tint(style, flash, true);
                Words_g prefix = row_prefix(marked, r->child, expanded, flash);
                fmt(tmp, L"%ls%ls%.400ls", (W *)prefix.units_g.e, r->pin ? L"* " : L"", t);
                t = tmp;
            }
        }
    }
    label((int)x, (int)y, (int)w, (int)style, t);
}
static int mapOpts[MAXR + REDUCE_ROWS], shownOpts;
static void findOptions(void) {
    shownOpts = 0;
    each (i, no)
        if (overlay != PALETTE || !entry[0] ||
            FindStringOrdinal(FIND_FROMSTART, opts[i].text, -1, entry, -1, TRUE) >= 0)
            mapOpts[shownOpts++] = i;
    choice = CLAMP(choice, 0, max(0, shownOpts - 1));
}
// Wrap license prose at word boundaries. Process paths and command lines
// keep their exact character positions, including spaces.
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
void popup_text(gs_i32 x, gs_i32 y, gs_i32 width, gs_i32 color, gs_i32 i, gs_i32 start, gs_i32 units) {
    if (units) {
        W line[81];
        lstrcpynW(line, noteText[i] + start, min(units + 1, N(line)));
        label(x, y, width, color, line);
    } else {
        const W *s = i == -1 ? menuTitle : i == -2 ? entry : opts[mapOpts[i]].text;
        label(x, y, width, color, s + start);
    }
}
static void popupGrid(void) {
    findOptions();
    nz = 0;
    Popup_g p = {overlay, Wd, Ht, ox, oy, no, shownOpts, choice, baseopt, nbod, noteOffset, (int)wcslen(entry),
                 licenseText != NULL, task.force, task.retry, task.adminReview,
                 lastReduction.failed || lastReduction.skipped || lastReduction.stopped,
                 reduction.result.selected != 0};
    PopupView_g v = draw_popup(p);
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
    box(0, 0, Wd, Ht, 0);
    if (plan.report_g)
        updateReport();
    sw = plan.next_g.sidebar_g;
    if (plan.hardware_g)
        buildHardware();
    writeStatus();
    render_grid(Wd, Ht);
    if (overlay)
        popupGrid();
    if (plan.button_g) {
        int x = Wd - 15 + (plan.button_g - 1) * 5;
        box(x, 0, 5, 1, 4);
        label(x + 2, 0, 1, 4, pressed == 1 ? L"─" : pressed == 2 ? L"□" : L"×");
    }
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
