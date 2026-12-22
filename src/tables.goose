// SPDX-License-Identifier: GPL-3.0-only
import pages;
import model;
import dashboard;
import details;
import navigation;
import text;
import inventory;

// All page layouts are defined here, including pages backed by Windows
// providers. The host copies the schema once, before collecting any rows.
struct ColumnTitle { name: u16[48] }
struct Columns { names: ColumnTitle[12], widths: i32[12], count: i32 }
fn table_schema(out: Columns&, labels: const u8[:], widths: const i32[:]) {
    var start = 0;
    var col: i32 = 0;
    for end in labels.len + 1 {
        if end == labels.len || labels[end] == '|' {
            assert(col < widths.len && col < out.names.len);
            let name = labels[start..end];
            assert(name.len < out.names[col].name.len);
            for byte, i in name { out.names[col].name[i] = byte; }
            out.names[col].name[name.len] = 0;
            out.widths[col] = widths[col];
            start = end + 1;
            col++;
        }
    }
    assert(col == widths.len);
    out.count = col;
}
export fn table_layout(page: i32, out: Columns&) {
    match page_at(page) {
        Processes => table_schema(out, "Name|Status|CPU|Memory|Disk|Network|GPU|GPU engine|Power usage|Power usage trend",
                          [31, 16, 9, 13, 12, 12, 9, 20, 16, 22]),
        Performance => table_schema(out, "Hardware", [30]),
        History => table_schema(out, "App (since launch)|Running|CPU time|Peak RAM*|I/O read|I/O write",
                          [32, 11, 14, 14, 15, 15]),
        Startup => table_schema(out, "Startup item|Status|Scope|Command", [32, 14, 20, 110]),
        Users => table_schema(out, "User|Session|State|Processes|CPU|Memory|Station", [32, 11, 16, 13, 10, 16, 24]),
        Details => table_schema(out, "Name|PID|CPU|Working set|Uptime|Threads|Priority|I/O read|I/O write|Parent PID|GPU|Path",
                          [32, 10, 9, 15, 17, 11, 15, 15, 15, 14, 10, 85]),
        Services => table_schema(out, "Service|Status|PID|Display name", [32, 14, 10, 80]),
        Network => table_schema(out, "Process|PID|Protocol|Local endpoint|Remote endpoint|State", [32, 9, 11, 29, 30, 16]),
        SystemInfo => table_schema(out, "System|Value", [32, 84]),
        Events => table_schema(out, "Time (local)|Level|Event ID|Source|Log", [30, 14, 12, 50, 22]),
        Settings => table_schema(out, "Setting|Value|Action or shortcut", [26, 22, 36]),
        Statistics, About, Unknown => table_schema(out, "Taskmgr++", [30])
    }
}

fn information(out: Record[:], written: i32&, label: const u8[:], value: i32, tone: i32, option: i32, hint: i32) {
    let name = literal_text(label);
    var row = default<Record>();
    row.key = hash_label(name.units[..entry_end(name.units)], 0);
    row.show = true;
    row.ref = option;
    row.valueTone = tone as u8;
    row.text[0] = store_words(name);
    row.text[1] = value;
    row.text[2] = hint;
    if written < out.len {
        out[written] = row;
        written++;
    }
}
struct SettingLabels { theme: Words, face: Words }
fn setting_row(labels: const SettingLabels&, out: Record[:], written: i32&, option: i32, label: const u8[:], value: const u8[:], hint: const u8[:]) {
    let text = if option == 0 { labels.theme } else if option == 9 { labels.face }
               else { literal_text(value) };
    information(out, written, label, store_words(text), 0, option, store_utf8(hint));
}
fn toggle_text(value: bool) -> u8[:] { if value { "On" } else { "Off" } }
export fn settings_rows(out: Record[:], p: Preferences, labels: const SettingLabels&, automatic: bool, tracing: bool) -> i32 {
    var written: i32 = 0;
    setting_row(labels, out, written, 0, "Theme", "", "Ctrl+T  Next theme");
    setting_row(labels, out, written, 9, "Typeface", "", if automatic { "Auto    /    Next font" } else { "Next font" });
    setting_row(labels, out, written, 3, "Font size", str(p.font, " px"), "Ctrl +/-  Zoom    Ctrl+0  Reset");
    setting_row(labels, out, written, 1, "Graph style", match p.style { 0 => "Block", 1 => "Braille", _ => "ASCII" }, "Next style");
    setting_row(labels, out, written, 2, "History window", str(p.seconds, " seconds"), "Next time range");
    setting_row(labels, out, written, 4, "Resource heatmap", toggle_text(p.heat), "Toggle cell colors");
    setting_row(labels, out, written, 10, "Auto freeze", toggle_text(p.freeze), "Hold row order during input");
    setting_row(labels, out, written, 11, "Process highlights", toggle_text(p.highlights), "+ New    - Exited    ! Spike");
    setting_row(labels, out, written, 12, "Adaptive refresh", toggle_text(p.adaptive), "250 ms / 1 s / 2 s / 5 s");
    setting_row(labels, out, written, 8, "Process disk / net", if tracing { "ETW active" } else { "Off" },
                "Session only    /    May need admin");
    setting_row(labels, out, written, 7, "Open portable folder", "Explorer", "Show files");
    setting_row(labels, out, written, 6, "Restore defaults", "Carbon", "Preview defaults");
    setting_row(labels, out, written, 5, "Save settings", "config.ini", "Next to Taskmgr++.exe");
    written
}

fn number_cell(row: Record&, column: i32, number: u32) {
    row.val[column] = number;
    row.text[column] = format_number(number);
}
fn format_seconds(seconds: f64) -> i32 { store_words(decimal_text(seconds, 2, false, " s")) }
export fn history_rows(rows: Record[:], history: const Totals[:]) {
    assert(rows.len <= history.len);
    for i in rows.len {
        number_cell(rows[i], 1, history[i].running as u32);
        rows[i].val[2] = history[i].ticks;
        rows[i].text[2] = format_seconds(history[i].ticks / 10000000.0);
        put_bytes(rows[i], 3, history[i].peak, false);
        put_bytes(rows[i], 4, history[i].rd, false);
        put_bytes(rows[i], 5, history[i].wr, false);
    }
}

export fn startup_row(row: Record&, scope: i32, status: i32) {
    startup_fields(row, scope, status);
}
fn startup_fields(row: Record&, scope: i32, status: i32) {
    row.ref = scope;
    row.val[1] = status;
    row.text[1] = store_utf8(match status { 1 => "Enabled", -1 => "Disabled", _ => "Registered" });
    row.text[2] = store_utf8(match scope {
        0 => "User", 1 => "Machine", 2 => "Machine (32-bit)", 3 => "User folder", _ => "All users folder"
    });
}
export fn service_row(row: Record&, state: i32, pid: u32) {
    service_fields(row, state, pid);
}
fn service_fields(row: Record&, state: i32, pid: u32) {
    row.ref = state;
    row.pid = pid;
    row.text[1] = store_utf8(match state {
        1 => "Stopped", 2 => "Starting", 3 => "Stopping", 4 => "Running",
        5 => "Resuming", 6 => "Pausing", 7 => "Paused", _ => "Unknown"
    });
    if pid != 0 { number_cell(row, 2, pid); }
}
export fn connection_row(row: Record&, pid: u32, protocol: i32, state: u32) {
    network_fields(row, pid, protocol, state);
}
fn network_fields(row: Record&, pid: u32, protocol: i32, state: u32) {
    row.pid = pid;
    number_cell(row, 1, pid);
    row.text[2] = store_utf8(match protocol { 0 => "TCP4", 1 => "TCP6", 2 => "UDP4", _ => "UDP6" });
    row.text[5] = store_utf8(match state {
        0 => "-", 1 => "Closed", 2 => "Listening", 3 => "SYN sent", 4 => "SYN recv",
        5 => "Established", 6 => "FIN wait 1", 7 => "FIN wait 2", 8 => "Close wait",
        9 => "Closing", 10 => "Last ACK", 11 => "Time wait", _ => "Delete"
    });
}
export fn event_row(row: Record&, level: i32, id: u32) {
    event_fields(row, level, id);
}
fn event_fields(row: Record&, level: i32, id: u32) {
    row.val[0] = row.key;
    row.text[1] = store_utf8(match level { 1 => "Critical", 2 => "Error", 3 => "Warning", _ => "Information" });
    number_cell(row, 2, id);
}

// Missing process access is not evidence of membership in session zero.
// Match each process once, independent of the number of WTS sessions.
extern fn process_session(pid: u32) -> i64;
export fn session_row(row: Record&, session: u32, active: bool, disconnected: bool) {
    session_fields(row, session, active, disconnected);
}
fn session_fields(row: Record&, session: u32, active: bool, disconnected: bool) {
    number_cell(row, 1, session);
    row.text[2] = store_utf8(if active { "Active" } else if disconnected { "Disconnected" } else { "Other" });
}
export fn session_totals(rows: Record[:], samples: const Sample[:]) {
    if rows.len == 0 { return; }
    for i in rows.len {
        rows[i].val[3] = 0.0;
        rows[i].val[4] = 0.0;
        rows[i].val[5] = 0.0;
    }
    for i in samples.len {
        let session = process_session(samples[i].pid);
        if session < 0 { continue; }
        for j in rows.len {
            if rows[j].val[1] != session { continue; }
            rows[j].val[3] += 1.0;
            if samples[i].cpu > 0.0 { rows[j].val[4] += samples[i].cpu; }
            if samples[i].mem > 0.0 { rows[j].val[5] += samples[i].mem; }
            break;
        }
    }
    for i in rows.len {
        rows[i].text[3] = format_number(rows[i].val[3] as u32);
        rows[i].text[4] = format_percent(rows[i].val[4]);
        rows[i].text[5] = format_bytes(rows[i].val[5], false);
    }
}

fn system_line(out: Record[:], written: i32&, name: const u8[:], data: Words, tone: i32) {
    information(out, written, name, store_words(data), tone, -1, 0);
}
struct DiskSpace { total: u64, available: u64, present: bool }
struct SystemInput {
    build: Words, uptime: Words, estimate: Words, zone: Words, thermal: Words, gpu: Words,
    logical: u32, total: f64, cpu_zone: bool, degrees: f64
}
export fn system_rows(out: Record[:], info: const SystemInput&, cpu: const u16[:], graphics: const u16[:],
                      packs: const Battery[:], disks: const DiskSpace[:]) -> i32 {
    var written: i32 = 0;
    system_line(out, written, "Operating system", join_text(literal_text("Windows x64   /   Build "), info.build), 0);
    information(out, written, "CPU", store_units(cpu), 0, -1, 0);
    system_line(out, written, "Logical processors", digits(info.logical), 0);
    system_line(out, written, "Usable physical memory", human_size(info.total, false), 0);
    information(out, written, "Graphics adapter", store_units(graphics), 0, -1, 0);
    system_line(out, written, "Uptime", info.uptime, 0);
    if info.cpu_zone {
        let temp = join_text(suffix(info.estimate, "    /    ACPI "), info.zone);
        system_line(out, written, "CPU temp (estimate)", temp, thermal_tone(info.degrees));
    } else { system_line(out, written, "ACPI thermal zone", info.thermal, 0); }
    system_line(out, written, "GPU temperature", info.gpu, 0);
    for b, i in packs {
        let state = if b.charging { "Charging" } else if b.discharging { "Discharging" } else { "Idle" };
        let charge = if b.full > 0 { percent(100.0 * b.remaining / b.full) } else { unavailable() };
        let title = join_text(suffix(indexed("Battery ", i + 1), "    "), charge);
        let quantity = join_text(suffix(digits(b.remaining), " / "), capacity_text(b.full, b.relative));
        let label = join_text(suffix(title, "    "), quantity);
        system_line(out, written, str("Battery pack ", i + 1), suffix(suffix(label, "    "), state), 0);
    }
    for disk, i in disks {
        let letter = 'A' + i as i32;
        if !disk.present { continue; }
        let free = suffix(human_size(disk.available, false), " available of ");
        let name: u8[3] = [letter as u8, 58, 92];
        system_line(out, written, name, join_text(free, human_size(disk.total, false)), 0);
    }
    written
}

// The native enumerators lend the original strings for one call. Convert
// them directly to arena offsets, including command lines longer than Words.
fn named_record(key: u64, name: const u16[:]) -> Record {
    var r = default<Record>();
    r.key = key;
    r.ref = -1;
    r.show = true;
    r.text[0] = store_units(name);
    r
}
export fn history_entry(index: i32, name: const u16[:]) -> Record {
    let row = named_record((index as u64) + 1, name);
    row
}
export fn startup_entry(scope: i32, state: i32, name: const u16[:], command: const u16[:]) -> Record {
    let seed = if scope < 3 { 3 + scope } else { 17 + scope };
    var row = named_record(hash_label(name, seed as u64), name);
    startup_fields(row, scope, state);
    row.text[3] = store_units(command);
    row
}
export fn service_entry(name: const u16[:], label: const u16[:], state: i32, pid: u32) -> Record {
    var row = named_record(hash_label(name, 9), name);
    service_fields(row, state, pid);
    row.text[3] = store_units(label);
    row
}
export fn session_entry(name: const u16[:], station: const u16[:], session: u32,
                        active: bool, disconnected: bool) -> Record {
    var row = named_record((session as u64) + 1, name);
    if name.len == 0 { row.text[0] = store_utf8("System"); }
    session_fields(row, session, active, disconnected);
    row.text[6] = store_units(station);
    row
}
fn endpoint(addr: Words, port: u16, v6: bool) -> Words {
    let host = if v6 { suffix(join_text(literal_text("["), addr), "]:") } else { suffix(addr, ":") };
    join_text(host, digits(port))
}
export fn network_entry(samples: const Sample[:], pid: u32, protocol: i32, state: u32,
                        local: Words, remote: Words, local_port: u16, remote_port: u16) -> Record {
    let v6 = protocol % 2 != 0;
    let a = endpoint(local, local_port, v6);
    let b = if protocol < 2 && state != 2 { endpoint(remote, remote_port, v6) } else { default<Words>() };
    let seed = hash_label(a.units[..entry_end(a.units)], pid * 4 + (protocol as u32));
    var row = default<Record>();
    row.key = hash_label(b.units[..entry_end(b.units)], seed);
    row.show = true;
    row.ref = -1;
    let i = lookup_pid(samples, pid);
    row.text[0] = if i >= 0 { process_name(i, 0) } else { store_utf8("System") };
    network_fields(row, pid, protocol, state);
    row.text[3] = store_words(a);
    row.text[4] = store_words(b);
    row
}
export fn log_query(level: i32, hours: i32) -> Words {
    let condition = match level { 1 => "Level<=2", 2 => "Level=3", _ => "Level>=0" };
    let time = match hours {
        0 => "", 1 => " and TimeCreated[timediff(@SystemTime) <= 3600000]",
        _ => " and TimeCreated[timediff(@SystemTime) <= 86400000]"
    };
    literal_text(str("*[System[", condition, time, "]]"))
}
export fn log_entry(key: u64, date: const u16[:], level: i32, id: u32, source: const u16[:], log: const u16[:]) -> Record {
    var row = named_record(key, date);
    event_fields(row, level, id);
    row.text[3] = store_units(source);
    row.text[4] = store_units(log);
    row
}
enum Source { None, Processes, History, Startup, Sessions, Services, Network, System, Events, Settings }
struct PagePlan { source: Source, filter: bool, grouped: bool, details: bool, capacity: i32 }
export fn table_plan(page: i32, sort: i32, processes: i32, limit: i32, query: bool) -> PagePlan {
    let data = match page_at(page) {
        Processes, Details => Source.Processes, History => Source.History, Startup => Source.Startup,
        Users => Source.Sessions, Services => Source.Services, Network => Source.Network,
        SystemInfo => Source.System, Events => Source.Events, Settings => Source.Settings,
        Performance, Statistics, About, Unknown => Source.None
    };
    let grouped = page_at(page) == Page.Processes && sort == 0;
    let required = if grouped { processes + processes / 2 } else { processes };
    PagePlan { data, query && !process_table(page), grouped, page_at(page) == Page.Details,
               if required < limit { required } else { limit } }
}
