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
            int stem = theme_stem(wideSpan(f.cFileName), N(iniName));
            if (!stem)
                continue;
            f.cFileName[stem] = 0;
            if (presetIndex(f.cFileName) >= 0 || (index < 0 && _wcsicmp(f.cFileName, iniName) <= 0))
                continue;
            if (!next[0] || _wcsicmp(f.cFileName, next) < 0)
                copy(next, f.cFileName);
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    copy(iniName, next[0] ? next : presets[0].name);
}
static void colors(void) {
    enum { ROLE_COUNT = N(roleNames) };
    _Static_assert(ROLE_COUNT == 17, "palette keys out of sync");
    if (!usable_theme(wideSpan(iniName)))
        copy(iniName, L"Carbon");
    fmt(theme, L"%ls\\themes\\%ls.ini", folder, iniName);
    bool exists = GetFileAttributesW(theme) != INVALID_FILE_ATTRIBUTES;
    ThemeSource_g src = theme_source(presetIndex(iniName), exists);
    if (src.reset_g)
        copy(iniName, presets[0].name);
    COLORREF c[ROLE_COUNT];
    each (i, ROLE_COUNT) {
        W value[20];
        DWORD n = exists ? GetPrivateProfileStringW(L"Colors", roleNames[i], L"", value, N(value), theme) : 0;
        c[i] = theme_color((sl_u16){(gs_u16 *)value, n}, presets[src.preset_g].rgb[i]);
    }
    thermalColors = build_palette((sl_u32){(gs_u32 *)c, N(c)}, (sl_u32){(gs_u32 *)ink, N(ink)},
                                  (sl_u32){(gs_u32 *)paper, N(paper)});
    if (win)
        InvalidateRect(win, NULL, FALSE);
    changed = true;
}
static HFONT loadFace(const W *name, int weight) {
    return CreateFontW(-MulDiv(prefs.font_g, dpi, 96), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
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
    ch = max(fontHeight + MulDiv(2, dpi, 96), MulDiv(prefs.font_g + 6, dpi, 96));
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
    toast(L"Font  /  %ls   %d px", resolvedFace, prefs.font_g);
}
static void zoomFont(int step) {
    prefs.font_g = zoom(prefs.font_g, step);
    setFont();
    syncLayout();
    toast(L"%ls   %d px      Ctrl +/-/0 to zoom or reset     Save in Settings", resolvedFace, prefs.font_g);
}
