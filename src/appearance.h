// SPDX-License-Identifier: GPL-3.0-only
// Palette and type metrics are resolved only on a settings or DPI change.
#include "palettes.h"
static COLORREF ink[64], paper[64];
static bool thermalColors;
static void syncLayout(void);
static int presetIndex(const W *name) {
    each (i, N(presets))
        if (!_wcsicmp(presets[i].name, name))
            return i;
    return -1;
}
static void nextTheme(void) {
    int index = presetIndex(iniName);
    if (index >= 0 && index + 1 < N(presets)) {
        copy(iniName, presets[index + 1].name);
        return;
    }
    W mask[640], next[128] = {0};
    fmt(mask, L"%ls\\themes\\*.ini", folder);
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW(mask, &f);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;
            W *suffix = wcsrchr(f.cFileName, L'.');
            if (!suffix || suffix == f.cFileName || suffix - f.cFileName >= N(iniName))
                continue;
            *suffix = 0;
            if (presetIndex(f.cFileName) >= 0 || (index < 0 && _wcsicmp(f.cFileName, iniName) <= 0))
                continue;
            if (!next[0] || _wcsicmp(f.cFileName, next) < 0)
                copy(next, f.cFileName);
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    copy(iniName, next[0] ? next : presets[0].name);
}
static COLORREF blend(COLORREF a, COLORREF b, int percent) {
    return RGB((GetRValue(a) * percent + GetRValue(b) * (100 - percent)) / 100,
               (GetGValue(a) * percent + GetGValue(b) * (100 - percent)) / 100,
               (GetBValue(a) * percent + GetBValue(b) * (100 - percent)) / 100);
}
static void style(int i, COLORREF fg, COLORREF bg) {
    ink[i] = fg;
    paper[i] = bg;
}
static void colors(void) {
    enum {
        BG,
        SIDE,
        PANEL,
        TEXT,
        MUTED,
        BRIGHT,
        SELECTED,
        ONTOP,
        HOVER,
        ACCENT,
        SUBTLE,
        GOOD,
        WARN,
        CRIT,
        LOW,
        MID,
        HIGH,
        ROLE_COUNT
    };
    _Static_assert(ROLE_COUNT == N(roleNames), "palette keys out of sync");
    if (!*iniName || wcspbrk(iniName, L"\\/:*?"))
        copy(iniName, L"Carbon");
    fmt(theme, L"%ls\\themes\\%ls.ini", folder, iniName);
    int pi = presetIndex(iniName);
    bool exists = GetFileAttributesW(theme) != INVALID_FILE_ATTRIBUTES;
    if (pi < 0 && !exists) {
        pi = 0;
        copy(iniName, presets[0].name);
    }
    COLORREF c[ROLE_COUNT];
    each (i, ROLE_COUNT) {
        DWORD a = presets[pi >= 0 ? pi : 1].rgb[i];
        W s[20];
        if (exists && GetPrivateProfileStringW(L"Colors", roleNames[i], L"", s, N(s), theme) == 6 &&
            wcsspn(s, L"0123456789abcdefABCDEF") == 6)
            a = wcstoul(s, NULL, 16);
        c[i] = a == 0xffffffff ? CLR_INVALID : RGB((a >> 16) & 255, (a >> 8) & 255, a & 255);
    }
    bool classic = c[GOOD] == CLR_INVALID;
    thermalColors = !classic && c[WARN] != CLR_INVALID && c[CRIT] != CLR_INVALID;
    int defaults[] = {BRIGHT, MUTED, BRIGHT, BRIGHT, BRIGHT, SIDE, PANEL, HOVER};
    for (int i = ACCENT; i < ROLE_COUNT; i++)
        if (c[i] == CLR_INVALID)
            c[i] = c[defaults[i - ACCENT]];
    each (i, N(ink))
        style(i, c[TEXT], c[BG]);
    style(1, c[MUTED], c[BG]);
    style(2, c[MUTED], c[SIDE]);
    style(3, c[BRIGHT], c[SIDE]);
    style(4, c[ONTOP], c[SELECTED]);
    each (i, 3)
        style(5 + i, classic ? c[TEXT] : c[GOOD + i], c[LOW + i]);
    style(8, c[MUTED], c[PANEL]);
    style(9, c[BRIGHT], c[PANEL]);
    style(10, c[TEXT], c[PANEL]);
    style(11, c[SUBTLE], c[BG]);
    style(12, c[BRIGHT], c[HOVER]);
    style(13, c[ACCENT], c[PANEL]);
    style(14, c[ONTOP], c[SELECTED]);
    style(15, c[BRIGHT], classic ? c[SELECTED] : c[ACCENT]);
    style(16, RGB(255, 255, 255), RGB(162, 42, 54));
    style(17, c[ACCENT], c[SIDE]);
    style(18, c[ACCENT], c[SELECTED]);
    style(19, blend(c[MUTED], c[PANEL], 46), c[PANEL]);
    style(20, c[MUTED], c[HOVER]);
    style(21, c[SUBTLE], c[PANEL]);
    style(22, c[ACCENT], c[BG]);
    style(23, c[TEXT], c[PANEL]);
    // In each set of four, index zero means neutral or unknown.
    each (i, 4) {
        COLORREF v = i ? c[GOOD + i - 1] : c[BRIGHT];
        style(24 + i, i ? v : c[MUTED], c[BG]);
        style(28 + i, classic ? c[ONTOP] : v, c[SELECTED]);
        style(32 + i, v, c[PANEL]);
        style(36 + i, v, c[HOVER]);
        style(40 + i, classic ? v : blend(v, c[PANEL], 66), c[PANEL]);
        style(44 + i, classic ? v : blend(v, c[HOVER], 71), c[HOVER]);
        style(48 + i, v, c[HOVER]);
        style(52 + i, c[TEXT], blend(c[HOVER], c[BG], 32 * i));
        style(56 + i, v, c[SIDE]);
    }
    // Classic retains its neutral accents, with signs for state changes.
    each (i, 3) {
        style(60 + i, classic ? c[BRIGHT] : c[GOOD + i], c[BG]);
    }
    if (win)
        InvalidateRect(win, NULL, FALSE);
    changed = true;
}
static HFONT loadFace(const W *name, int weight) {
    return CreateFontW(-MulDiv(fontSize, dpi, 96), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN,
                       name);
}
static bool installedFace(int idx) {
    HFONT f = loadFace(faces[idx], FW_NORMAL);
    if (!f)
        return false;
    HDC dc = GetDC(win);
    HGDIOBJ old = SelectObject(dc, f);
    W name[LF_FACESIZE] = {0};
    GetTextFaceW(dc, N(name), name);
    SelectObject(dc, old);
    ReleaseDC(win, dc);
    DeleteObject(f);
    return !_wcsicmp(name, faces[idx]);
}
static void setFont(void) {
    if (faceIndex && !installedFace(faceIndex))
        faceIndex = 0;
    int idx = faceIndex;
    if (!idx)
        for (int i = 1; i < N(faces); i++)
            if (installedFace(i)) {
                idx = i;
                break;
            }
    const W *name = idx ? faces[idx] : L"Consolas";
    HFONT fresh = loadFace(name, FW_NORMAL);
    if (!fresh)
        return;
    if (font)
        DeleteObject(font);
    if (strongFont)
        DeleteObject(strongFont);
    font = fresh;
    strongFont = loadFace(name, FW_BOLD);
    HDC dc = GetDC(win);
    HGDIOBJ old = SelectObject(dc, font);
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    GetTextFaceW(dc, N(resolvedFace), resolvedFace);
    cw = max(6, tm.tmAveCharWidth);
    fontHeight = tm.tmHeight;
    ch = max(fontHeight + MulDiv(2, dpi, 96), MulDiv(fontSize + 6, dpi, 96));
    SelectObject(dc, old);
    ReleaseDC(win, dc);
}
static void nextFont(void) {
    int next = faceIndex;
    if (!next)
        each (i, N(faces))
            if (!_wcsicmp(faces[i], resolvedFace)) {
                next = i;
                break;
            }
    do {
        next = (next + 1) % N(faces);
    } while (next && !installedFace(next));
    faceIndex = next;
    setFont();
    syncLayout();
    toast(L"Font  /  %ls   %d px", resolvedFace, fontSize);
}
static void zoomFont(int step) {
    fontSize = step ? CLAMP(fontSize + step, 12, 22) : 14;
    setFont();
    syncLayout();
    toast(L"%ls   %d px      Ctrl +/-/0 to zoom or reset     Save in Settings", resolvedFace, fontSize);
}
