// SPDX-License-Identifier: GPL-3.0-only
// Taskmgr++ / Win32 platform layer. All Goose exports run on the UI thread.
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define COBJMACROS
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <wtsapi32.h>
#include <winevt.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <winioctl.h>
#include <batclass.h>
#include <powrprof.h>
#include <winternl.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>
#include <wchar.h>
#include "core.h"
typedef long long I;
typedef unsigned long long U;
typedef wchar_t W;
#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define each(i, n) for (int i = 0; i < (int)(n); i++)
#define copy(d, s) lstrcpynW(d, s, N(d))
#define fmt(d, ...) swprintf(d, N(d), __VA_ARGS__)
#define CLAMP(v, a, b) min(max((v), (a)), (b))
#define NA L"N/A"
#define MAXR 8192
#define MAX_FIELDS 12
#define MAXCOL 16
#define ARR 12
#define APP_VERSION L"2.0.0-experimental"
#define APP_DEVELOPER L"hllstr"
enum { STATISTICS = 11, ABOUT, PAGE_COUNT };
static bool onReport(void);
static void enterReport(void);
static HWND win;
static HFONT font, strongFont;
static int fontHeight;
static const W *const faces[] = {L"Auto",          L"JetBrainsMono NFM", L"JetBrains Mono",
                                 L"Cascadia Mono", L"Consolas",          L"Lucida Console"};
static W resolvedFace[LF_FACESIZE];
static int faceIndex;

static int cw = 9, ch = 21, dpi = 96, Wd, Ht, sw = 18, pxw, pxh;
static bool mini, collapse, hidden, freeze, heat = true, ready, dragscroll, changed, quitting,
                                            refresh = true, needView = true;
static RECT normalRect;
static int page, detail = -1, panel, cur, top, first = 1, sortcol, desc, folds, hot, pressed, scrollrem,
                 graphmode, span = 60, fontSize = 14;
static W exe[MAX_PATH * 2], folder[MAX_PATH * 2], cfg[640], theme[640], notice[500], query[192];
static U now, noticeEnd, firstStart, lastInput, holdUntil;
static bool autoFreeze = true, highlights = true, adaptive = true, background = false;
static int refreshMs = 250;
static bool onReport(void) {
    return page == STATISTICS || page == ABOUT;
}
static bool orderedPage(void) {
    return page == 0 || page == 5;
}
static bool orderLocked(void) {
    return freeze || holdUntil != 0;
}
static void unlockOrder(void) {
    freeze = false;
    holdUntil = 0;
}
static int counters[8];
static W metricval[8][80], summary[8][144], statline[400], emptymessage[320];
static W *cols[MAXCOL];
static int widths[MAXCOL], ncol;
static U keySel, marks[MAXR], pins[MAXR], collapsed[MAXR];
static int nm, np, ncollapsed;
// Reserve table addresses without forcing all 8192 rows into the working set.
static void *tableMemory(size_t n) {
    return VirtualAlloc(NULL, n, MEM_RESERVE, PAGE_READWRITE);
}
static void growTable(void *base, int i, size_t width) {
    if (i % 128 == 0 && !VirtualAlloc((BYTE *)base + i * width, width * 128, MEM_COMMIT, PAGE_READWRITE))
        ExitProcess(8);
}
static W *arena;
static int capacity, used;
typedef struct {
    U key;
    DWORD pid;
    int group, family, child, ref;
    bool show, pin;
    unsigned char flash, valueTone;
    int text[MAX_FIELDS];
    double val[MAX_FIELDS];
} Row;
static Row *rows;
static int rowsHigh;
static int nrows, views[MAXR + 4], nv, ngroup[3];
static U frozenKeys[MAXR + 4];
static int frozenN;
static int viewRow(int id) {
    return id >= 0 && id < nv ? views[id] : -100;
}
static Row *at(int i) {
    int r = viewRow(i);
    return r >= 0 && r < nrows ? &rows[r] : NULL;
}
static Row *selected(void) {
    return at(cur);
}
static void toast(const W *format, ...) {
    va_list ap;
    va_start(ap, format);
    vswprintf(notice, N(notice), format, ap);
    va_end(ap);
    noticeEnd = GetTickCount64() + 3600;
    changed = true;
}
static void failure(const W *what, DWORD err) {
    W msg[256] = {0};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, err, 0, msg, N(msg),
                   NULL);
    msg[wcscspn(msg, L"\r\n")] = 0;
    toast(L"%ls  /  %lu  %ls", what, err, msg);
}
static sl_u16 wideSpan(const W *s) {
    return (sl_u16){(gs_u16 *)s, s ? wcslen(s) : 0};
}
#ifdef QA
static int has(U *a, int n, U key) {
    return key_index((sl_u64){(gs_u64 *)a, n}, key);
}
#endif
static void toggle(U *a, int *n, U key) {
    *n = toggle_key((sl_u64){(gs_u64 *)a, MAXR}, *n, key);
}
static U uid(const W *s, U seed) {
    return row_identity(wideSpan(s), seed);
}
static U t64(FILETIME ft) {
    return (U)ft.dwHighDateTime << 32 | ft.dwLowDateTime;
}
#ifdef QA
static void schema(const W *labels, const int *sz, int count) {
    static W tmp[600];
    copy(tmp, labels);
    W *next = tmp;
    ncol = count;
    each (i, count) {
        cols[i] = next;
        widths[i] = sz[i];
        W *p = wcschr(next, L'|');
        if (p) {
            *p = 0;
            next = p + 1;
        }
    }
}
#define columns(labels, ...)                                                                               \
    schema(L##labels, (int[]){__VA_ARGS__}, (int)(sizeof((int[]){__VA_ARGS__}) / sizeof(int)))
#endif
// Reserve addresses once. Commit only the required UTF-16 pages and release
// surplus pages after a large table is replaced by a much smaller one.
#define TEXT_UNITS (MAXR * 4096)
static bool initText(void) {
    arena = tableMemory((size_t)TEXT_UNITS * sizeof(W));
    if (!arena || !VirtualAlloc(arena, 4096 * sizeof(W), MEM_COMMIT, PAGE_READWRITE))
        return false;
    capacity = 4096;
    return true;
}
static void trimText(void) {
    int keep = text_retained(used, capacity);
    if (keep > 0 && keep < capacity &&
        VirtualFree(arena + keep, (capacity - keep) * sizeof(W), MEM_DECOMMIT))
        capacity = keep;
}
gs_i32 text_limit(void) {
    return TEXT_UNITS;
}
gs_i32 append_units(sl_u16 source, gs_i32 grow) {
    if (!arena || used < 1 || used > capacity || source.len < 0 || source.len >= TEXT_UNITS - used)
        return 0;
    if (source.len >= capacity - used) {
        if (!grow)
            return -used;
        if (grow <= used + source.len || grow > TEXT_UNITS ||
            !VirtualAlloc(arena + capacity, (grow - capacity) * sizeof(W), MEM_COMMIT, PAGE_READWRITE))
            return 0;
        capacity = grow;
    }
    int offset = used;
    if (source.len)
        memcpy(arena + used, source.data, source.len * sizeof(W));
    used += (int)source.len;
    arena[used++] = 0;
    return offset;
}
static int put(const W *s) {
    sl_u16 input = wideSpan(s);
    int offset = append_units(input, 0);
    if (offset >= 0)
        return offset;
    int cap = text_capacity(used, input.len + 1, TEXT_UNITS);
    return cap ? append_units(input, cap) : 0;
}
static Row *allocateRow(void) {
    static Row discard;
    if (nrows < MAXR && nrows >= rowsHigh) {
        growTable(rows, nrows, sizeof(*rows));
        rowsHigh += 128;
    }
    Row *r = nrows < MAXR ? &rows[nrows++] : &discard;
    return r;
}
void publish_row(Record_g *row) {
    memcpy(allocateRow(), row, sizeof(Row));
}
static Row *appendRow(U key, const W *s) {
    Row *r = allocateRow();
    *r = (Row){.key = key, .family = nrows - 1, .show = true, .ref = -1};
    r->text[0] = put(s);
    return r;
}
static void cell(Row *r, int col, const W *value) {
    r->text[col] = put(value);
}
static W *value(Row *r, int col) {
    return arena + r->text[col];
}
static void printcol(Row *r, int col, double val, const W *pattern, ...) {
    W buf[512];
    va_list ap;
    va_start(ap, pattern);
    vswprintf(buf, N(buf), pattern, ap);
    va_end(ap);
    buf[N(buf) - 1] = 0;
    r->val[col] = val;
    cell(r, col, buf);
}
#ifdef QA
static void bytescol(Row *r, int c, double b, bool rate) {
    Words_g text = byte_label(b, rate);
    cell(r, c, (const W *)text.units_g.e);
    r->val[c] = b;
}
#endif

static void tabdata(void);
static void pageTo(int next);
static void buildRows(void);
static void paintGrid(void);
static void menuOpen(int kind, int x, int y);
static void action(int cmd);
static void inputKey(int key);
static void hit(int id, bool twice);
static void config(bool write);
static void changeMini(void);

#ifdef HEAP_DIAG
#include "../tests/attribution.h"
#else
#define MEMSTEP(name) ((void)0)
#endif
#include "platform.h"
#include "sampling.h"
#include "io.h"
#include "pages.h"
#include "appearance.h"
#include "controls.h"
#include "canvas.h"
#include "window.h"
