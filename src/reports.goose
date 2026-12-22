// SPDX-License-Identifier: GPL-3.0-only
import pages;
import statistics;
import monitor;
import dashboard;
import details;

// All labels, totals and clipboard fields are derived from the same captured
// observations. No Windows query is made while laying out the report.
var report_fields: Words[70] = [default<Words>(); 70];
fn report_value(index: i32, value: Words) {
    if index >= 0 && index < report_fields.len { report_fields[index] = value; }
}
fn report_word(index: i32) -> Words {
    if index >= 0 && index < report_fields.len { return report_fields[index]; }
    match index {
        70 => literal_text("Busy blocks"),
        71 => literal_text("Mixed blocks"),
        72 => literal_text("Free blocks"),
        73 => literal_text("Heap structure"),
        74 => literal_text("Buffer edges"),
        75 => literal_text("Other heaps *"),
        76 => literal_text("Worker stacks *"),
        77 => literal_text("Mapped pages"),
        78 => literal_text("Sampler"),
        79 => literal_text("Unclassified"),
        80 => literal_text("Process records"),
        81 => literal_text("Rows & text"),
        82 => literal_text("App history"),
        83 => literal_text("Display grids"),
        84 => literal_text("Sensor buffers"),
        85 => literal_text("App image"),
        86 => literal_text("DLLs & images"),
        87 => literal_text("UI thread stack"),
        88 => literal_text("Other private"),
        90 => literal_text("CPU"),
        91 => literal_text("CPU time"),
        92 => literal_text("GPU"),
        93 => literal_text("Threads"),
        94 => literal_text("Handles"),
        95 => literal_text("GDI / USER"),
        96 => literal_text("I/O read"),
        97 => literal_text("I/O write"),
        98 => literal_text("Page faults"),
        100 => literal_text("Allocated blocks only"),
        101 => literal_text("Allocated and free blocks"),
        102 => literal_text("Free blocks only"),
        103 => literal_text("Heap without block details"),
        104 => literal_text("Partial buffer pages"),
        105 => literal_text("Secondary heap address"),
        106 => literal_text("Memory above a guard page"),
        107 => literal_text("Private pages in mapped views"),
        108 => literal_text("Working set query buffer"),
        109 => literal_text("No reliable match"),
        _ => default<Words>()
    }
}
export fn report_label(index: i32) -> Words { report_word(index) }

struct SelfSample {
    second: u64, pid: u32, faults: u32, working: u64, commit: u64, peak: u64,
    cpu: f64, gpu: f64, ticks: u64, read: f64, write: f64, threads: u32,
    handles: u32, gdi: u32, user: u32, clock: u32, map: bool, memory: bool, process: bool, counted: bool
}
fn padded(value: Words, width: i32) -> Words {
    var n = 0;
    while n < value.units.len && value.units[n] != 0 { n++; }
    if n >= width { return value; }
    var out = value;
    let gap = width - n;
    out.units[gap..width].move_from(out.units[..n]);
    for i in gap { out.units[i] = 32; }
    out.units[width] = 0;
    out
}
fn kib_count(bytes: u64, width: i32) -> Words { suffix(padded(digits(bytes / 1024), width), " KiB") }
fn mib_value(bytes: u64) -> Words { decimal_text(bytes / 1048576.0, 2, false, " MiB") }
fn share_of(bytes: u64, total: u64) -> Words {
    if total == 0 { unavailable() } else { percent(100.0 * bytes / total) }
}
fn stamp(clock: u32) -> Words {
    let hours = suffix(integer_text(clock / 3600, 2), ":");
    let minutes = suffix(integer_text(clock / 60 % 60, 2), ":");
    join_text(join_text(hours, minutes), integer_text(clock % 60, 2))
}
fn map_size(item: const ModuleBytes&, column: i32) -> Words {
    let n = if column == 1 { item.priv } else if column == 2 { item.shareable } else { item.priv + item.shareable };
    kib_count(n, 8)
}
export fn resident_report(r: const ResidentBytes&, o: SelfSample, elapsed: Words) -> u64 {
    let trend = track_memory(o.second, if r.valid { r.priv } else { 0 });
    let na = unavailable();
    for i in 36 { report_value(i as i32, na); }
    if o.map {
        report_value(46, join_text(literal_text("Memory map    /    Snapshot "), stamp(o.clock)));
        report_value(47, if r.valid { kib_count(r.priv, 8) } else { na });
        report_value(48, if r.valid { kib_count(r.shareable, 8) } else { na });
        report_value(49, if r.valid { kib_count(r.total, 8) } else { na });
    }
    report_value(0, join_text(literal_text(str("Taskmgr++.exe    PID ", o.pid, "    Uptime ")), elapsed));
    if r.valid {
        report_value(1, mib_value(r.priv));
        report_value(2, mib_value(r.shareable));
        report_value(3, mib_value(r.total));
        if r.total != 0 {
            report_value(5, suffix(share_of(r.priv, r.total), " of total"));
            report_value(6, suffix(share_of(r.shareable, r.total), " of total"));
        }
        for size, i in r.bytes {
            report_value(9 + i as i32, kib_count(size, 7));
            if r.priv != 0 { report_value(27 + i as i32, padded(share_of(size, r.priv), 6)); }
        }
    } else if o.memory { report_value(3, mib_value(o.working)); }
    if o.memory {
        report_value(4, mib_value(o.commit));
        report_value(7, join_text(literal_text("Peak "), mib_value(o.peak)));
        report_value(26, digits(o.faults));
    }
    if trend.count > 0 {
        let avg = decimal_text(trend.sum / 1048576.0 / trend.count, 2, false, "   Peak ");
        let peak = suffix(mib_value(trend.peak), "   Scale ");
        let scale = decimal_text(trend.scale / 1048576.0, 1, false, " MiB");
        report_value(8, join_text(join_text(literal_text("Avg "), avg), join_text(peak, scale)));
    }
    if o.process {
        if o.cpu >= 0.0 { report_value(18, decimal_text(o.cpu, 3, false, "%")); }
        if o.ticks != 0 { report_value(19, decimal_text(o.ticks / 10000000.0, 2, false, " s")); }
        if o.gpu >= 0.0 { report_value(20, decimal_text(o.gpu, 2, false, "%")); }
        report_value(21, digits(o.threads));
        report_value(24, human_size(o.read, true));
        report_value(25, human_size(o.write, true));
    }
    if o.counted { report_value(22, digits(o.handles)); }
    report_value(23, literal_text(str(o.gdi, " / ", o.user)));
    trend.scale
}

struct AboutInfo {
    width: i32, height: i32, dpi: i32, font: i32, interval: i32, seconds: i32, graph: i32,
    pid: u32, processes: i32, native: bool, hybrid: bool, local: bool, raw: bool,
    fallback: bool, ready: bool, tracing: bool, adaptive: bool
}
fn truncate(text: Words, n: i32) -> Words {
    var result = text;
    result.units[n] = 0;
    result
}
fn graph_name(style: i32) -> u8[:] {
    match style { 0 => "Block", 1 => "Braille", _ => "ASCII" }
}
export fn about_report(a: AboutInfo, version: Words, developer: Words, os: Words, theme: Words, font: Words) {
    report_value(36, join_text(literal_text("v"), version));
    report_value(50, developer);
    report_value(37, join_text(literal_text("Windows x64   /   Build "), os));
    let face = join_text(suffix(truncate(theme, 20), "   /   "), truncate(font, 31));
    report_value(38, suffix(face, str("   /   ", a.font, " px")));
    report_value(39, literal_text(str(a.width, " x ", a.height, " cells   /   ", a.dpi, " dpi")));
    report_value(40, literal_text(if a.native { "Native snapshot" } else { "Toolhelp" }));
    let reader = if a.hybrid { "PerfLib V2 + PerfDisk" } else if a.local { "Direct / local IDs" }
                 else if a.raw { "Direct / dictionary" } else if a.fallback { "PDH fallback" }
                 else if !a.ready { "Starting" } else { "N/A" };
    report_value(41, literal_text(reader));
    report_value(42, literal_text(if a.tracing { "On   /   ETW" } else { "Off" }));
    report_value(43, literal_text(str(if a.adaptive { "Adaptive" } else { "Fixed" }, "   /   ", a.interval, " ms")));
    report_value(44, literal_text(str(graph_name(a.graph), "   /   ", a.seconds, " seconds")));
    report_value(45, literal_text(str(a.pid, "   /   ", a.processes, " processes tracked")));
}

fn block_size(n: u64, ending: const u8[:]) -> Words { decimal_text(n / 1024.0, 1, false, ending) }
export fn heap_report(h: const HeapBreakdown&, private_bytes: u64) {
    let na = unavailable();
    for i in 8 { report_value(60 + i as i32, na); }
    if !h.valid {
        report_value(60, literal_text("Other private    /    Snapshot unavailable"));
        report_value(65, literal_text("Press F5 to retry"));
        return;
    }
    let t = h.stamp[4] as u32 * 3600 + h.stamp[5] as u32 * 60 + h.stamp[6];
    report_value(60, join_text(literal_text("Other private    /    Snapshot "), stamp(t)));
    report_value(61, kib_count(h.total, 0));
    report_value(62, share_of(h.total, private_bytes));
    if h.walked { report_value(63, kib_count(h.defaultBytes, 0)); }
    report_value(64, kib_count(h.bytes[9], 0));
    if h.canSum && h.busy <= h.defaultBytes && h.idle <= h.defaultBytes - h.busy {
        let busy = join_text(literal_text("Busy "), block_size(h.busy, " KiB    Free "));
        let free = block_size(h.idle, " KiB    Remainder ");
        let rest = block_size(h.defaultBytes - h.busy - h.idle, " KiB");
        report_value(65, join_text(join_text(busy, free), rest));
        let small = join_text(literal_text("Busy by block size   <1 KiB  "), block_size(h.bySize[0], "    1-16 KiB  "));
        let large = join_text(block_size(h.bySize[1], "    16+ KiB  "), block_size(h.bySize[2], ""));
        report_value(66, join_text(small, large));
    } else {
        report_value(65, literal_text(if h.walked { "Overlapping blocks. Totals unavailable." }
                                     else { "Incomplete heap data. Press F5 to retry." }));
        report_value(66, literal_text(if h.walked { "Page counts remain available." }
                                     else { "Unmatched pages are unclassified." }));
    }
    report_value(67, join_text(literal_text("Private RAM    "), kib_count(private_bytes, 0)));
}
fn heap_column(h: const HeapBreakdown&, private_bytes: u64, i: i32, column: i32) -> Words {
    if !h.valid || i < 0 || i >= h.bytes.len || (!h.walked && i <= 3) { return unavailable(); }
    if column == 2 { return kib_count(h.bytes[i], 6); }
    let denom = if column == 3 { h.total } else { private_bytes };
    if denom == 0 { unavailable() } else { padded(share_of(h.bytes[i], denom), 6) }
}

fn heap_field(h: const HeapBreakdown&, private_bytes: u64, i: i32, column: i32) -> Words {
    heap_column(h, private_bytes, i, column)
}

// Clipboard serialization builds one bounded result. Publish only a complete,
// terminated string so an undersized destination cannot replace the clipboard.
fn emit_units(out: u16[>..]&, input: const u16[:]) {
    for u in input { if u == 0 { break; } out.push(u); }
}
fn emit_word(out: u16[>..]&, text: Words) { emit_units(out, text.units); }
fn emit_ascii(out: u16[>..]&, ascii: const u8[:]) { for b in ascii { out.push(b); } }
fn emit_field(out: u16[>..]&, i: i32, ending: const u8[:]) {
    emit_word(out, report_word(i));
    emit_ascii(out, ending);
}
export fn serialize_report(dst: u16[:], r: const ResidentBytes&, heap: const HeapBreakdown&,
                           modules: const ModuleBytes[:], version: Words, about: bool, other: bool, map: bool) -> bool {
    var out: u16[>..] = [];
    emit_ascii(out, "Taskmgr++ ");
    if about {
        emit_field(out, 36, "   /   ");
        emit_field(out, 37, "\r\nDeveloper   ");
        emit_field(out, 50, "\r\n");
        emit_field(out, 38, "\r\n");
        emit_field(out, 39, "\r\n");
        emit_field(out, 40, "   /   ");
        emit_field(out, 41, "   /   I/O tracing ");
        emit_field(out, 42, "\r\n");
        emit_field(out, 43, "");
    } else if other {
        if !heap.valid { return false; }
        emit_ascii(out, "v"); emit_word(out, version); emit_ascii(out, "   /   ");
        emit_field(out, 60, "\r\n");
        emit_field(out, 67, "    Other private ");
        emit_field(out, 61, " (");
        emit_field(out, 62, ")\r\nGroup\tSize\tOf Other\tOf private\r\n");
        for i in heap.bytes.len {
            emit_field(out, 70 + i as i32, "\t");
            for col in 3 {
                emit_word(out, heap_column(heap, r.priv, i as i32, 2 + col as i32));
                emit_ascii(out, if col == 2 { "\r\n" } else { "\t" });
            }
        }
        emit_ascii(out, "Default heap subset in KiB\r\n");
        emit_field(out, 65, "\r\n");
        emit_field(out, 66, "\r\n* Estimated by address layout.");
    } else if !r.valid { return false; }
    else if map {
        emit_field(out, 46, "\r\nGroup\tPrivate KiB\tShareable KiB\tTotal KiB\r\n");
        for item in modules {
            emit_units(out, item.name);
            emit_ascii(out, str("\t", item.priv / 1024, "\t", item.shareable / 1024, "\t",
                                (item.priv + item.shareable) / 1024, "\r\n"));
        }
    } else {
        emit_ascii(out, "v"); emit_word(out, version); emit_ascii(out, "   /   ");
        emit_field(out, 0, "\r\n");
        emit_ascii(out, str("Private ", r.priv, " B   /   Shareable ", r.shareable, " B   /   Total ", r.total,
                            " B\r\nPrivate commit "));
        emit_field(out, 4, "   /   ");
        emit_field(out, 8, "\r\n");
        for i in r.bytes.len {
            emit_field(out, 80 + i as i32, "  ");
            emit_field(out, 9 + i as i32, "   ");
            emit_field(out, 27 + i as i32, "\r\n");
        }
        for i in 9 {
            emit_field(out, 90 + i as i32, "  ");
            emit_field(out, 18 + i as i32, "\r\n");
        }
    }
    if out.len >= dst.len { return false; }
    out.push(0);
    dst[..out.len].move_from(out[..]);
    true
}

enum ReportMode { Summary, Map, Other }
enum ReportEffect { Ignore, Sample, Reorder }
enum ReportWork { Retain, Capture, About }
struct Inspector { mode: ReportMode, private_only: bool }
struct ReportChange { view: Inspector, effect: ReportEffect }
export fn inspect_start() -> Inspector { Inspector { ReportMode.Summary, false } }
export fn inspect_view(page: i32, action: i32, current: Inspector) -> ReportChange {
    if page_at(page) == Page.Statistics {
        if action == 16 || action == 18 {
            let target = if action == 16 { ReportMode.Map } else { ReportMode.Other };
            let next = if current.mode == target { ReportMode.Summary } else { target };
            return ReportChange { Inspector { next, current.private_only }, ReportEffect.Sample };
        }
        if action == 17 && current.mode == ReportMode.Map {
            return ReportChange { Inspector { current.mode, !current.private_only }, ReportEffect.Reorder };
        }
    }
    ReportChange { current, ReportEffect.Ignore }
}
export fn report_work(page: i32, view: Inspector, tick: u64, last: u64, requested: bool) -> ReportWork {
    match page_at(page) {
        About => ReportWork.About,
        Statistics => if sample_report(tick, last, requested, view.mode == ReportMode.Map,
                                       view.mode == ReportMode.Other) { ReportWork.Capture } else { ReportWork.Retain },
        _ => ReportWork.Retain
    }
}

struct ReportSession {
    view: Inspector, offset: i32, requested: bool, captured: u64
}
export fn new_report() -> ReportSession { ReportSession { inspect_start(), 0, true, 0 } }
export fn report_command(state: ReportSession&, page: i32, action: i32) -> ReportEffect {
    let change = inspect_view(page, action, state.view);
    if change.effect != ReportEffect.Ignore {
        state.offset = 0;
        state.view = change.view;
        if change.effect == ReportEffect.Sample { state.requested = true; }
    }
    change.effect
}
export fn report_tick(state: ReportSession&, page: i32, tick: u64) -> ReportWork {
    let work = report_work(page, state.view, tick, state.captured, state.requested);
    if work == ReportWork.Capture {
        state.captured = tick;
        state.requested = false;
    }
    work
}
