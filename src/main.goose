// SPDX-License-Identifier: GPL-3.0-only
// Goose application entry points. Native snapshots and Windows text are
// borrowed synchronously. All OS resources stay with the platform layer.
import std;
import monitor;
import sensors;
import model;
import view;
import actions;
import navigation;
import interaction;
import grid;
import tables;
import details;
import statistics;
import application;
import session;
import text;
import paint;
import popups;
import dashboard;
import reports;
import operations;
import review;
import commands;

import composition;
extern fn cpu_graph() -> i64;
// Metric readings are shared with the history ring.

// signal_percent publishes -1 or 0..100. Keep all 600 seconds losslessly.
var history: i8[600][8] = [[-1; 600]; 8];
var pos:     i64         = 0;
var npoints: i64         = 0;
var thermal_source: i64 = -1;
fn cpu_colors(cv: Canvas&) -> bool { cv.state.cpuGraph != 0 && cv.state.thermal != 0 }
fn reading_level(cv: Canvas&, k: i64, v: i64) -> i64 {
    if k == 6 && cpu_colors(cv) { temperature_level(v) } else { signal_level(k, v) }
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
    let source = cpu_graph();
    if thermal_source != source {
        if thermal_source >= 0 { for i in 600 { history[6][i] = -1; } }
        thermal_source = source;
    }
    for k in 8 { history[k][pos] = metric(k) as i8; }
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
fn reading(cv: Canvas&, k: i64, x: i64, y: i64, w: i64, focus: bool, show: bool) {
    let state = reading_level(cv, k, metric(k));
    let color = if focus { 36 } else { 32 };
    field(cv, x, y, w, color + state, -1, k);
    if show && state != 0 && w >= 17 {
        let name = match state { 1 => "Good", 2 => "Warning", _ => "Critical" };
        let name_width = match state { 1 => 4, 2 => 7, _ => 8 };
        draw_txt(cv.surface, x + w - name_width, y, name_width, color + state, name);
    }
}
fn graph(cv: Canvas&, k: i64, x: i64, y: i64, w: i64, h: i64, focus: bool) {
    if w < 1 || h < 1 { return; }
    let span = cv.state.span;
    let mode = cv.state.graph;
    let cpu_temp = k == 6 && cpu_colors(cv);
    let same_source = k != 6 || thermal_source == cv.state.cpuGraph;
    for j in h {
        var line: u8[>..] = [];
        var start = 0;
        var ink = -1;
        let base = if focus { 44 } else { 40 };
        for i in w {
            let age = (w - 1 - i) * span / w;
            var v = if !same_source || age >= npoints { -1 } else { history[k][(pos + 599 - age) % 600] as i64 };
            if i == w - 1 { v = metric(k); }
            let l = level(v, h * 8) - (h - j - 1) * 8;
            let signal = if cpu_temp { temperature_level(v) } else { signal_level(k, v) };
            let next = if cpu_temp || signal >= 2 || i == w - 1 { base + signal } else { base };
            if next != ink {
                if i > start { draw_txt(cv.surface, x + start, y + j, i - start, ink, line); }
                line = [];
                start = i;
                ink = next;
            }
            bar(line, if l < 0 { 0 } else if l > 8 { 8 } else { l }, mode);
        }
        draw_txt(cv.surface, x + start, y + j, w - start, ink, line);
    }
}
fn mname(p: i64) -> u8[:] {
    match p { 0 => "CPU", 1 => "Memory", 2 => "GPU", 3 => "Disk", 4 => "Network", 5 => "Battery", 6 => "Thermal", _ => "System" }
}
fn button(cv: Canvas&, x: i64, y: i64, w: i64, cmd: i64, style: i64, label: const u8[:]) {
    let color = if cv.state.hot == cmd { if cmd == 3 { 16 } else { 12 } } else { style };
    box(cv.surface, x, y, w, 1, color);
    draw_txt(cv.surface, x, y, w, color, label);
    zone(cv.surface, x, y, w, 1, cmd);
}
fn chrome(cv: Canvas&, w: i64, page: i64, mini: i64) {
    box(cv.surface, 0, 0, w, 1, 2);
    draw_txt(cv.surface, 1, 0, 12, 3, "▰ Taskmgr++");
    if w > 46 { draw_txt(cv.surface, 15, 0, w - 35, 2, if mini != 0 { "Mini mode" } else { page_name(page) }); }
    button(cv, w - 15, 0, 5, 1, 2, "  ─  ");
    button(cv, w - 10, 0, 5, 2, 2, if cv.state.maximized != 0 { "  ◇  " } else { "  □  " });
    button(cv, w - 5, 0, 5, 3, 2, "  ×  ");
}
fn summary(cv: Canvas&, w: i64, mini: i64) {
    let count = if w < 78 { 4 } else if w < 100 { 5 } else { 6 };
    let step = w / count;
    box(cv.surface, 0, 1, w, 2, 8);
    for i in count {
        let k = match i { 0 => 0, 1 => 1, 2 => 3, 3 => 2, 4 => 4, _ => 5 };
        let x = i * step;
        let size = if i == count - 1 { w - x } else { step };
        if i != 0 { draw_txt(cv.surface, x, 1, 1, 19, "│"); draw_txt(cv.surface, x, 2, 1, 19, "│"); }
        draw_txt(cv.surface, x + 2, 1, size - 2, 8, mname(k));
        if k == 1 {
            field(cv, x + 2, 2, size - 2, 32 + reading_level(cv, k, metric(k)), -24, k);
        } else {
            reading(cv, k, x + 2, 2, size - 2, false, false);
        }
        if k == 0 && size >= 15 {
            let tone = reading_level(cv, 6, metric(6));
            field(cv, x + 7, 2, size - 8, if tone > 0 { 32 + tone } else { 9 }, -23, 0);
        }
        if size >= 17 && k != 4 { graph(cv, k, x + size - 8, 1, 7, 1, false); }
        zone(cv.surface, x, 1, size, 2, 50 + k);
    }
    if mini != 0 {
        field(cv, 1, 3, w - 15, 1, -2, 1);
        button(cv, w - 14, 3, 14, 6, 8, "  F8  Expand ");
    }
}
fn side(cv: Canvas&, h: i64, p: i64, s: i64) {
    if s == 0 { return; }
    box(cv.surface, 0, 3, s, h - 4, 2);
    if h >= 18 { button(cv, 0, 3, s, 4, 2, if s == 4 { " »" } else { "  ‹  Collapse" }); }
    let first_y = if h < 18 { 3 } else { 4 };
    for i in 13 {
        let y = first_y + i;
        if y >= h - 1 { break; }
        let title = if s == 4 { str(" ", i + 1) } else { str(if p == i { "  › " } else { "    " }, page_name(i)) };
        button(cv, 0, y, s, 20 + i, if p == i { 14 } else { 2 }, title);
        if p == i { draw_txt(cv.surface, 0, y, 1, 18, "▏"); }
    }
    if h >= 20 && s > 4 { button(cv, 0, h - 3, s, 6, 2, "    Mini mode"); }
}
fn perf_pair(cv: Canvas&, x: i64, y: i64, w: i64, r: i64, side: i64) {
    let v = perf_cell(cv, r, side);
    let col = -19 - side * 2;
    let label = if w < 44 { 20 } else { 21 };
    field(cv, x, y, label - 1, 1, col, r);
    if v >= 0 && w >= 37 {
        let n = w - label - 9;
        let filled = (v * n + 50) / 100;
        let color = 24 + signal_level(0, v);
        for i in n {
            if i < filled { draw_txt(cv.surface, x + label + i, y, 1, color, "█"); }
            else { draw_txt(cv.surface, x + label + i, y, 1, 11, "·"); }
        }
        field(cv, x + w - 7, y, 7, color, col - 1, r);
    } else {
        field(cv, x + label, y, w - label, 0, col - 1, r);
    }
}
fn perf_detail(cv: Canvas&, x: i64, w: i64, h: i64, k: i64) {
    let plot = cv.state.plot;
    let visible = cv.state.visible;
    let offset = cv.state.offset;
    let count = cv.state.count;
    let left = x + 1;
    let width = w - 3;
    let back = if w >= 75 { 12 } else { 8 };
    box(cv.surface, left, 3, width, 1, 2);
    button(cv, left, 3, back, 49, 3, if back == 12 { " ‹ Overview" } else { " ‹ Back" });
    let gapSize = if w >= 96 { 2 } else if w >= 82 { 1 } else { 0 };
    var at = left + back;
    for i in 8 {
        let n = match i { 0 => 5, 2 => 5, 1 => 8, 7 => 8, 3 => 6, _ => 9 };
        let title = str(if gapSize == 2 { "  " } else { " " }, mname(i));
        button(cv, at, 3, n + gapSize, 50 + i, if i == k { 14 } else { 2 }, title);
        at = at + n + gapSize;
    }
    box(cv.surface, left, 4, width, 1 + plot, 8);
    let scale = k == 6 && cpu_colors(cv) && width >= 86;
    field(cv, left + 2, 4, width - (if scale { 43 } else if k == 1 { 41 } else { 17 }), 9, -20, -4);
    if k == 1 {
        button(cv, left + width - 39, 4, 23, 60, 14, " Reduce memory  Ctrl+R ");
    }
    if scale {
        let start = left + width - 40;
        draw_txt(cv.surface, start, 4, 6, 33, str("<", warm_celsius(), "°C"));
        draw_txt(cv.surface, start + 7, 4, 8, 34, str(warm_celsius(), "–", hot_celsius() - 1, "°C"));
        draw_txt(cv.surface, start + 16, 4, 7, 35, str(hot_celsius(), "°C+"));
    }
    if plot > 0 {
        draw_txt(cv.surface, left + width - 14, 4, 14, 8, str(cv.state.span, " s history"));
        graph(cv, k, left + 1, 5, width - 2, plot, false);
    }
    let yy = 5 + plot;
    let third = width / 3;
    box(cv.surface, left, yy, width, 2, 2);
    for i in 3 {
        let z = left + third * i;
        let sensor = perf_cell(cv, -1 - i, 0);
        let tone = if sensor > 0 { sensor } else if i == 0 { signal_level(k, metric(k)) } else { 0 };
        if i > 0 {
            draw_txt(cv.surface, z, yy, 1, 2, "│");
            draw_txt(cv.surface, z, yy + 1, 1, 2, "│");
        }
        field(cv, z + 2, yy, third - 2, 2, -19, -1 - i);
        field(cv, z + 2, yy + 1, third - 2, 56 + tone, -20, -1 - i);
        if tone > 0 && third >= 25 && (i == 0 || k == 0) {
            draw_txt(cv.surface, z + third - 9, yy + 1, 8, 56 + tone, match tone { 1 => "Good", 2 => "Warning", _ => "Critical" });
        }
    }
    let body = yy + 2;
    let half = width / 2;
    for i in visible {
        let r = offset + i;
        if r >= count { break; }
        let row = body + i;
        let kind = perf_cell(cv, r, -1);
        if kind == 1 {
            box(cv.surface, left, row, width, 1, 8);
            field(cv, left + 2, row, half - 3, 13, -20, r);
            field(cv, left + half + 2, row, width - half - 3, 8, -22, r);
        } else if kind == 2 {
            perf_pair(cv, left + 2, row, width - 3, r, 0);
        } else {
            perf_pair(cv, left + 2, row, half - 3, r, 0);
            perf_pair(cv, left + half + 2, row, width - half - 3, r, 1);
        }
    }
    if count > visible && visible > 0 {
        let n = visible * visible / count;
        let size = if n > 0 { n } else { 1 };
        box(cv.surface, x + w - 1, body, 1, visible, 8);
        box(cv.surface, x + w - 1, body + offset * (visible - size) / (count - visible), 1, size, 15);
        zone(cv.surface, x + w - 1, body, 1, visible, 10);
    }
}
fn perf(cv: Canvas&, x: i64, w: i64, h: i64) {
    let detail = cv.state.detail;
    if detail >= 0 { perf_detail(cv, x, w, h, detail); return; }
    let ww = (w - 3) / 2;
    let hh = (h - 5) / 4;
    for k in 8 {
        let xx = x + 1 + (k % 2) * (ww + 1);
        let yy = 4 + (k / 2) * hh;
        let bh = if hh >= 4 { hh - 1 } else { hh };
        let c = if cv.state.hot == 50 + k || cv.state.panel == k { 12 } else { 8 };
        box(cv.surface, xx, yy, ww, bh, c);
        draw_txt(cv.surface, xx + 1, yy, 9, c, mname(k));
        reading(cv, k, xx + 11, yy, ww - 12, c == 12, true);
        if bh >= 3 { graph(cv, k, xx + 1, yy + 1, ww - 2, bh - 2, c == 12); }
        if bh >= 2 { field(cv, xx + 1, yy + bh - 1, ww - 2, if c == 12 { 20 } else { 8 }, -4, k); }
        zone(cv.surface, xx, yy, ww, bh, 50 + k);
    }
}
fn table(cv: Canvas&, x: i64, w: i64, h: i64, page: i64) {
    let total = cv.state.total;
    let top = cv.state.top;
    let cur = cv.state.cursor;
    let cols = cv.state.cols;
    let first = cv.state.first;
    let wide = if page == 0 { 32 } else { 36 };
    let label = if w > 106 { wide } else if w > 65 { 26 } else { 20 };
    box(cv.surface, x, 3, w, 1, 8);
    var offset = 0;
    var starts: i64[16] = [0; 16];
    var widths: i64[16] = [0; 16];
    for col in cols {
        if col > 0 && col < first { continue; }
        let cw = if col == 0 { label } else { prop(cv, -1, col) };
        if w - offset < 5 || (w - offset < cw && col > first && widths[first] > 0) { break; }
        starts[col] = offset;
        widths[col] = if offset + cw > w - 1 || col == cols - 1 { w - 1 - offset } else { cw };
        let active = cv.state.sort == col;
        let style = if active { 9 } else { 8 };
        field(cv, x + offset + 1, 3, widths[col] - 1, style, -5, col);
        if active { draw_txt(cv.surface, x + offset + widths[col] - 2, 3, 1, style, if cv.state.descending != 0 { "↓" } else { "↑" }); }
        zone(cv.surface, x + offset, 3, widths[col], 1, 70 + col);
        offset += cw;
    }
    if first > 1 { button(cv, x, 3, 1, 8, 9, "‹"); }
    if widths[cols - 1] == 0 || (widths[cols - 1] < prop(cv, -1, cols - 1) && first < cols - 1) { button(cv, x + w - 2, 3, 2, 9, 9, " ›"); }
    for i in h - 6 {
        let row = top + i;
        if row >= total { break; }
        let y = 4 + i;
        let flags = prop(cv, row, 10);
        let style = if (flags & 1) != 0 { 17 } else if row == cur { 4 } else if (flags & 2) != 0 { 12 } else if (flags & 4) != 0 { 1 } else { 0 };
        if style != 0 { box(cv.surface, x, y, w - 1, 1, style); }
        if style == 4 { draw_txt(cv.surface, x, y, 1, 18, "▏"); }
        if (flags & 1) != 0 { field(cv, x + 1, y, w - 2, style, row, 0); }
        else {
            for c in cols {
                if widths[c] < 2 { continue; }
                let heat = if page == 0 && (flags & 4) == 0 && (style == 0 || style == 4 || style == 12) { heat_level(c, prop(cv, row, 20 + c) * 0.001, cv.state.ram) } else { 0 };
                let color = if style == 0 && heat > 0 { 4 + heat } else if heat > 0 && heat <= 3 && style == 4 { 28 + heat } else if heat > 0 && heat <= 3 && style == 12 { 48 + heat } else { style };
                if heat > 0 { box(cv.surface, x + starts[c], y, widths[c], 1, color); }
                field(cv, x + starts[c] + 1, y, widths[c] - 1, color, row, c);
            }
        }
        zone(cv.surface, x, y, w - 1, 1, 1000 + row);
    }
    if total == 0 { field(cv, x + 2, 6, w - 4, 1, -2, 3); }
    if total > h - 6 {
        box(cv.surface, x + w - 1, 4, 1, h - 6, 8);
        let size = if (h - 6) * (h - 6) / total < 1 { 1 } else { (h - 6) * (h - 6) / total };
        box(cv.surface, x + w - 1, 4 + top * (h - 6 - size) / (total - (h - 6)), 1, size, 15);
        zone(cv.surface, x + w - 1, 4, 1, h - 6, 10);
    }
}
// The host supplies page counts from a single working-set snapshot.
// Render by logical line so a short window can still show every item.
fn memory_plot(cv: Canvas&, x: i64, y: i64, w: i64, row: i64) {
    let scale = self_metric(cv, 3);
    box(cv.surface, x, y, w, 1, 8);
    if scale < 1 || w < 2 { return; }
    var line: u8[>..] = [];
    for i in w {
        let age = (w - i - 1) * 60 / w;
        let v = self_metric(cv, 79 - age);
        let n = v * 24 / scale - (2 - row) * 8;
        bar(line, if n < 0 { 0 } else if n > 8 { 8 } else { n }, cv.state.graph);
    }
    draw_txt(cv.surface, x, y, w, 41, line);
}
fn stats_line(cv: Canvas&, x: i64, y: i64, w: i64, r: i64) {
    let state = self_metric(cv, 2);
    if r == 0 {
        field(cv, x + 1, y, w - 15, 0, -6, 0);
        draw_txt(cv.surface, x + w - 11, y, 11, if state == 0 { 26 } else { 25 }, if state == 0 { "▪ No sample" } else { "     ▪ Live" });
    } else if r <= 3 {
        for k in 4 {
            let left = x + k * (w + 1) / 4;
            let ww = (k + 1) * (w + 1) / 4 - k * (w + 1) / 4 - 1;
            box(cv.surface, left, y, ww, 1, 8);
            if r == 1 {
                let title = match k { 0 => "Private RAM", 1 => "Shareable RAM", 2 => "Total RAM", _ => "Private commit" };
                draw_txt(cv.surface, left + 1, y, ww - 1, 8, title);
            } else if r == 2 {
                field(cv, left + 1, y, ww - 1, if k == 0 { 32 + state } else { 9 }, -6, k + 1);
            } else if k == 3 {
                draw_txt(cv.surface, left + 1, y, ww - 1, 8, "May be paged");
            } else { field(cv, left + 1, y, ww - 1, 8, -6, 5 + k); }
        }
    } else if r == 5 {
        box(cv.surface, x, y, w, 1, 8);
        draw_txt(cv.surface, x + 1, y, 18, 9, "Private RAM  60 s");
        field(cv, x + w - 44, y, 44, 8, -6, 8);
    } else if r >= 6 && r <= 8 {
        memory_plot(cv, x, y, w, r - 6);
    } else if r >= 10 && r < 20 {
        let a = if w < 75 { 39 } else { w * 58 / 100 };
        let right = x + a + 2;
        let b = w - a - 2;
        if r == 10 {
            box(cv.surface, x, y, a, 1, 8);
            box(cv.surface, right, y, b, 1, 8);
            draw_txt(cv.surface, x + 1, y, a - 1, 9, "Private RAM by use");
            draw_txt(cv.surface, x + a - 18, y, 18, 8, "   Size      Share");
            draw_txt(cv.surface, right + 1, y, b - 1, 9, "Process activity");
        } else {
            let i = r - 11;
            if i == 8 {
                button(cv, x, y, 17, 18, 13, " Other private ›");
                zone(cv.surface, x, y, a, 1, 18);
            } else { field(cv, x + 1, y, 16, 0, -7, i); }
            let width = a - 37;
            let value = self_metric(cv, 4 + i);
            if width >= 3 {
                let n = (width * value + 500) / 1000;
                var track: u8[>..] = [];
                for j in width { track.append("▬"); }
                draw_txt(cv.surface, x + 17, y, width, 19, track);
                if value > 0 {
                    let filled = if n < 1 { 1 } else { n };
                    var part: u8[>..] = [];
                    for j in filled { part.append("▬"); }
                    draw_txt(cv.surface, x + 17, y, filled, 13, part);
                }
            }
            field(cv, x + a - 19, y, 11, 0, -6, 9 + i);
            field(cv, x + a - 6, y, 6, 1, -6, 27 + i);
            field(cv, right + 1, y, b - 14, 1, -8, i);
            field(cv, right + b - 13, y, 13, if i == 0 || i == 2 { 22 } else { 0 }, -6, 18 + i);
        }
    }
}
fn private_line(cv: Canvas&, x: i64, y: i64, w: i64, r: i64) {
    if r == 0 {
        field(cv, x + 1, y, w - 27, 0, -13, 0);
        field(cv, x + w - 25, y, 25, 1, -13, 7);
    } else if r == 1 || r == 2 {
        for k in 4 {
            let left = x + k * (w + 1) / 4;
            let ww = (k + 1) * (w + 1) / 4 - k * (w + 1) / 4 - 1;
            box(cv.surface, left, y, ww, 1, 8);
            if r == 1 {
                let title = match k { 0 => "Other private", 1 => "Of private RAM", 2 => "Default heap", _ => "Unclassified" };
                draw_txt(cv.surface, left + 1, y, ww - 1, 8, title);
            } else {
                field(cv, left + 1, y, ww - 1, if k == 0 { 13 } else { 9 }, -13, k + 1);
            }
        }
    } else if r == 4 {
        box(cv.surface, x, y, w, 1, 8);
        draw_txt(cv.surface, x + 1, y, 17, 9, "Page group");
        draw_txt(cv.surface, x + 19, y, 10, 8, "      Size");
        draw_txt(cv.surface, x + 31, y, 10, 8, "Of Other");
        draw_txt(cv.surface, x + 42, y, 11, 8, "Of private");
        if w >= 88 { draw_txt(cv.surface, x + 55, y, w - 55, 8, "Description"); }
    } else if r >= 5 && r <= 14 {
        let k = r - 5;
        field(cv, x + 1, y, 18, if k < 4 { 22 } else { 0 }, -14, k);
        field(cv, x + 19, y, 10, 0, -15, k);
        field(cv, x + 33, y, 6, 0, -16, k);
        field(cv, x + 46, y, 6, 1, -17, k);
        if w >= 88 { field(cv, x + 55, y, w - 55, 1, -18, k); }
    } else if r == 16 {
        box(cv.surface, x, y, w, 1, 8);
        draw_txt(cv.surface, x + 1, y, w - 1, 9, "Default heap   /   Block usage");
    } else if r == 17 || r == 18 {
        field(cv, x + 1, y, w - 1, if r == 17 { 0 } else { 1 }, -13, r - 12);
    } else if r == 20 {
        draw_txt(cv.surface, x + 1, y, w - 1, 1, "* Estimated from memory addresses.");
    }
}
fn about_line(cv: Canvas&, x: i64, y: i64, w: i64, r: i64) {
    if r < 4 {
        box(cv.surface, x, y, w, 1, 8);
        if r >= 1 {
            for k in 3 {
                if r + k >= 3 {
                    draw_txt(cv.surface, x + 2 + k * 3, y, 2, 33, "██");
                }
            }
        }
        if r == 1 {
            draw_txt(cv.surface, x + 14, y, 12, 9, "Taskmgr++");
            field(cv, x + 26, y, w - 27, 13, -6, 36);
        } else if r == 2 {
            draw_txt(cv.surface, x + 14, y, w - 15, 8, if w >= 63 { "Portable process and hardware monitor for Windows" } else { "Process and hardware monitor" });
        } else if r == 3 {
            draw_txt(cv.surface, x + 14, y, 12, 8, "Developer");
            field(cv, x + 26, y, w - 27, 13, -6, 50);
        }
    } else if r == 5 || r == 12 {
        box(cv.surface, x, y, w, 1, 8);
        draw_txt(cv.surface, x + 1, y, w - 1, 9, if r == 5 { "Application" } else { "Monitoring" });
    } else if (r >= 6 && r <= 10) || (r >= 13 && r <= 16) {
        let title = match r { 6 => "Built with", 7 => "Operating system", 8 => "Theme & font", 9 => "Window", 10 => "Process ID", 13 => "Process list", 14 => "Hardware counters", 15 => "I/O tracing", _ => "Refresh interval" };
        draw_txt(cv.surface, x + 1, y, 19, 1, title);
        if r == 6 { draw_txt(cv.surface, x + 22, y, w - 23, 0, "Goose 2026.4   /   C17   /   Win32 GDI"); }
        else { field(cv, x + 22, y, w - 22, 0, -6, if r == 10 { 45 } else if r >= 13 { 27 + r } else { 30 + r }); }
    } else if r == 17 {
        draw_txt(cv.surface, x + 1, y, 19, 1, "Graph history");
        field(cv, x + 22, y, w - 22, 0, -6, 44);
    } else if r == 19 {
        button(cv, x, y, 16, 19, 13, " L  Licenses ›");
    }
}
fn memory_map(cv: Canvas&, x: i64, w: i64, h: i64) {
    let rows = self_metric(cv, 1) - 3;
    let start = self_metric(cv, 0);
    let by_private = self_metric(cv, 14) != 0;
    let visible = h - 8;
    if visible < 1 { return; }
    field(cv, x + 1, 3, w - 22, 0, -6, 46);
    button(cv, x + w - 20, 3, 20, 17, 13, if by_private { " S Sort by total" } else { " S Sort by private" });
    let left = w - 45;
    box(cv.surface, x, 4, w, 1, 8);
    draw_txt(cv.surface, x + 1, 4, left - 1, 9, "Module or buffer");
    draw_txt(cv.surface, x + left, 4, 14, if by_private { 9 } else { 8 }, if by_private { "   Private ↓" } else { "   Private" });
    draw_txt(cv.surface, x + left + 15, 4, 14, 8, " Shareable");
    draw_txt(cv.surface, x + left + 30, 4, 14, if by_private { 8 } else { 9 }, if by_private { "     Total" } else { "     Total ↓" });
    box(cv.surface, x, 5, w, 1, 2);
    draw_txt(cv.surface, x + 1, 5, left - 1, 3, "Taskmgr++ total");
    for k in 3 { field(cv, x + left + 15 * k, 5, 13, 3, -6, 47 + k); }
    for i in visible {
        let n = start + i;
        if n >= rows { break; }
        let y = 6 + i;
        field(cv, x + 1, y, left - 2, 0, -9, n);
        for k in 3 {
            let focused = if by_private { k == 0 } else { k == 2 };
            field(cv, x + left + 15 * k, y, 13, if focused { 22 } else { 1 }, -10 - k, n);
        }
    }
    if rows > visible {
        let n = visible * visible / rows;
        let size = if n > 0 { n } else { 1 };
        box(cv.surface, x + w + 1, 6, 1, visible, 8);
        box(cv.surface, x + w + 1, 6 + start * (visible - size) / (rows - visible), 1, size, 15);
    }
}
fn report_page(cv: Canvas&, s: i64, w: i64, h: i64, p: i64) {
    let count = self_metric(cv, 1);
    let first = self_metric(cv, 0);
    let width = w - 3;
    if h < 6 || width < 1 { return; }
    if p == 11 && self_metric(cv, 13) != 0 { memory_map(cv, s + 1, width, h); return; }
    for i in h - 5 {
        let r = first + i;
        if r >= count { break; }
        if p == 11 && self_metric(cv, 15) != 0 { private_line(cv, s + 1, i + 3, width, r); }
        else if p == 11 { stats_line(cv, s + 1, i + 3, width, r); }
        else { about_line(cv, s + 1, i + 3, width, r); }
    }
    if count > h - 5 {
        let visible = h - 5;
        let n = visible * visible / count;
        let size = if n > 0 { n } else { 1 };
        box(cv.surface, s + w - 1, 3, 1, visible, 8);
        box(cv.surface, s + w - 1, 3 + first * (visible - size) / (count - visible), 1, size, 15);
    }
}
export fn render_grid(w: i64, h: i64, pixels: u32[:], hits: Region[:], state: Presentation,
                      records: const Record[:], view: const i32[:], text: const u16[:],
                      widths: const i32[:], marked: const u64[:], expanded: const u64[:],
                      departed: const Departed[:], groups: const i32[:], hardware: const Details&,
                      resident: const ResidentBytes&, heap: const HeapBreakdown&, modules: const ModuleBytes[:]) -> i32 {
    var cv = Canvas { Surface { pixels, w as i32, hits, 0 }, state, records, view, text, widths, marked,
                      expanded, departed, groups, hardware, resident, heap, modules };
    box(cv.surface, 0, 0, w, h, 0);
    draw_screen(cv, w, h);
    let b = state.button;
    if b > 0 {
        let x = w - 15 + (b - 1) * 5;
        box(cv.surface, x, 0, 5, 1, 4);
        draw_txt(cv.surface, x + 2, 0, 1, 4, if b == 1 { "─" } else if b == 2 { "□" } else { "×" });
    }
    cv.surface.count
}
fn draw_screen(cv: Canvas&, w: i64, h: i64) {
    let page = cv.state.page;
    let mini = cv.state.mini;
    chrome(cv, w, page, mini);
    summary(cv, w, mini);
    if mini != 0 { return; }
    let s = cv.state.sidebar;
    side(cv, h, page, s);
    if page == 1 { perf(cv, s, w - s, h); }
    else if page >= 11 { report_page(cv, s, w - s, h, page); }
    else { table(cv, s, w - s, h, page); }
    box(cv.surface, s, h - 2, w - s, 1, 2);
    field(cv, s + 1, h - 2, w - s - 1, 2, -2, 0);
    box(cv.surface, 0, h - 1, w, 1, 8);
    if page == 1 {
        if cv.state.detail >= 0 {
            button(cv, 0, h - 1, 15, 49, 9, " Esc Overview");
            button(cv, 15, h - 1, 12, 14, 8, " F5 Refresh");
            if cv.state.count > cv.state.visible {
                button(cv, 27, h - 1, 9, 58, 9, " PgUp ↑");
                button(cv, 36, h - 1, 9, 59, 9, " PgDn ↓");
            } else { draw_txt(cv.surface, 28, h - 1, 16, 8, "← → Switch"); }
        } else {
            button(cv, 0, h - 1, 15, 11, 9, " Enter Details");
            draw_txt(cv.surface, 16, h - 1, 15, 8, "←↑↓→ Select");
            button(cv, 32, h - 1, 12, 14, 8, " F5 Refresh");
        }
        button(cv, 45, h - 1, 10, 6, 8, " F8 Mini");
        if w >= 88 { button(cv, 55, h - 1, 18, 12, 8, " Ctrl+K Commands"); }
        button(cv, w - 10, h - 1, 10, 13, 8, " F1 Help");
        return;
    }
    if page >= 11 {
        button(cv, 0, h - 1, 12, 14, 9, " F5 Refresh");
        button(cv, 12, h - 1, 13, 15, 8, " Ctrl+C Copy");
        button(cv, 25, h - 1, 18, if page == 11 { 32 } else { 31 }, 9, if page == 11 { " Enter About" } else { " Enter Statistics" });
        if page == 11 {
            button(cv, 43, h - 1, 16, 16, 13, if self_metric(cv, 13) != 0 { " M Overview" } else { " M Memory map" });
            if w >= 88 { button(cv, 59, h - 1, 18, 18, 13, if self_metric(cv, 15) != 0 { " O Overview" } else { " O Other private" }); }
            if w >= 98 { button(cv, 77, h - 1, 10, 6, 8, " F8 Mini"); }
            if w >= 115 { button(cv, 87, h - 1, 17, 12, 8, " Ctrl+K Commands"); }
        } else {
            button(cv, 43, h - 1, 10, 6, 8, " F8 Mini");
            button(cv, 53, h - 1, 11, 12, 8, " Ctrl+K");
        }
        if w >= 74 { button(cv, w - 10, h - 1, 10, 13, 8, " F1 Help"); }
        return;
    }
    button(cv, 0, h - 1, 11, 7, 9, "  / Search");
    button(cv, 11, h - 1, 12, 5, if cv.state.frozen != 0 { 34 } else { 8 }, if cv.state.frozen != 0 { " F6 Resume" } else { " F6 Freeze" });
    button(cv, 23, h - 1, 10, 6, 8, " F8 Mini");
    button(cv, 33, h - 1, 14, 11, if page == 0 || page == 5 { 35 } else { 9 }, if page == 0 || page == 5 { " F9 End task" } else { " Enter Open" });
    button(cv, 47, h - 1, 17, 12, 8, " Ctrl+K Commands");
    if w >= 75 { button(cv, w - 10, h - 1, 10, 13, 8, " F1 Help"); }
}
fn main() {}
