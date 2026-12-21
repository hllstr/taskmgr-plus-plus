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
static int has(U *a, int n, U key) {
    each (i, n)
        if (a[i] == key)
            return i;
    return -1;
}
static void toggle(U *a, int *n, U key) {
    int i = has(a, *n, key);
    if (i >= 0) {
        a[i] = a[--*n];
    } else if (*n < MAXR)
        a[(*n)++] = key;
}
static U uid(const W *s, U seed) {
    U v = seed + 1469598103934665603ULL;
    while (*s)
        v = (v ^ *s++) * 1099511628211ULL;
    return v | 1;
}
static U t64(FILETIME ft) {
    return (U)ft.dwHighDateTime << 32 | ft.dwLowDateTime;
}
static void human(W *dst, int len, double bytes, bool rate) {
    if (bytes < 0) {
        lstrcpynW(dst, NA, len);
        return;
    }
    int u = 0;
    const W *units[] = {L"B", L"KB", L"MB", L"GB", L"TB"};
    while (bytes >= 1024 && u < 4) {
        bytes /= 1024;
        u++;
    }
    swprintf(dst, len, L"%.*f %ls%ls", bytes >= 100 || !u ? 0 : 1, bytes, units[u], rate ? L"/s" : L"");
}
#define HR(d, b) human(d, N(d), b, false)
#define RATE(d, b) human(d, N(d), b, true)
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
static int put(const W *s) {
    int len = (int)wcslen(s) + 1;
    if (used + len > capacity) {
        int cap = capacity;
        while (cap < used + len)
            cap *= 2;
        W *p = realloc(arena, cap * sizeof(W));
        if (!p)
            return 0;
        arena = p;
        capacity = cap;
    }
    int j = used;
    memcpy(arena + used, s, len * sizeof(W));
    used += len;
    return j;
}
static Row *appendRow(U key, const W *s) {
    static Row discard;
    if (nrows < MAXR && nrows >= rowsHigh) {
        growTable(rows, nrows, sizeof(*rows));
        rowsHigh += 128;
    }
    Row *r = nrows < MAXR ? &rows[nrows++] : &discard;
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
    W tmp[48];
    human(tmp, 48, b, rate);
    cell(r, c, tmp);
    r->val[c] = b;
}
#endif
static Row *info(const W *name, const W *data) {
    Row *r = appendRow(uid(name, 0), name);
    cell(r, 1, data);
    return r;
}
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
