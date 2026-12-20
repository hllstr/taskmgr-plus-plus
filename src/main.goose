// SPDX-License-Identifier: GPL-3.0-only
// Goose owns the view order, grouping, graph history, layout and hit regions.
// Host strings are converted to UTF-16 only at the drawing boundary.
import std;
import monitor;

extern fn draw_txt(x: i64, y: i64, w: i64, c: i64, s: const u8[:]);
extern fn box(x: i64, y: i64, w: i64, h: i64, c: i64);
extern fn field(x: i64, y: i64, w: i64, c: i64, row: i64, col: i64);
extern fn zone(x: i64, y: i64, w: i64, h: i64, cmd: i64);
extern fn datum(k: i64) -> i64;
extern fn perf_cell(row: i64, side: i64) -> i64;
extern fn self_metric(key: i64) -> i64;
extern fn prop(row: i64, col: i64) -> i64;
extern fn compare_field(a: i64, b: i64, col: i64) -> i64;
extern fn add_view(idx: i64);
extern fn metric(k: i64) -> i64;

struct Entry { idx: i64, section: i64, pin: i64, family: i64, child: i64 }
export fn make_view(n: i64, page: i64, col: i64, descending: i64, folded: i64) {
    let flat = page == 0 && col != 0;
    var rows: Entry[>..] = [];
    for i in n {
        if prop(i, 0) == 0 { continue; }
        if flat {
            // Rank individual processes by availability, then by the selected column.
            rows.push(Entry { i, prop(i, 5), 0, i, 0 });
        } else {
            rows.push(Entry { i, prop(i, 1), prop(i, 2), prop(i, 3), prop(i, 4) });
        }
    }
    sort(rows) { a, b =>
        let av = if page == 0 { a.family } else { a.idx };
        let bv = if page == 0 { b.family } else { b.idx };
        let order = compare_field(av, bv, col);
        if a.section != b.section { a.section < b.section }
        else if a.pin != b.pin { a.pin > b.pin }
        else if order != 0 { if descending != 0 { order > 0 } else { order < 0 } }
        else if av != bv { av < bv }
        else if a.child != b.child { a.child < b.child }
        else { a.idx < b.idx }
    };
    var section = -1;
    for item in rows {
        if page == 0 && col == 0 {
            if section != item.section { section = item.section; add_view(-1 - section); }
            if (folded & (1 << section)) != 0 { continue; }
        }
        add_view(item.idx);
    }
}

var history: i64[600][8] = [[-1; 600]; 8];
var pos:     i64         = 0;
var npoints: i64         = 0;
var thermal_source: i64 = -1;
fn cpu_colors() -> bool { datum(23) != 0 && datum(24) != 0 }
fn reading_level(k: i64, v: i64) -> i64 {
    if k == 6 && cpu_colors() { temperature_level(v) } else { signal_level(k, v) }
}
// Time slots represent seconds. Leave gaps between widely spaced readings.
export fn history_gap(seconds: i64) {
    let n = if seconds > 600 { 600 } else { seconds };
    for i in n {
        for k in 8 { history[k][pos] = -1; }
        pos = (pos + 1) % 600;
        if npoints < 600 { npoints++; }
    }
}
export fn remember() {
    // An earlier generic zone must never appear as part of the CPU history.
    let source = datum(23);
    if thermal_source != source {
        if thermal_source >= 0 { for i in 600 { history[6][i] = -1; } }
        thermal_source = source;
    }
    for k in 8 { history[k][pos] = metric(k); }
    pos = (pos + 1) % 600;
    if npoints < 600 { npoints++; }
}
fn level(value: i64, scale: i64) -> i64 { if value < 0 { 0 } else { (value * scale + 50) / 100 } }
fn bar(line: u8[>..]&, v: i64, mode: i64) {
    if mode == 2 {
        let symbols = " .:-=+*#@";
        line.push(symbols[v]);
    } else if mode == 1 {
        let s = match v { 0 => " ", 1 => "⣀", 2 => "⣤", 3 => "⣦", 4 => "⣶", 5 => "⣷", 6 => "⣾", 7 => "⣿", _ => "⣿" };
        line.append(s);
    } else {
        let s = match v { 0 => " ", 1 => "▁", 2 => "▂", 3 => "▃", 4 => "▄", 5 => "▅", 6 => "▆", 7 => "▇", _ => "█" };
        line.append(s);
    }
}
fn reading(k: i64, x: i64, y: i64, w: i64, focus: bool, show: bool) {
    let state = reading_level(k, metric(k));
    let color = if focus { 36 } else { 32 };
    field(x, y, w, color + state, -1, k);
    if show && state != 0 && w >= 17 {
        let name = match state { 1 => "Good", 2 => "Warning", _ => "Critical" };
        let name_width = match state { 1 => 4, 2 => 7, _ => 8 };
        draw_txt(x + w - name_width, y, name_width, color + state, name);
    }
}
fn graph(k: i64, x: i64, y: i64, w: i64, h: i64, focus: bool) {
    if w < 1 || h < 1 { return; }
    let span = datum(12);
    let mode = datum(11);
    let cpu_temp = k == 6 && cpu_colors();
    let same_source = k != 6 || thermal_source == datum(23);
    for j in h {
        var line: u8[>..] = [];
        var start = 0;
        var ink = -1;
        let base = if focus { 44 } else { 40 };
        for i in w {
            let age = (w - 1 - i) * span / w;
            var v = if !same_source || age >= npoints { -1 } else { history[k][(pos - 1 - age) % 600] };
            if i == w - 1 { v = metric(k); }
            let l = level(v, h * 8) - (h - j - 1) * 8;
            let signal = if cpu_temp { temperature_level(v) } else { signal_level(k, v) };
            let next = if cpu_temp || signal >= 2 || i == w - 1 { base + signal } else { base };
            if next != ink {
                if i > start { draw_txt(x + start, y + j, i - start, ink, line); }
                line = [];
                start = i;
                ink = next;
            }
            bar(line, if l < 0 { 0 } else if l > 8 { 8 } else { l }, mode);
        }
        draw_txt(x + start, y + j, w - start, ink, line);
    }
}
fn page_name(p: i64) -> u8[:] {
    match p { 0 => "Processes", 1 => "Performance", 2 => "App history", 3 => "Startup", 4 => "Users", 5 => "Details", 6 => "Services", 7 => "Network", 8 => "System info", 9 => "Event log", 10 => "Settings", 11 => "Statistics", _ => "About" }
}
fn mname(p: i64) -> u8[:] {
    match p { 0 => "CPU", 1 => "Memory", 2 => "GPU", 3 => "Disk", 4 => "Network", 5 => "Battery", 6 => "Thermal", _ => "System" }
}
fn button(x: i64, y: i64, w: i64, cmd: i64, style: i64, label: const u8[:]) {
    let color = if datum(10) == cmd { if cmd == 3 { 16 } else { 12 } } else { style };
    box(x, y, w, 1, color);
    draw_txt(x, y, w, color, label);
    zone(x, y, w, 1, cmd);
}
fn chrome(w: i64, page: i64, mini: i64) {
    box(0, 0, w, 1, 2);
    draw_txt(1, 0, 12, 3, "▰ Taskmgr++");
    if w > 46 { draw_txt(15, 0, w - 35, 2, if mini != 0 { "Mini mode" } else { page_name(page) }); }
    button(w - 15, 0, 5, 1, 2, "  ─  ");
    button(w - 10, 0, 5, 2, 2, if datum(13) != 0 { "  ◇  " } else { "  □  " });
    button(w - 5, 0, 5, 3, 2, "  ×  ");
}
fn summary(w: i64, mini: i64) {
    let count = if w < 78 { 4 } else if w < 100 { 5 } else { 6 };
    let step = w / count;
    box(0, 1, w, 2, 8);
    for i in count {
        let k = match i { 0 => 0, 1 => 1, 2 => 3, 3 => 2, 4 => 4, _ => 5 };
        let x = i * step;
        let size = if i == count - 1 { w - x } else { step };
        if i != 0 { draw_txt(x, 1, 1, 19, "│"); draw_txt(x, 2, 1, 19, "│"); }
        draw_txt(x + 2, 1, size - 2, 8, mname(k));
        if k == 1 {
            field(x + 2, 2, size - 2, 32 + reading_level(k, metric(k)), -24, k);
        } else {
            reading(k, x + 2, 2, size - 2, false, false);
        }
        if k == 0 && size >= 15 {
            let tone = reading_level(6, metric(6));
            field(x + 7, 2, size - 8, if tone > 0 { 32 + tone } else { 9 }, -23, 0);
        }
        if size >= 17 && k != 4 { graph(k, x + size - 8, 1, 7, 1, false); }
        zone(x, 1, size, 2, 50 + k);
    }
    if mini != 0 {
        field(1, 3, w - 15, 1, -2, 1);
        button(w - 14, 3, 14, 6, 8, "  F8  Expand ");
    }
}
fn side(h: i64, p: i64, s: i64) {
    if s == 0 { return; }
    box(0, 3, s, h - 4, 2);
    if h >= 18 { button(0, 3, s, 4, 2, if s == 4 { " »" } else { "  ‹  Collapse" }); }
    let first_y = if h < 18 { 3 } else { 4 };
    for i in 13 {
        let y = first_y + i;
        if y >= h - 1 { break; }
        let title = if s == 4 { str(" ", i + 1) } else { str(if p == i { "  › " } else { "    " }, page_name(i)) };
        button(0, y, s, 20 + i, if p == i { 14 } else { 2 }, title);
        if p == i { draw_txt(0, y, 1, 18, "▏"); }
    }
    if h >= 20 && s > 4 { button(0, h - 3, s, 6, 2, "    Mini mode"); }
}
fn perf_pair(x: i64, y: i64, w: i64, r: i64, side: i64) {
    let v = perf_cell(r, side);
    let col = -19 - side * 2;
    let label = if w < 44 { 20 } else { 21 };
    field(x, y, label - 1, 1, col, r);
    if v >= 0 && w >= 37 {
        let n = w - label - 9;
        let filled = (v * n + 50) / 100;
        let color = 24 + signal_level(0, v);
        for i in n {
            if i < filled { draw_txt(x + label + i, y, 1, color, "█"); }
            else { draw_txt(x + label + i, y, 1, 11, "·"); }
        }
        field(x + w - 7, y, 7, color, col - 1, r);
    } else {
        field(x + label, y, w - label, 0, col - 1, r);
    }
}
fn perf_detail(x: i64, w: i64, h: i64, k: i64) {
    let plot = datum(21);
    let visible = datum(22);
    let offset = datum(19);
    let count = datum(20);
    let left = x + 1;
    let width = w - 3;
    let back = if w >= 75 { 12 } else { 8 };
    box(left, 3, width, 1, 2);
    button(left, 3, back, 49, 3, if back == 12 { " ‹ Overview" } else { " ‹ Back" });
    let gapSize = if w >= 96 { 2 } else if w >= 82 { 1 } else { 0 };
    var at = left + back;
    for i in 8 {
        let n = match i { 0 => 5, 2 => 5, 1 => 8, 7 => 8, 3 => 6, _ => 9 };
        let title = str(if gapSize == 2 { "  " } else { " " }, mname(i));
        button(at, 3, n + gapSize, 50 + i, if i == k { 14 } else { 2 }, title);
        at = at + n + gapSize;
    }
    box(left, 4, width, 1 + plot, 8);
    let scale = k == 6 && cpu_colors() && width >= 86;
    field(left + 2, 4, width - (if scale { 43 } else if k == 1 { 41 } else { 17 }), 9, -20, -4);
    if k == 1 {
        button(left + width - 39, 4, 23, 60, 14, " Reduce memory  Ctrl+R ");
    }
    if scale {
        let start = left + width - 40;
        draw_txt(start, 4, 6, 33, str("<", warm_celsius(), "°C"));
        draw_txt(start + 7, 4, 8, 34, str(warm_celsius(), "–", hot_celsius() - 1, "°C"));
        draw_txt(start + 16, 4, 7, 35, str(hot_celsius(), "°C+"));
    }
    if plot > 0 {
        draw_txt(left + width - 14, 4, 14, 8, str(datum(12), " s history"));
        graph(k, left + 1, 5, width - 2, plot, false);
    }
    let yy = 5 + plot;
    let third = width / 3;
    box(left, yy, width, 2, 2);
    for i in 3 {
        let z = left + third * i;
        let sensor = perf_cell(-1 - i, 0);
        let tone = if sensor > 0 { sensor } else if i == 0 { signal_level(k, metric(k)) } else { 0 };
        if i > 0 {
            draw_txt(z, yy, 1, 2, "│");
            draw_txt(z, yy + 1, 1, 2, "│");
        }
        field(z + 2, yy, third - 2, 2, -19, -1 - i);
        field(z + 2, yy + 1, third - 2, 56 + tone, -20, -1 - i);
        if tone > 0 && third >= 25 && (i == 0 || k == 0) {
            draw_txt(z + third - 9, yy + 1, 8, 56 + tone, match tone { 1 => "Good", 2 => "Warning", _ => "Critical" });
        }
    }
    let body = yy + 2;
    let half = width / 2;
    for i in visible {
        let r = offset + i;
        if r >= count { break; }
        let row = body + i;
        let kind = perf_cell(r, -1);
        if kind == 1 {
            box(left, row, width, 1, 8);
            field(left + 2, row, half - 3, 13, -20, r);
            field(left + half + 2, row, width - half - 3, 8, -22, r);
        } else if kind == 2 {
            perf_pair(left + 2, row, width - 3, r, 0);
        } else {
            perf_pair(left + 2, row, half - 3, r, 0);
            perf_pair(left + half + 2, row, width - half - 3, r, 1);
        }
    }
    if count > visible && visible > 0 {
        let n = visible * visible / count;
        let size = if n > 0 { n } else { 1 };
        box(x + w - 1, body, 1, visible, 8);
        box(x + w - 1, body + offset * (visible - size) / (count - visible), 1, size, 15);
        zone(x + w - 1, body, 1, visible, 10);
    }
}
fn perf(x: i64, w: i64, h: i64) {
    let detail = datum(7);
    if detail >= 0 { perf_detail(x, w, h, detail); return; }
    let ww = (w - 3) / 2;
    let hh = (h - 5) / 4;
    for k in 8 {
        let xx = x + 1 + (k % 2) * (ww + 1);
        let yy = 4 + (k / 2) * hh;
        let bh = if hh >= 4 { hh - 1 } else { hh };
        let c = if datum(10) == 50 + k || datum(17) == k { 12 } else { 8 };
        box(xx, yy, ww, bh, c);
        draw_txt(xx + 1, yy, 9, c, mname(k));
        reading(k, xx + 11, yy, ww - 12, c == 12, true);
        if bh >= 3 { graph(k, xx + 1, yy + 1, ww - 2, bh - 2, c == 12); }
        if bh >= 2 { field(xx + 1, yy + bh - 1, ww - 2, if c == 12 { 20 } else { 8 }, -4, k); }
        zone(xx, yy, ww, bh, 50 + k);
    }
}
fn table(x: i64, w: i64, h: i64, page: i64) {
    let total = datum(2);
    let top = datum(3);
    let cur = datum(4);
    let cols = datum(5);
    let first = datum(6);
    let wide = if page == 0 { 32 } else { 36 };
    let label = if w > 106 { wide } else if w > 65 { 26 } else { 20 };
    box(x, 3, w, 1, 8);
    var offset = 0;
    var starts: i64[16] = [0; 16];
    var widths: i64[16] = [0; 16];
    for col in cols {
        if col > 0 && col < first { continue; }
        let cw = if col == 0 { label } else { prop(-1, col) };
        if w - offset < 5 || (w - offset < cw && col > first && widths[first] > 0) { break; }
        starts[col] = offset;
        widths[col] = if offset + cw > w - 1 || col == cols - 1 { w - 1 - offset } else { cw };
        let active = datum(8) == col;
        let style = if active { 9 } else { 8 };
        field(x + offset + 1, 3, widths[col] - 1, style, -5, col);
        if active { draw_txt(x + offset + widths[col] - 2, 3, 1, style, if datum(9) != 0 { "↓" } else { "↑" }); }
        zone(x + offset, 3, widths[col], 1, 70 + col);
        offset += cw;
    }
    if first > 1 { button(x, 3, 1, 8, 9, "‹"); }
    if widths[cols - 1] == 0 || (widths[cols - 1] < prop(-1, cols - 1) && first < cols - 1) { button(x + w - 2, 3, 2, 9, 9, " ›"); }
    for i in h - 6 {
        let row = top + i;
        if row >= total { break; }
        let y = 4 + i;
        let flags = prop(row, 10);
        let style = if (flags & 1) != 0 { 17 } else if row == cur { 4 } else if (flags & 2) != 0 { 12 } else if (flags & 4) != 0 { 1 } else { 0 };
        if style != 0 { box(x, y, w - 1, 1, style); }
        if style == 4 { draw_txt(x, y, 1, 18, "▏"); }
        if (flags & 1) != 0 { field(x + 1, y, w - 2, style, row, 0); }
        else {
            for c in cols {
                if widths[c] < 2 { continue; }
                let heat = if page == 0 && (flags & 4) == 0 && (style == 0 || style == 4 || style == 12) { heat_level(c, prop(row, 20 + c) * 0.001, datum(18)) } else { 0 };
                let color = if style == 0 && heat > 0 { 4 + heat } else if heat > 0 && heat <= 3 && style == 4 { 28 + heat } else if heat > 0 && heat <= 3 && style == 12 { 48 + heat } else { style };
                if heat > 0 { box(x + starts[c], y, widths[c], 1, color); }
                field(x + starts[c] + 1, y, widths[c] - 1, color, row, c);
            }
        }
        zone(x, y, w - 1, 1, 1000 + row);
    }
    if total == 0 { field(x + 2, 6, w - 4, 1, -2, 3); }
    if total > h - 6 {
        box(x + w - 1, 4, 1, h - 6, 8);
        let size = if (h - 6) * (h - 6) / total < 1 { 1 } else { (h - 6) * (h - 6) / total };
        box(x + w - 1, 4 + top * (h - 6 - size) / (total - (h - 6)), 1, size, 15);
        zone(x + w - 1, 4, 1, h - 6, 10);
    }
}
// The host supplies page counts from a single working-set snapshot.
// Render by logical line so a short window can still show every item.
fn memory_plot(x: i64, y: i64, w: i64, row: i64) {
    let scale = self_metric(3);
    box(x, y, w, 1, 8);
    if scale < 1 || w < 2 { return; }
    var line: u8[>..] = [];
    for i in w {
        let age = (w - i - 1) * 60 / w;
        let v = self_metric(79 - age);
        let n = v * 24 / scale - (2 - row) * 8;
        bar(line, if n < 0 { 0 } else if n > 8 { 8 } else { n }, datum(11));
    }
    draw_txt(x, y, w, 41, line);
}
fn stats_line(x: i64, y: i64, w: i64, r: i64) {
    let state = self_metric(2);
    if r == 0 {
        field(x + 1, y, w - 15, 0, -6, 0);
        draw_txt(x + w - 11, y, 11, if state == 0 { 26 } else { 25 }, if state == 0 { "▪ No sample" } else { "     ▪ Live" });
    } else if r <= 3 {
        for k in 4 {
            let left = x + k * (w + 1) / 4;
            let ww = (k + 1) * (w + 1) / 4 - k * (w + 1) / 4 - 1;
            box(left, y, ww, 1, 8);
            if r == 1 {
                let title = match k { 0 => "Private RAM", 1 => "Shareable RAM", 2 => "Total RAM", _ => "Private commit" };
                draw_txt(left + 1, y, ww - 1, 8, title);
            } else if r == 2 {
                field(left + 1, y, ww - 1, if k == 0 { 32 + state } else { 9 }, -6, k + 1);
            } else if k == 3 {
                draw_txt(left + 1, y, ww - 1, 8, "May be paged");
            } else { field(left + 1, y, ww - 1, 8, -6, 5 + k); }
        }
    } else if r == 5 {
        box(x, y, w, 1, 8);
        draw_txt(x + 1, y, 18, 9, "Private RAM  60 s");
        field(x + w - 44, y, 44, 8, -6, 8);
    } else if r >= 6 && r <= 8 {
        memory_plot(x, y, w, r - 6);
    } else if r >= 10 && r < 20 {
        let a = if w < 75 { 39 } else { w * 58 / 100 };
        let right = x + a + 2;
        let b = w - a - 2;
        if r == 10 {
            box(x, y, a, 1, 8);
            box(right, y, b, 1, 8);
            draw_txt(x + 1, y, a - 1, 9, "Private RAM by use");
            draw_txt(x + a - 18, y, 18, 8, "   Size      Share");
            draw_txt(right + 1, y, b - 1, 9, "Process activity");
        } else {
            let i = r - 11;
            if i == 8 {
                button(x, y, 17, 18, 13, " Other private ›");
                zone(x, y, a, 1, 18);
            } else { field(x + 1, y, 16, 0, -7, i); }
            let width = a - 37;
            let value = self_metric(4 + i);
            if width >= 3 {
                let n = (width * value + 500) / 1000;
                var track: u8[>..] = [];
                for j in width { track.append("▬"); }
                draw_txt(x + 17, y, width, 19, track);
                if value > 0 {
                    let filled = if n < 1 { 1 } else { n };
                    var part: u8[>..] = [];
                    for j in filled { part.append("▬"); }
                    draw_txt(x + 17, y, filled, 13, part);
                }
            }
            field(x + a - 19, y, 11, 0, -6, 9 + i);
            field(x + a - 6, y, 6, 1, -6, 27 + i);
            field(right + 1, y, b - 14, 1, -8, i);
            field(right + b - 13, y, 13, if i == 0 || i == 2 { 22 } else { 0 }, -6, 18 + i);
        }
    }
}
fn private_line(x: i64, y: i64, w: i64, r: i64) {
    if r == 0 {
        field(x + 1, y, w - 27, 0, -13, 0);
        field(x + w - 25, y, 25, 1, -13, 7);
    } else if r == 1 || r == 2 {
        for k in 4 {
            let left = x + k * (w + 1) / 4;
            let ww = (k + 1) * (w + 1) / 4 - k * (w + 1) / 4 - 1;
            box(left, y, ww, 1, 8);
            if r == 1 {
                let title = match k { 0 => "Other private", 1 => "Of private RAM", 2 => "Default heap", _ => "Unclassified" };
                draw_txt(left + 1, y, ww - 1, 8, title);
            } else {
                field(left + 1, y, ww - 1, if k == 0 { 13 } else { 9 }, -13, k + 1);
            }
        }
    } else if r == 4 {
        box(x, y, w, 1, 8);
        draw_txt(x + 1, y, 17, 9, "Page group");
        draw_txt(x + 19, y, 10, 8, "      Size");
        draw_txt(x + 31, y, 10, 8, "Of Other");
        draw_txt(x + 42, y, 11, 8, "Of private");
        if w >= 88 { draw_txt(x + 55, y, w - 55, 8, "Description"); }
    } else if r >= 5 && r <= 14 {
        let k = r - 5;
        field(x + 1, y, 18, if k < 4 { 22 } else { 0 }, -14, k);
        field(x + 19, y, 10, 0, -15, k);
        field(x + 33, y, 6, 0, -16, k);
        field(x + 46, y, 6, 1, -17, k);
        if w >= 88 { field(x + 55, y, w - 55, 1, -18, k); }
    } else if r == 16 {
        box(x, y, w, 1, 8);
        draw_txt(x + 1, y, w - 1, 9, "Default heap   /   Block usage");
    } else if r == 17 || r == 18 {
        field(x + 1, y, w - 1, if r == 17 { 0 } else { 1 }, -13, r - 12);
    } else if r == 20 {
        draw_txt(x + 1, y, w - 1, 1, "* Estimated from memory addresses.");
    }
}
fn about_line(x: i64, y: i64, w: i64, r: i64) {
    if r < 4 {
        box(x, y, w, 1, 8);
        if r >= 1 {
            for k in 3 {
                if r + k >= 3 {
                    draw_txt(x + 2 + k * 3, y, 2, 33, "██");
                }
            }
        }
        if r == 1 {
            draw_txt(x + 14, y, 12, 9, "Taskmgr++");
            field(x + 26, y, w - 27, 13, -6, 36);
        } else if r == 2 {
            draw_txt(x + 14, y, w - 15, 8, if w >= 63 { "Portable process and hardware monitor for Windows" } else { "Process and hardware monitor" });
        } else if r == 3 {
            draw_txt(x + 14, y, 12, 8, "Developer");
            field(x + 26, y, w - 27, 13, -6, 50);
        }
    } else if r == 5 || r == 12 {
        box(x, y, w, 1, 8);
        draw_txt(x + 1, y, w - 1, 9, if r == 5 { "Application" } else { "Monitoring" });
    } else if (r >= 6 && r <= 10) || (r >= 13 && r <= 16) {
        let title = match r { 6 => "Built with", 7 => "Operating system", 8 => "Theme & font", 9 => "Window", 10 => "Process ID", 13 => "Process list", 14 => "Hardware counters", 15 => "I/O tracing", _ => "Refresh interval" };
        draw_txt(x + 1, y, 19, 1, title);
        if r == 6 { draw_txt(x + 22, y, w - 23, 0, "Goose 2026.4   /   C17   /   Win32 GDI"); }
        else { field(x + 22, y, w - 22, 0, -6, if r == 10 { 45 } else if r >= 13 { 27 + r } else { 30 + r }); }
    } else if r == 17 {
        draw_txt(x + 1, y, 19, 1, "Graph history");
        field(x + 22, y, w - 22, 0, -6, 44);
    } else if r == 19 {
        button(x, y, 16, 19, 13, " L  Licenses ›");
    }
}
fn memory_map(x: i64, w: i64, h: i64) {
    let rows = self_metric(1) - 3;
    let start = self_metric(0);
    let by_private = self_metric(14) != 0;
    let visible = h - 8;
    if visible < 1 { return; }
    field(x + 1, 3, w - 22, 0, -6, 46);
    button(x + w - 20, 3, 20, 17, 13, if by_private { " S Sort by total" } else { " S Sort by private" });
    let left = w - 45;
    box(x, 4, w, 1, 8);
    draw_txt(x + 1, 4, left - 1, 9, "Module or buffer");
    draw_txt(x + left, 4, 14, if by_private { 9 } else { 8 }, if by_private { "   Private ↓" } else { "   Private" });
    draw_txt(x + left + 15, 4, 14, 8, " Shareable");
    draw_txt(x + left + 30, 4, 14, if by_private { 8 } else { 9 }, if by_private { "     Total" } else { "     Total ↓" });
    box(x, 5, w, 1, 2);
    draw_txt(x + 1, 5, left - 1, 3, "Taskmgr++ total");
    for k in 3 { field(x + left + 15 * k, 5, 13, 3, -6, 47 + k); }
    for i in visible {
        let n = start + i;
        if n >= rows { break; }
        let y = 6 + i;
        field(x + 1, y, left - 2, 0, -9, n);
        for k in 3 {
            let focused = if by_private { k == 0 } else { k == 2 };
            field(x + left + 15 * k, y, 13, if focused { 22 } else { 1 }, -10 - k, n);
        }
    }
    if rows > visible {
        let n = visible * visible / rows;
        let size = if n > 0 { n } else { 1 };
        box(x + w + 1, 6, 1, visible, 8);
        box(x + w + 1, 6 + start * (visible - size) / (rows - visible), 1, size, 15);
    }
}
fn report_page(s: i64, w: i64, h: i64, p: i64) {
    let count = self_metric(1);
    let first = self_metric(0);
    let width = w - 3;
    if h < 6 || width < 1 { return; }
    if p == 11 && self_metric(13) != 0 { memory_map(s + 1, width, h); return; }
    for i in h - 5 {
        let r = first + i;
        if r >= count { break; }
        if p == 11 && self_metric(15) != 0 { private_line(s + 1, i + 3, width, r); }
        else if p == 11 { stats_line(s + 1, i + 3, width, r); }
        else { about_line(s + 1, i + 3, width, r); }
    }
    if count > h - 5 {
        let visible = h - 5;
        let n = visible * visible / count;
        let size = if n > 0 { n } else { 1 };
        box(s + w - 1, 3, 1, visible, 8);
        box(s + w - 1, 3 + first * (visible - size) / (count - visible), 1, size, 15);
    }
}
export fn render_grid(w: i64, h: i64) {
    let page = datum(0);
    let mini = datum(1);
    chrome(w, page, mini);
    summary(w, mini);
    if mini != 0 { return; }
    let s = datum(14);
    side(h, page, s);
    if page == 1 { perf(s, w - s, h); }
    else if page >= 11 { report_page(s, w - s, h, page); }
    else { table(s, w - s, h, page); }
    box(s, h - 2, w - s, 1, 2);
    field(s + 1, h - 2, w - s - 1, 2, -2, 0);
    box(0, h - 1, w, 1, 8);
    if page == 1 {
        if datum(7) >= 0 {
            button(0, h - 1, 15, 49, 9, " Esc Overview");
            button(15, h - 1, 12, 14, 8, " F5 Refresh");
            if datum(20) > datum(22) {
                button(27, h - 1, 9, 58, 9, " PgUp ↑");
                button(36, h - 1, 9, 59, 9, " PgDn ↓");
            } else { draw_txt(28, h - 1, 16, 8, "← → Switch"); }
        } else {
            button(0, h - 1, 15, 11, 9, " Enter Details");
            draw_txt(16, h - 1, 15, 8, "←↑↓→ Select");
            button(32, h - 1, 12, 14, 8, " F5 Refresh");
        }
        button(45, h - 1, 10, 6, 8, " F8 Mini");
        if w >= 88 { button(55, h - 1, 18, 12, 8, " Ctrl+K Commands"); }
        button(w - 10, h - 1, 10, 13, 8, " F1 Help");
        return;
    }
    if page >= 11 {
        button(0, h - 1, 12, 14, 9, " F5 Refresh");
        button(12, h - 1, 13, 15, 8, " Ctrl+C Copy");
        button(25, h - 1, 18, if page == 11 { 32 } else { 31 }, 9, if page == 11 { " Enter About" } else { " Enter Statistics" });
        if page == 11 {
            button(43, h - 1, 16, 16, 13, if self_metric(13) != 0 { " M Overview" } else { " M Memory map" });
            if w >= 88 { button(59, h - 1, 18, 18, 13, if self_metric(15) != 0 { " O Overview" } else { " O Other private" }); }
            if w >= 98 { button(77, h - 1, 10, 6, 8, " F8 Mini"); }
            if w >= 115 { button(87, h - 1, 17, 12, 8, " Ctrl+K Commands"); }
        } else {
            button(43, h - 1, 10, 6, 8, " F8 Mini");
            button(53, h - 1, 11, 12, 8, " Ctrl+K");
        }
        if w >= 74 { button(w - 10, h - 1, 10, 13, 8, " F1 Help"); }
        return;
    }
    button(0, h - 1, 11, 7, 9, "  / Search");
    button(11, h - 1, 12, 5, if datum(15) != 0 { 34 } else { 8 }, if datum(15) != 0 { " F6 Resume" } else { " F6 Freeze" });
    button(23, h - 1, 10, 6, 8, " F8 Mini");
    button(33, h - 1, 14, 11, if page == 0 || page == 5 { 35 } else { 9 }, if page == 0 || page == 5 { " F9 End task" } else { " Enter Open" });
    button(47, h - 1, 17, 12, 8, " Ctrl+K Commands");
    if w >= 75 { button(w - 10, h - 1, 10, 13, 8, " F1 Help"); }
}
fn main() {}
