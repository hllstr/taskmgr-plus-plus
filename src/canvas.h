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
    for (int i = nz - 1; i >= 0; i--) {
        Hit *r = zones + i;
        if (x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h)
            return r->id;
    }
    return 0;
}
void zone(gs_i64 x, gs_i64 y, gs_i64 w, gs_i64 h, gs_i64 id) {
    if (nz < N(zones))
        zones[nz++] = (Hit){(int)x, (int)y, (int)w, (int)h, (int)id};
}
void box(gs_i64 x, gs_i64 y, gs_i64 w, gs_i64 h, gs_i64 color) {
    for (int j = max(0, y); j < min(Ht, y + h); j++)
        for (int i = max(x, 0); i < min(Wd, x + w); i++)
            back[j * Wd + i] = (Glyph){L' ', (unsigned short)color};
}
static void label(int x, int y, int w, int c, const W *t) {
    if (y < 0 || y >= Ht || x >= Wd || !t || w <= 0)
        return;
    int end = min(x + w, Wd);
    while (x < end && *t) {
        W u = *t++;
        if (u < 32 || u == 127)
            u = ' ';
        if (x >= 0)
            back[y * Wd + x] = (Glyph){u, (unsigned short)c};
        x++;
    }
    if (*t && x > 1 && w > 3)
        back[y * Wd + x - 1] = (Glyph){L'…', (unsigned short)c};
}
void draw_txt(gs_i64 x, gs_i64 y, gs_i64 w, gs_i64 c, sl_u8 t) {
    W s[2048];
    int n = MultiByteToWideChar(CP_UTF8, 0, (LPCCH)t.data, (int)t.len, s, N(s) - 1);
    s[n] = 0;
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
static void metricsUI(void) {
    W a[60], b[60];
    U secs = now / 1000;
    double values[] = {busy,
                       ramPct,
                       sysGpu,
                       diskPct,
                       netRx >= 0 ? 100. * max(netRx, netTx) / netPeak : -1,
                       power.BatteryLifePercent <= 100 ? power.BatteryLifePercent : -1,
                       temp,
                       -1};
    each (i, 8) {
        counters[i] = (int)CLAMP(values[i] + .5, 0., 100.);
        if (values[i] < 0) {
            counters[i] = -1;
            copy(metricval[i], NA);
        } else
            fmt(metricval[i], L"%.0f%%", values[i]);
    }
    if (netRx >= 0) {
        RATE(a, netRx + netTx);
        copy(metricval[4], a);
    }
    if (temp >= 0)
        fmt(metricval[6], cpuZone >= 0 ? L"%.0f °C" : L"%.1f °C", temp);
    fmt(metricval[7], L"%llud %02llu:%02llu:%02llu", secs / 86400, secs / 3600 % 24, secs / 60 % 60,
        secs % 60);
    fmt(summary[0], L"%d cores    %lu logical processors", nphysical, sys.dwNumberOfProcessors);
    HR(a, ramUsed);
    if (ramTotal <= 0 || ramUsed < 0)
        copy(memoryUsed, NA);
    else if (ramUsed < 1073741824.)
        fmt(memoryUsed, L"%.0f MB", ramUsed / 1048576.);
    else
        copy(memoryUsed, a);
    HR(b, ramTotal);
    fmt(summary[1], L"%ls / %ls", a, b);
    copy(summary[2], display);
    RATE(a, drate);
    RATE(b, dwrite);
    fmt(summary[3], L"R %ls    W %ls", a, b);
    RATE(a, netRx);
    RATE(b, netTx);
    fmt(summary[4], L"↓ %ls    ↑ %ls", a, b);
    fmt(summary[5], L"%ls    %d packs",
        power.ACLineStatus == 1   ? L"AC power"
        : power.ACLineStatus == 0 ? L"On battery"
                                  : NA,
        nb);
    copy(summary[6], L"ACPI thermal zones");
    fmt(summary[7], L"%lu processes   %d threads", pids, threadcount);
    if (frequency > 0)
        fmt(summary[0], L"%.2f GHz    %d cores    %lu logical", frequency / 1000, nphysical,
            sys.dwNumberOfProcessors);
    if (cpuZone >= 0) {
        if (frequency > 0)
            fmt(summary[0], L"%ls ACPI est.   %.2f GHz   %dC / %luT", cpuEstimate(), frequency / 1000.,
                nphysical, sys.dwNumberOfProcessors);
        else
            fmt(summary[0], L"%ls ACPI est.   %d cores   %lu logical", cpuEstimate(), nphysical,
                sys.dwNumberOfProcessors);
        fmt(summary[6], L"CPU estimate    /    ACPI %ls", zoneLeaf(zonesACPI[cpuZone].name));
    } else if (knownZones)
        fmt(summary[6], L"ACPI thermal zone    /    %d detected", knownZones);
}
// Only state columns can carry a status. A process name is always plain text.
static int statusLevel(int which, int col, const W *s) {
    if (!*s)
        return -1;
    if (!wcscmp(s, NA) || !wcscmp(s, L"…"))
        return 0;
    if (which == 0 && col == 1)
        return !wcscmp(s, L"Not responding") ? 3 : 0;
    if (which == 3 && col == 1)
        return !wcscmp(s, L"Enabled") ? 1 : 0;
    if (which == 4 && col == 2)
        return !wcscmp(s, L"Active") ? 1 : 0;
    if (which == 6 && col == 1) {
        if (!wcscmp(s, L"Running"))
            return 1;
        return !wcscmp(s, L"Stopped") || !wcscmp(s, L"Unknown") ? 0 : 2;
    }
    if (which == 7 && col == 5)
        return !wcscmp(s, L"Established") ? 1 : 0;
    if (which == 9 && col == 1) {
        if (!wcscmp(s, L"Warning"))
            return 2;
        if (!wcscmp(s, L"Critical") || !wcscmp(s, L"Error"))
            return 3;
        return 0;
    }
    if (which == 10 && col == 1 && (!wcscmp(s, L"On") || !wcscmp(s, L"ETW active")))
        return 1;
    return -1;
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
                if (level >= 0)
                    style = style == 4 ? 28 + level : style == 12 ? 48 + level : level ? 24 + level : 11;
            }
            if (!col && (page == 0 || page == 5)) {
                const W *prefix =
                    has(marks, nm, r->key) >= 0 ? L"▪ "
                    : r->child < 0 ? ((has(collapsed, ncollapsed, r->key) >= 0 || *query) ? L"⌄ " : L"› ")
                    : r->child     ? L"   └ "
                                   : L"  ";
                if (r->flash && highlights && has(marks, nm, r->key) < 0) {
                    if (style == 0)
                        style = 59 + r->flash;
                    else if (style == 4)
                        style = 28 + r->flash;
                    else if (style == 12)
                        style = 48 + r->flash;
                    if (r->child >= 0)
                        prefix = r->flash == 1 ? L"+ " : L"! ";
                    else
                        prefix = r->flash == 1 ? L"+› " : L"!› ";
                }
                fmt(tmp, L"%ls%ls%.400ls", prefix, r->pin ? L"* " : L"", t);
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
static int noteChunk(const W *s, int left, int width) {
    if (left <= width)
        return left;
    if (licenseText)
        for (int i = width; i > width / 2; i--)
            if (s[i - 1] == L' ')
                return i;
    return width;
}
static void popupGrid(void) {
    findOptions();
    nz = 0;
    bool edit = overlay == PALETTE || overlay == RUN || overlay == SEARCH;
    int width = min(Wd - 4, overlay == MENU ? 38 : overlay == PALETTE ? 52 : licenseText ? 84 : 78);
    int wrap = max(1, width - 4), totalLines = 0;
    int lengths[N(noteText)];
    each (i, nbod) {
        lengths[i] = (int)wcslen(noteText[i]);
        if (!licenseText)
            totalLines += (lengths[i] + wrap - 1) / wrap;
        else
            for (int j = 0; j < lengths[i]; j += noteChunk(noteText[i] + j, lengths[i] - j, wrap))
                totalLines++;
    }
    notePage = min(totalLines, max(1, Ht - 6 - min(4, no)));
    noteLimit = totalLines - notePage;
    noteOffset = CLAMP(noteOffset, 0, noteLimit);
    int notes = notePage;
    int linesMax = max(1, Ht - 6 - notes - edit);
    onscreen = min(linesMax, max(edit ? 0 : 1, shownOpts));
    if (choice < baseopt)
        baseopt = choice;
    if (choice >= baseopt + onscreen)
        baseopt = choice - onscreen + 1;
    baseopt = CLAMP(baseopt, 0, max(0, shownOpts - onscreen));
    int height = 3 + notes + edit + onscreen;
    int x = ox < 0 ? (Wd - width) / 2 : CLAMP(ox, 0, Wd - width),
        y = oy < 0 ? max(1, (Ht - height) / 2) : CLAMP(oy, 1, Ht - height);
    ow = width;
    oh = height;
    box(x, y, width, height, 10);
    zone(x, y, width, height, 991);
    bool destructive = overlay == TASK_REVIEW && (task.force || task.retry);
    int titleStyle = destructive ? 59 : overlay == CONFIRM ? 58 : 3;
    if (overlay == REDUCE_REVIEW || overlay == TASK_RESULT || (overlay == TASK_REVIEW && task.adminReview && !task.force))
        titleStyle = 58;
    if (overlay == REDUCE_RESULT)
        titleStyle = lastReduction.failed || lastReduction.skipped || lastReduction.stopped ? 58 : 57;
    box(x, y, width, 1, titleStyle);
    label(x + 2, y, width - 6, titleStyle, menuTitle);
    label(x + width - 4, y, 4, titleStyle, L"  ×");
    zone(x + width - 4, y, 4, 1, 990);
    int cursor = y + 1;
    if (edit) {
        box(x + 1, cursor, width - 2, 1, 12);
        label(x + 2, cursor, 2, 12, L"› ");
        int start = max(0, (int)wcslen(entry) - width + 8);
        label(x + 4, cursor, width - 6, 12, entry + start);
        label(x + 4 + (int)wcslen(entry + start), cursor, 1, 12, L"▏");
        zone(x + 1, cursor, width - 2, 1, 991);
        cursor++;
    }
    int skip = noteOffset, remaining = notes;
    each (i, nbod) {
        for (int j = 0, step; j < lengths[i] && remaining; j += step) {
            step = noteChunk(noteText[i] + j, lengths[i] - j, wrap);
            if (skip) {
                skip--;
                continue;
            }
            W line[81];
            lstrcpynW(line, noteText[i] + j, step + 1);
            label(x + 2, cursor++, wrap, 10, line);
            remaining--;
        }
    }
    if (noteLimit) {
        W hint[80];
        fmt(hint, L"PgUp / PgDn    %d–%d of %d", noteOffset + 1, noteOffset + notes, totalLines);
        label(x + 2, cursor, wrap, 9, hint);
    }
    cursor++;
    each (i, onscreen) {
        int j = i + baseopt;
        int c = j == choice ? 4 : 10;
        if (j >= shownOpts)
            break;
        int command = opts[mapOpts[j]].id;
        if (command == A_FORCE || command == A_BULK || command == A_TREE || command == A_TASK_KILL ||
            command == A_GROUP_FORCE || command == A_GROUP_TREE)
            c = j == choice ? 31 : 35;
        if (overlay == REDUCE_REVIEW && j != choice) {
            if (command == A_REDUCE_APPLY)
                c = reduction.result.selected ? 33 : 8;
            if (j >= REDUCE_ROWS && !reduction.list[j - REDUCE_ROWS].selected)
                c = 8;
        }
        box(x + 1, cursor + i, width - 2, 1, c);
        label(x + 3, cursor + i, width - 5, c, opts[mapOpts[j]].text);
        zone(x + 1, cursor + i, width - 2, 1, 30000 + j);
    }
    if (shownOpts > onscreen) {
        W msg[45];
        fmt(msg, L" %d / %d ", choice + 1, shownOpts);
        label(x + width - 14, y, 10, 3, msg);
    }
    if (overlay == SEARCH || overlay == RUN)
        label(x + 2, y + height - 1, width - 4, 10, L"Enter  Confirm     Esc  Cancel");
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
    if (page == 0 || page == 5) {
        W end[100];
        W marked[32] = {0};
        if (nm)
            fmt(marked, L"%d marked    ", nm);
        fmt(end, L"%ls%ls%u ms", marked, freeze ? L"Frozen    " : holdUntil ? L"Hold    " : L"", refreshMs);
        fmt(statline, L"%lu processes    %d threads    %ls    %ls", pids, threadcount, metricval[7], end);
    } else if (page == 1 && detail >= 0 && hwMax() > 0)
        fmt(statline, L"Rows %d–%d of %d    /    ↑ ↓ Scroll    ← → Switch", hwOffset + 1,
            min(hwOffset + hwVisible, hwCount), hwCount);
    else if (page == 1 && detail >= 0)
        statline[0] = 0;
    else if (page == 1)
        fmt(statline, L"%d s history    /    %ls", span, graphNames[graphmode]);
    else if (page == 2)
        copy(statline, L"* Sampled peak per process    /    I/O includes devices");
    else if (page == 3) {
        Row *item = selected();
        if (!item)
            statline[0] = 0;
        else if (!item->val[1])
            copy(statline, L"Enter  Open Windows Startup Apps");
        else
            copy(statline, item->val[1] == 1 ? L"Enter  Review disabling this app at startup"
                                            : L"Enter  Review enabling this app at startup");
    } else if (page == 9)
        fmt(statline, L"%ls    %ls    %ls    /    Page %d    [ ]    /    Right-click for filters",
            logNames[eventKind], eventLevel == 1 ? L"Errors" : eventLevel ? L"Warnings" : L"All levels",
            eventHours == 1 ? L"1 h" : eventHours ? L"24 h" : L"All time", eventOffset + 1);
    else if (onReport()) {
        if (page == STATISTICS && (!resident.valid || (otherOpen && !other.valid)))
            copy(statline, L"Sample unavailable. Press F5 to retry.");
        else if (page == STATISTICS && mapOpen)
            fmt(statline, L"Rows %d–%d of %d    /    Esc  Back", reportOffset + 1,
                min(reportOffset + Ht - 8, mapCount), mapCount);
        else if (reportMax() > 0)
            fmt(statline, L"Rows %d–%d of %d    /    ↑ ↓ Scroll", reportOffset + 1,
                min(reportOffset + Ht - 5, reportRows()), reportRows());
        else if (page == STATISTICS && otherOpen)
            copy(statline, L"Esc  Back");
        else
            statline[0] = 0;
    } else if (page == 10)
        statline[0] = 0;
    else {
        const W *item = page == 4 ? L"session" : page == 6 ? L"service" : page == 7 ? L"endpoint" : L"item";
        fmt(statline, L"%d %ls%ls    /    ← → Columns", nv, item, nv == 1 ? L"" : L"s");
    }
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
    const int height = Ht - 6, lines = abs(delta), cells = Wd - sw - 1;
    if (!delta || lines >= height || cells < 1 || height <= 0 || hidden || mini || overlay || page == 1 ||
        onReport())
        return;
    int src = 4 + max(delta, 0), dst = 4 + max(-delta, 0), kept = height - lines;
#ifdef BENCH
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
    for (int k = 0; k < kept; k++) {
        const int j = delta > 0 ? k : kept - 1 - k;
        memcpy(front + (dst + j) * Wd + sw, front + (src + j) * Wd + sw, cells * sizeof(Glyph));
    }
    for (int k = 0; k < lines; k++)
        memset(front + ((delta > 0 ? 4 + kept : 4) + k) * Wd + sw, 0, cells * sizeof(Glyph));
}
static void paintGrid(void) {
    if (!ready || hidden || !back || !front || !Wd || !Ht)
        return;
    changed = false;
    nz = 0;
    static int lastTop, previousPage, previousW, previousH, previousSidebar;
    static bool hadPopup;
    if (wheelPending && !hadPopup && previousPage == page && previousW == Wd && previousH == Ht &&
        previousSidebar == sw)
        shiftTable(top - lastTop);
    wheelPending = false;
    lastTop = top;
    previousPage = page;
    previousW = Wd;
    previousH = Ht;
    hadPopup = overlay || mini;
    box(0, 0, Wd, Ht, 0);
    if (!mini && onReport())
        updateReport();
    sw = collapse || Wd < 90 ? 4 : 18;
    if (page == 1 && detail >= 0 && !mini)
        buildHardware();
    writeStatus();
    previousSidebar = sw;
    render_grid(Wd, Ht);
    if (overlay)
        popupGrid();
    if (!overlay && pressed && pressed == hot && pressed <= 3)
        box(Wd - 15 + (pressed - 1) * 5, 0, 5, 1, 4);
    if (!overlay && pressed && pressed == hot && pressed <= 3)
        label(Wd - 13 + (pressed - 1) * 5, 0, 1, 4, pressed == 1 ? L"─" : pressed == 2 ? L"□" : L"×");
    Glyph *t = front;
    front = back;
    back = t;
    for (int y = 0; y < Ht; y++) {
        Glyph *a = front + Wd * y, *b = back + Wd * y;
        int l = 0, r = Wd;
        if (!memcmp(a, b, sizeof(Glyph) * Wd))
            continue;
        while (l < r && !memcmp(a + l, b + l, sizeof(Glyph)))
            l++;
        while (r > l && !memcmp(a + r - 1, b + r - 1, sizeof(Glyph)))
            r--;
        RECT rc = {l * cw, y * ch, r * cw, (y + 1) * ch};
        InvalidateRect(win, &rc, FALSE);
#ifdef BENCH
        UnionRect(&testArea, &testArea, &rc);
        UnionRect(&testRows[y], &testRows[y], &rc);
#endif
    }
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
