// SPDX-License-Identifier: GPL-3.0-only
import pages;
import grid;
import paint;
import details;
import monitor;
import reports;
import dashboard;
import statistics;
import model;
import view;

// Fixed frame facts are passed by value. Large tables are borrowed in place.
struct Presentation {
    page: i64, mini: i64, total: i64, top: i64, cursor: i64, cols: i64, first: i64, detail: i64,
    sort: i64, descending: i64, hot: i64, graph: i64, span: i64, maximized: i64, sidebar: i64,
    frozen: i64, panel: i64, ram: i64, offset: i64, count: i64, plot: i64, visible: i64,
    cpuGraph: i64, thermal: i64, button: i64, tick: u64, degrees: f64, hasZone: bool,
    query: bool, highlights: bool, heat: bool, folds: i32, reportOffset: i32, reportRows: i32,
    scale: u64, second: u64, map: bool, privateOnly: bool, other: bool
}
struct FrameText {
    metrics: MetricText[8], titles: Words[12], memory: Words, estimate: Words,
    status: u16[400], empty: u16[320]
}
struct Canvas {
    labels: const FrameText&,
    surface: Surface, state: Presentation, rows: const Record[:], view: const i32[:],
    text: const u16[:], widths: const i32[:], marked: const u64[:], expanded: const u64[:],
    departed: const Departed[:], groups: const i32[:], hardware: const Details&,
    resident: const ResidentBytes&, heap: const HeapBreakdown&, modules: const ModuleBytes[:]
}
fn prop(cv: Canvas&, row: i64, col: i64) -> i64 {
    if row < 0 { return cv.widths[col]; }
    let i = cv.view[row];
    if i < 0 || i >= cv.rows.len { return if i <= -100 { 4 } else { 1 }; }
    if col == 10 { return if find_key(cv.marked, cv.rows[i].key) >= 0 { 2 } else { 0 }; }
    if !cv.state.heat || page_at(cv.state.page) != Page.Processes { return 0; }
    (cv.rows[i].val[col - 20] * 1000.0) as i64
}
fn perf_cell(cv: Canvas&, row: i64, side: i64) -> i64 {
    if row >= -3 && row < 0 {
        return if cv.state.thermal != 0 { cv.hardware.lead[-1 - row].tone } else { 0 };
    }
    if row < 0 || row >= cv.hardware.count { return -1; }
    if side < 0 { return cv.hardware.rows[row].kind; }
    cv.hardware.rows[row].side[if side == 1 { 1 } else { 0 }].load
}
fn self_metric(cv: Canvas&, key: i64) -> i64 {
    if key == 0 { return cv.state.reportOffset; }
    if key == 1 { return cv.state.reportRows; }
    if key == 2 { return memory_level(cv.resident.valid, cv.resident.priv); }
    if key == 3 { return cv.state.scale as i64; }
    if key >= 4 && key < 13 && cv.resident.priv != 0 {
        return (cv.resident.bytes[key - 4] * 1000 / cv.resident.priv) as i64;
    }
    if key == 13 { return if cv.state.map { 1 } else { 0 }; }
    if key == 14 { return if cv.state.privateOnly { 1 } else { 0 }; }
    if key == 15 { return if cv.state.other { 1 } else { 0 }; }
    if key >= 20 && key < 80 { return resident_point(cv.state.second, 79 - key) as i64; }
    0
}

fn metric(cv: Canvas&, k: i64) -> i64 {
    if k < 0 || k >= cv.labels.metrics.len { return 0; }
    cv.labels.metrics[k].value
}
fn table_field(cv: Canvas&, x: i64, y: i64, w: i64, style: i32, row: i64, col: i64) {
    if row >= cv.view.len { return; }
    let i = cv.view[row];
    let p = cv.state.page as i32;
    if i < 0 {
        let cell = special_row_impl(i, col as i32, p, style, cv.state.tick, cv.departed, cv.groups,
                               cv.state.folds, cv.state.query);
        write_label(cv.surface, x, y, w, cell.style, cell.label.units);
        return;
    }
    if i >= cv.rows.len || col < 0 || col >= cv.rows[i].text.len { return; }
    let at = cv.rows[i].text[col];
    if at < 0 || at >= cv.text.len { return; }
    let units = cv.text[at..];
    let s = units[..nul_length(units)];
    var ink = style;
    if col != 0 && (style == 0 || style == 4 || style == 12) {
        let tone = cv.rows[i].valueTone;
        let signal = if cv.state.thermal != 0 && col == 1 && tone != 0 { tone as i32 }
                     else { status_level_impl(p, col as i32, s) };
        ink = cell_tint(style, signal, false);
    }
    if col == 0 && (p == 0 || p == 5) {
        let prefix = process_prefix(cv.rows[i], cv.marked, cv.expanded, cv.state.query, cv.state.highlights, style);
        let n = nul_length(prefix.label.units);
        var line: u16[544] = [0; 544];
        line[..n].move_from(prefix.label.units[..n]);
        let size = if s.len > 400 { 400 } else { s.len };
        line[n..n + size].move_from(s[..size]);
        write_cells(cv.surface, x, y, w, prefix.style, line[..n + size]);
    } else { write_cells(cv.surface, x, y, w, ink, s); }
}
fn detail_field(cv: Canvas&, x: i64, y: i64, w: i64, style: i64, part: i64, row: i64) {
    if row == -4 { write_label(cv.surface, x, y, w, style, cv.hardware.title.units); return; }
    if row < -3 || row >= cv.hardware.count { return; }
    let c = if row < 0 { cv.hardware.lead[-1 - row] } else { cv.hardware.rows[row].side[part / 2] };
    if part % 2 == 0 { write_label(cv.surface, x, y, w, style, c.key); return; }
    let tint = cv.state.thermal != 0 && row >= 0 && c.tone != 0;
    let ink = if tint { (if style == 8 { 32 } else { 24 }) + c.tone } else { style };
    write_label(cv.surface, x, y, w, ink, c.value);
}
fn report_cell(cv: Canvas&, row: i64, col: i32) -> Words {
    if row == -6 { return report_word(col); }
    if row == -7 { return report_word(80 + col); }
    if row == -8 { return report_word(90 + col); }
    if row == -13 { return report_word(60 + col); }
    if row == -14 { return report_word(70 + col); }
    if row == -18 { return report_word(100 + col); }
    if row <= -15 { return heap_field(cv.heap, cv.resident.priv, col, (-13 - row) as i32); }
    if col < 0 || col >= cv.modules.len { return default<Words>(); }
    if row == -9 {
        var name = default<Words>();
        name.units[..48].move_from(cv.modules[col].name[..]);
        return name;
    }
    map_size(cv.modules[col], (-9 - row) as i32)
}
fn field(cv: Canvas&, x: i64, y: i64, w: i64, style: i64, row: i64, col: i64) {
    if row >= 0 { table_field(cv, x, y, w, style as i32, row, col); return; }
    if row == -24 {
        let size = cv.labels.memory;
        let pct = cv.labels.metrics[1].label;
        let full = nul_length(size.units) + nul_length(pct.units) + 3 < w;
        let text = if metric(cv, 1) < 0 || equals_ascii(size.units[..nul_length(size.units)], "N/A") { unavailable() }
                   else if full { suffix(join_text(suffix(size, " ("), pct), ")") }
                   else { join_text(suffix(size, " "), pct) };
        write_label(cv.surface, x, y, w, style, text.units);
        return;
    }
    if row == -23 {
        if cv.state.hasZone {
            let cpu = if w >= 11 && cv.state.degrees >= 0.0 {
                join_text(literal_text("ACPI ~"), decimal_text(cv.state.degrees, 0, false, "°C"))
            } else { cv.labels.estimate };
            write_label(cv.surface, x, y, w, style, cpu.units);
        }
        return;
    }
    if row <= -19 { detail_field(cv, x, y, w, style, -19 - row, col); return; }
    if row <= -6 {
        let label = report_cell(cv, row, col as i32);
        write_label(cv.surface, x, y, w, style, label.units);
        return;
    }
    if row == -2 {
        if col == 3 { write_label(cv.surface, x, y, w, style, cv.labels.empty); }
        else if col == 1 { write_label(cv.surface, x, y, w, style, cv.labels.metrics[7].description.units); }
        else { write_label(cv.surface, x, y, w, style, cv.labels.status); }
        return;
    }
    if col < 0 { return; }
    if row == -5 && col < cv.labels.titles.len {
        write_label(cv.surface, x, y, w, style, cv.labels.titles[col].units);
    } else if col < cv.labels.metrics.len {
        if row == -1 { write_label(cv.surface, x, y, w, style, cv.labels.metrics[col].label.units); }
        if row == -4 { write_label(cv.surface, x, y, w, style, cv.labels.metrics[col].description.units); }
    }
    if row == -4 && col == 0 && cv.state.thermal != 0 && cv.state.hasZone {
        let tone = thermal_tone(cv.state.degrees);
        if tone > 0 {
            let estimate = cv.labels.estimate;
            write_label(cv.surface, x, y, w, (if style == 20 { 36 } else { 32 }) + tone, estimate.units);
        }
    }
}
