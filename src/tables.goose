// SPDX-License-Identifier: GPL-3.0-only
import model;
import dashboard;
import details;
import navigation;
import text;

// All page layouts are defined here, including pages backed by Windows
// providers. The host copies the schema once, before collecting any rows.
extern fn table_column(i: i32, label: const u8[:], width: i32);
fn table_schema(labels: const u8[:], widths: const i32[:]) {
    var start = 0;
    var col: i32 = 0;
    for end in labels.len + 1 {
        if end == labels.len || labels[end] == '|' {
            table_column(col, labels[start..end], widths[col]);
            start = end + 1;
            col++;
        }
    }
    assert(col == widths.len);
}
export fn table_layout(page: i32) {
    match page {
        0 => table_schema("Name|Status|CPU|Memory|Disk|Network|GPU|GPU engine|Power usage|Power usage trend",
                          [31, 16, 9, 13, 12, 12, 9, 20, 16, 22]),
        1 => table_schema("Hardware", [30]),
        2 => table_schema("App (since launch)|Running|CPU time|Peak RAM*|I/O read|I/O write",
                          [32, 11, 14, 14, 15, 15]),
        3 => table_schema("Startup item|Status|Scope|Command", [32, 14, 20, 110]),
        4 => table_schema("User|Session|State|Processes|CPU|Memory|Station", [32, 11, 16, 13, 10, 16, 24]),
        5 => table_schema("Name|PID|CPU|Working set|Uptime|Threads|Priority|I/O read|I/O write|Parent PID|GPU|Path",
                          [32, 10, 9, 15, 17, 11, 15, 15, 15, 14, 10, 85]),
        6 => table_schema("Service|Status|PID|Display name", [32, 14, 10, 80]),
        7 => table_schema("Process|PID|Protocol|Local endpoint|Remote endpoint|State", [32, 9, 11, 29, 30, 16]),
        8 => table_schema("System|Value", [32, 84]),
        9 => table_schema("Time (local)|Level|Event ID|Source|Log", [30, 14, 12, 50, 22]),
        10 => table_schema("Setting|Value|Action or shortcut", [26, 22, 36]),
        _ => table_schema("Taskmgr++", [30])
    }
}

extern fn publish_row(row: const Record&);
fn information(label: const u8[:], value: i32, tone: i32, option: i32, hint: i32) {
    let name = literal_text(label);
    var row = default<Record>();
    row.key = hash_label(name.units[..entry_end(name.units)], 0);
    row.show = true;
    row.ref = option;
    row.valueTone = tone as u8;
    row.text[0] = store_words(name);
    row.text[1] = value;
    row.text[2] = hint;
    publish_row(row);
}
fn setting_row(option: i32, label: const u8[:], value: const u8[:], hint: const u8[:]) {
    let text = if option == 0 { system_value(-4) } else if option == 9 { system_value(-3) }
               else { literal_text(value) };
    information(label, store_words(text), 0, option, store_utf8(hint));
}
fn toggle_text(value: bool) -> u8[:] { if value { "On" } else { "Off" } }
export fn settings_rows(p: Preferences, automatic: bool, tracing: bool) {
    setting_row(0, "Theme", "", "Ctrl+T  Next theme");
    setting_row(9, "Typeface", "", if automatic { "Auto    /    Next font" } else { "Next font" });
    setting_row(3, "Font size", str(p.font, " px"), "Ctrl +/-  Zoom    Ctrl+0  Reset");
    setting_row(1, "Graph style", match p.style { 0 => "Block", 1 => "Braille", _ => "ASCII" }, "Next style");
    setting_row(2, "History window", str(p.seconds, " seconds"), "Next time range");
    setting_row(4, "Resource heatmap", toggle_text(p.heat), "Toggle cell colors");
    setting_row(10, "Auto freeze", toggle_text(p.freeze), "Hold row order during input");
    setting_row(11, "Process highlights", toggle_text(p.highlights), "+ New    - Exited    ! Spike");
    setting_row(12, "Adaptive refresh", toggle_text(p.adaptive), "250 ms / 1 s / 2 s / 5 s");
    setting_row(8, "Process disk / net", if tracing { "ETW active" } else { "Off" },
                "Session only    /    May need admin");
    setting_row(7, "Open portable folder", "Explorer", "Show files");
    setting_row(6, "Restore defaults", "Carbon", "Preview defaults");
    setting_row(5, "Save settings", "config.ini", "Next to Taskmgr++.exe");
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
    row.ref = scope;
    row.val[1] = status;
    row.text[1] = store_utf8(match status { 1 => "Enabled", -1 => "Disabled", _ => "Registered" });
    row.text[2] = store_utf8(match scope {
        0 => "User", 1 => "Machine", 2 => "Machine (32-bit)", 3 => "User folder", _ => "All users folder"
    });
}
export fn service_row(row: Record&, state: i32, pid: u32) {
    row.ref = state;
    row.pid = pid;
    row.text[1] = store_utf8(match state {
        1 => "Stopped", 2 => "Starting", 3 => "Stopping", 4 => "Running",
        5 => "Resuming", 6 => "Pausing", 7 => "Paused", _ => "Unknown"
    });
    if pid != 0 { number_cell(row, 2, pid); }
}
export fn connection_row(row: Record&, pid: u32, protocol: i32, state: u32) {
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
    row.val[0] = row.key;
    row.text[1] = store_utf8(match level { 1 => "Critical", 2 => "Error", 3 => "Warning", _ => "Information" });
    number_cell(row, 2, id);
}

// Missing process access is not evidence of membership in session zero.
// Match each process once, independent of the number of WTS sessions.
extern fn process_session(pid: u32) -> i64;
export fn session_row(row: Record&, session: u32, active: bool, disconnected: bool) {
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

extern fn system_value(index: i32) -> Words;
fn system_line(name: const u8[:], data: Words, tone: i32) {
    information(name, store_words(data), tone, -1, 0);
}
extern fn system_name_units(index: i32, out: u16[:]) -> i32;
fn system_name(index: i32, label: const u8[:]) {
    var text: u16[200] = [0; 200];
    let n = system_name_units(index, text);
    information(label, store_units(text[..n]), 0, -1, 0);
}
struct DiskSpace { total: u64, available: u64, present: bool }
extern fn system_space(letter: i32) -> DiskSpace;
export fn system_rows(logical: u32, total: f64, packs: i32, estimate: bool, degrees: f64) {
    system_line("Operating system", join_text(literal_text("Windows x64   /   Build "), system_value(0)), 0);
    system_name(-2, "CPU");
    system_line("Logical processors", digits(logical), 0);
    system_line("Usable physical memory", human_size(total, false), 0);
    system_name(-1, "Graphics adapter");
    system_line("Uptime", system_value(3), 0);
    if estimate {
        let temp = join_text(suffix(system_value(4), "    /    ACPI "), system_value(5));
        system_line("CPU temp (estimate)", temp, thermal_tone(degrees));
    } else { system_line("ACPI thermal zone", system_value(6), 0); }
    system_line("GPU temperature", system_value(7), 0);
    for i in packs {
        let b = battery_data(i);
        let state = if b.charging { "Charging" } else if b.discharging { "Discharging" } else { "Idle" };
        let charge = if b.full > 0 { percent(100.0 * b.remaining / b.full) } else { unavailable() };
        let title = join_text(suffix(indexed("Battery ", i + 1), "    "), charge);
        let quantity = join_text(suffix(digits(b.remaining), " / "), capacity_text(b.full, b.relative));
        let label = join_text(suffix(title, "    "), quantity);
        system_line(str("Battery pack ", i + 1), suffix(suffix(label, "    "), state), 0);
    }
    for i in 26 {
        let letter = 'A' + i as i32;
        let disk = system_space(letter);
        if !disk.present { continue; }
        let free = suffix(human_size(disk.available, false), " available of ");
        var name: u8[>..] = [];
        name.push(letter as u8);
        format(name, ":\\");
        system_line(name, join_text(free, human_size(disk.total, false)), 0);
    }
}
