// SPDX-License-Identifier: GPL-3.0-only
// Fixture builders for the independent demo rows and arena tests.
static int has(U *a, int n, U key) {
    return key_index((sl_u64){(gs_u64 *)a, n}, key);
}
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
    sl_u16 input = wideSpan(s);
    int offset = append_units(input, 0);
    if (offset >= 0)
        return offset;
    int cap = text_capacity(used, input.len + 1, TEXT_UNITS);
    return cap ? append_units(input, cap) : 0;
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
static void bytescol(Row *r, int c, double b, bool rate) {
    Words_g text = byte_label(b, rate);
    cell(r, c, (const W *)text.units_g.e);
    r->val[c] = b;
}
