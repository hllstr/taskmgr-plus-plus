// SPDX-License-Identifier: GPL-3.0-only
// Link against either Goose Core version. Intercept invalidation before it
// reaches Windows. A null HWND would otherwise target the entire desktop.
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#include <windows.h>
#include <stdio.h>
static unsigned spans, fingerprint;
static BOOL capture(HWND hwnd, const RECT *r, BOOL erase) {
    (void)hwnd;
    (void)erase;
    spans++;
    fingerprint = fingerprint * 31u + r->top * 3571u + r->left * 97u + r->right;
    return TRUE;
}
#define InvalidateRect capture
#include "host.c"

static LARGE_INTEGER freq;
static double micros(void) {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart * 1000000. / freq.QuadPart;
}
int main(int argc, char **argv) {
    enum { W = 122, H = 30, S = 18, L = W * H, RUNS = 150000 };
    gs_u32 grid[L], other[L];
    sl_u32 a = {grid, L}, b = {other, L};
    goose_init(argc, argv);
    cw = ch = 1;
    QueryPerformanceFrequency(&freq);
    each (i, L)
        grid[i] = other[i] = i + 1;
    for (int phase = 0; phase < 3; ++phase) {
        if (phase == 1) {
            other[W + 52]++;
            other[W * 7 + S]++;
            other[W * 7 + W - 1]++;
            other[W * 27 + W - 2]++;
        }
        double begin = micros();
        if (phase < 2) {
            for (int i = 0; i < RUNS; ++i)
                dirty_grid(a, b, W, H);
        } else {
            Scroll_g up = scroll_plan(3, W, H, S), down = scroll_plan(-3, W, H, S);
            for (int i = 0; i < RUNS; ++i)
                reuse_rows(a, W, S, i & 1 ? up : down);
        }
        printf("%s_us=%.5f ", phase == 2 ? "reuse" : (phase ? "changed" : "clean"),
               (micros() - begin) / RUNS);
        if (spans != (phase ? RUNS * 3 : 0))
            return 2;
    }
    each (i, L)
        fingerprint = fingerprint * 31u + grid[i];
    printf("digest=%08x\n", fingerprint);
    goose_exit();
    return 0;
}
