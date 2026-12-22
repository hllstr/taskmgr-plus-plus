// SPDX-License-Identifier: GPL-3.0-only
import pages;
import details;
import monitor;
import session;
import text;

struct Dashboard {
    seconds: u64, cpu: f64, ram: f64, gpu: f64, disk: f64,
    rx: f64, tx: f64, peak: f64, battery: i32, ac: i32, packs: i32,
    cores: i32, logical: i32, processes: i32, threads: i32, zones: i32,
    temp: f64, frequency: f64, used: f64, total: f64, read: f64, write: f64,
    estimated: bool
}
struct MetricText { value: i32, label: Words, description: Words }
struct DashboardOutput { metrics: MetricText[8] }
fn uptime(seconds: u64) -> Words {
    let day = suffix(digits(seconds / 86400), "d ");
    let hour = integer_text(seconds / 3600 % 24, 2);
    let minute = integer_text(seconds / 60 % 60, 2);
    let second = integer_text(seconds % 60, 2);
    join_text(join_text(day, suffix(hour, ":")), join_text(suffix(minute, ":"), second))
}
fn rounded_percent(n: f64) -> Words {
    if n < 0.0 { unavailable() } else { decimal_text(n, 0, false, "%") }
}
fn cpu_summary(d: Dashboard, estimate: Words) -> Words {
    let clock = decimal_text(d.frequency / 1000.0, 2, false, " GHz");
    if d.estimated {
        if d.frequency > 0.0 {
            return join_text(suffix(estimate, " ACPI est.   "), suffix(clock, str("   ", d.cores, "C / ", d.logical, "T")));
        }
        return suffix(estimate, str(" ACPI est.   ", d.cores, " cores   ", d.logical, " logical"));
    }
    if d.frequency > 0.0 { return suffix(clock, str("    ", d.cores, " cores    ", d.logical, " logical")); }
    literal_text(str(d.cores, " cores    ", d.logical, " logical processors"))
}
fn io_pair(a: const u8[:], x: f64, b: const u8[:], y: f64) -> Words {
    join_text(join_text(literal_text(a), human_size(x, true)), join_text(literal_text(b), human_size(y, true)))
}
export fn update_dashboard(output: DashboardOutput&, d: Dashboard, display: Words, estimate: Words, zone: Words) -> Words {
    output.metrics[0] = MetricText { signal_percent(d.cpu), rounded_percent(d.cpu), cpu_summary(d, estimate) };
    let used = human_size(d.used, false);
    output.metrics[1] = MetricText { signal_percent(d.ram), rounded_percent(d.ram), join_text(suffix(used, " / "), human_size(d.total, false)) };
    output.metrics[2] = MetricText { signal_percent(d.gpu), rounded_percent(d.gpu), display };
    output.metrics[3] = MetricText { signal_percent(d.disk), rounded_percent(d.disk), io_pair("R ", d.read, "    W ", d.write) };
    let high = if d.rx > d.tx { d.rx } else { d.tx };
    let network = if d.rx < 0.0 || d.peak <= 0.0 { -1.0 } else { 100.0 * high / d.peak };
    let speed = if d.rx < 0.0 { unavailable() } else { human_size(d.rx + d.tx, true) };
    output.metrics[4] = MetricText { signal_percent(network), speed, io_pair("↓ ", d.rx, "    ↑ ", d.tx) };
    let supply = if d.ac == 1 { "AC power" } else if d.ac == 0 { "On battery" } else { "N/A" };
    let charge = if d.battery <= 100 { d.battery } else { -1 };
    output.metrics[5] = MetricText { charge, rounded_percent(charge), literal_text(str(supply, "    ", d.packs, " packs")) };
    let source = if d.estimated { join_text(literal_text("CPU estimate    /    ACPI "), zone) }
                 else if d.zones > 0 { literal_text(str("ACPI thermal zone    /    ", d.zones, " detected")) }
                 else { literal_text("ACPI thermal zones") };
    output.metrics[6] = MetricText { signal_percent(d.temp), if d.temp < 0.0 { unavailable() } else { temperature(d.temp, d.estimated) }, source };
    output.metrics[7] = MetricText { -1, uptime(d.seconds), literal_text(str(d.processes, " processes   ", d.threads, " threads")) };
    if d.total <= 0.0 || d.used < 0.0 { return unavailable(); }
    if d.used < 1073741824.0 { decimal_text(d.used / 1048576.0, 0, false, " MB") } else { used }
}

struct Footer {
    page: i32, rows: i32, processes: i32, threads: i32, marked: i32, interval: i32, span: i32,
    graph: i32, startup: i32, kind: i32, level: i32, hours: i32, offset: i32,
    hw_first: i32, hw_visible: i32, hw_total: i32, report_first: i32, height: i32, report_total: i32,
    frozen: bool, holding: bool, detail: bool, valid: bool, map: bool, other: bool, scroll: bool
}
fn row_hint(first: i32, height: i32, count: i32, hint: const u8[:]) -> Words {
    let last = if first + height < count { first + height } else { count };
    literal_text(str("Rows ", first + 1, "–", last, " of ", count, "    /    ", hint))
}
// Transient status can be longer than a normal Words cell. Fill the
// caller's UTF-16 line directly and preserve complete surrogate pairs.
fn status_part(dst: u16[:], start: i64, src: const u16[:]) -> i64 {
    if start >= dst.len { return start; }
    let room = dst.len - start - 1;
    var count = if src.len < room { src.len } else { room };
    if count > 0 && high_surrogate(src[count - 1]) { count--; }
    dst[start..start + count].move_from(src[..count]);
    dst[start + count] = 0;
    start + count
}
export fn transient_status(dst: u16[:], watching: bool, popup: bool, now: u64, until: u64,
                           progress: const u16[:], notice: const u16[:], query: const u16[:], rows: i32) -> bool {
    if watching && !popup { status_part(dst, 0, progress); return true; }
    if now < until { status_part(dst, 0, notice); return true; }
    if query.len == 0 { return false; }
    let prefix = literal_text("Filter  ");
    let tail = literal_text(str("    /    ", rows, " rows    Esc  Clear"));
    let head = status_part(dst, 0, prefix.units[..entry_end(prefix.units)]);
    let n = if query.len < 110 { query.len } else { 110 };
    let end = status_part(dst, head, query[..n]);
    status_part(dst, end, tail.units[..entry_end(tail.units)]);
    true
}
export fn status_text(s: Footer, time: Words) -> Words {
    if process_table(s.page) {
        let head = literal_text(str(s.processes, " processes    ", s.threads, " threads    "));
        var t = suffix(join_text(head, time), "    ");
        if s.marked > 0 { t = suffix(t, str(s.marked, " marked    ")); }
        if s.frozen { t = suffix(t, "Frozen    "); } else if s.holding { t = suffix(t, "Hold    "); }
        return suffix(t, str(s.interval, " ms"));
    }
    if page_at(s.page) == Page.Performance {
        if !s.detail {
            let mode = match s.graph { 0 => "Block", 1 => "Braille", _ => "ASCII" };
            return literal_text(str(s.span, " s history    /    ", mode));
        }
        if s.hw_total > s.hw_visible {
            return row_hint(s.hw_first, s.hw_visible, s.hw_total, "↑ ↓ Scroll    ← → Switch");
        }
        return literal_text("");
    }
    if page_at(s.page) == Page.History { return literal_text("* Sampled peak per process    /    I/O includes devices"); }
    if page_at(s.page) == Page.Startup {
        return literal_text(match s.startup {
            -1 => "", 0 => "Enter  Open Windows Startup Apps",
            1 => "Enter  Review disabling this app at startup", _ => "Enter  Review enabling this app at startup"
        });
    }
    if page_at(s.page) == Page.Events {
        let name = if s.kind == 0 { "System" } else { "Application" };
        let level = match s.level { 0 => "All levels", 1 => "Errors", _ => "Warnings" };
        let hours = match s.hours { 0 => "All time", 1 => "1 h", _ => "24 h" };
        return literal_text(str(name, "    ", level, "    ", hours, "    /    Page ", s.offset + 1, "    [ ]    /    Right-click for filters"));
    }
    if is_report(s.page) {
        if page_at(s.page) == Page.Statistics && !s.valid { return literal_text("Sample unavailable. Press F5 to retry."); }
        if page_at(s.page) == Page.Statistics && s.map { return row_hint(s.report_first, s.height - 8, s.report_total, "Esc  Back"); }
        if s.scroll { return row_hint(s.report_first, s.height - 5, s.report_total, "↑ ↓ Scroll"); }
        return literal_text(if page_at(s.page) == Page.Statistics && s.other { "Esc  Back" } else { "" });
    }
    if page_at(s.page) == Page.Settings { return literal_text(""); }
    let item = match page_at(s.page) { Users => "session", Services => "service", Network => "endpoint", _ => "item" };
    literal_text(str(s.rows, " ", item, if s.rows == 1 { "" } else { "s" }, "    /    ← → Columns"))
}
