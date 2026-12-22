// SPDX-License-Identifier: GPL-3.0-only
import monitor;
import navigation;

// The host owns one fixed UTF-16 view, borrowed only for an update. A view
// can be rebuilt without owning a single native resource or retaining a pointer.
struct Words { units: u16[144] }
struct DetailCell { key: u16[26], value: u16[104], load: i32, tone: i32 }
struct DetailRow { side: DetailCell[2], kind: i32 }
struct Details {
    rows: DetailRow[288], lead: DetailCell[3], title: Words,
    count: i32, offset: i32, plot: i32, visible: i32, narrow: bool, tail: u8[3]
}
fn literal_text(s: const u8[:]) -> Words {
    var word = default<Words>();
    let n = utf16_into(word.units[..word.units.len - 1], s);
    if n < 0 || n >= word.units.len { return default<Words>(); }
    word.units[n] = 0;
    word
}
extern fn native_decimal(value: f64, places: i32, sign: bool, suffix: const u8[:]) -> Words;

// Most cells have a short ASCII unit and at most two decimal places. Retain
// the Windows formatter at halfway cases, where scaling could hide a tie,
// and for signed values, non-ASCII units and exceptional magnitudes.
fn decimal_text(value: f64, places: i32, sign: bool, unit: const u8[:]) -> Words {
    if sign || places < 0 || places > 2 || unit.len >= 24 ||
       !(value >= 0.0 && value < 1000000000000.0) {
        return native_decimal(value, places, sign, unit);
    }
    for c in unit { if c > 127 { return native_decimal(value, places, sign, unit); } }
    let scale: f64 = if places == 2 { 100.0 } else if places == 1 { 10.0 } else { 1.0 };
    let scaled = value * scale;
    var n = scaled as u64;
    let fraction = scaled - n;
    if fraction == 0.5 { return native_decimal(value, places, sign, unit); }
    if fraction > 0.5 { n++; }
    var result = Words { [0; 144] };
    var at: i32 = 24;
    for i in places {
        at--;
        result.units[at] = (n % 10) as u16 + 48;
        n /= 10;
    }
    if places > 0 { at--; result.units[at] = 46; }
    while true {
        at--;
        result.units[at] = (n % 10) as u16 + 48;
        n /= 10;
        if n == 0 { break; }
    }
    let width = 24 - at;
    result.units[..width].move_from(result.units[at..24]);
    for b, i in unit { result.units[width + i] = b; }
    result.units[width + unit.len] = 0;
    result
}
export fn display_number(value: f64, places: i32, unit: const u8[:]) -> Words {
    decimal_text(value, places, false, unit)
}
fn integer_text(value: u64, digits: i32) -> Words {
    var result = Words { [0; 144] };
    var n = value;
    var i: i32 = 20;
    let min_width = within(digits, 1, 20);
    while n > 0 || 20 - i < min_width {
        i--;
        result.units[i] = (n % 10) as u16 + 48;
        n /= 10;
    }
    result.units[..20 - i].move_from(result.units[i..20]);
    result.units[20 - i] = 0;
    result
}
fn human_size(value: f64, rate: bool) -> Words {
    if value < 0.0 { return unavailable(); }
    var n = value;
    var unit = 0;
    while n >= 1024.0 && unit < 4 { n /= 1024.0; unit++; }
    let label = match unit { 0 => " B", 1 => " KB", 2 => " MB", 3 => " GB", _ => " TB" };
    let text = decimal_text(n, if n >= 100.0 || unit == 0 { 0 } else { 1 }, false, label);
    if rate { suffix(text, "/s") } else { text }
}
export fn byte_label(value: f64, rate: bool) -> Words { human_size(value, rate) }
fn elapsed_text(seconds: i64) -> Words {
    if seconds < 0 { return unavailable(); }
    let t = seconds as u64;
    let hours = suffix(integer_text(t / 3600 % 24, 2), ":");
    let minutes = suffix(integer_text(t / 60 % 60, 2), ":");
    let clock = join_text(join_text(hours, minutes), integer_text(t % 60, 2));
    if t < 86400 { clock } else { join_text(suffix(digits(t / 86400), "d "), clock) }
}
export fn duration_label(seconds: i64) -> Words { elapsed_text(seconds) }

fn unavailable() -> Words { literal_text("N/A") }
fn digits(n: u64) -> Words { integer_text(n, 1) }
fn known(n: u64) -> Words { if n == 0 { unavailable() } else { digits(n) } }
fn join_text(a: Words, b: Words) -> Words {
    var result = a;
    var pos = 0;
    while pos < 143 && result.units[pos] != 0 { pos++; }
    for unit in b.units {
        if unit == 0 || pos >= 143 { break; }
        result.units[pos] = unit;
        pos++;
    }
    result.units[pos] = 0;
    result
}
fn suffix(a: Words, b: const u8[:]) -> Words { join_text(a, literal_text(b)) }
fn indexed(s: const u8[:], index: i64) -> Words { join_text(literal_text(s), digits(index as u64)) }
fn quantity(value: f64, rate: bool) -> Words {
    if value < 0.0 { return unavailable(); }
    var n = value;
    var unit = 0;
    while n >= 1024.0 && unit < 4 { n /= 1024.0; unit++; }
    let label = match unit { 0 => " B", 1 => " KiB", 2 => " MiB", 3 => " GiB", _ => " TiB" };
    let prec: i32 = if unit == 0 { 0 } else if n < 10.0 { 2 } else { 1 };
    let v = decimal_text(n, prec, false, label);
    if rate { suffix(v, "/s") } else { v }
}
fn size_text(n: f64) -> Words { quantity(n, false) }
fn rate_text(n: f64) -> Words { quantity(n, true) }
fn percent(n: f64) -> Words {
    if n < 0.0 { unavailable() } else { decimal_text(n, 1, false, "%") }
}
fn temperature(n: f64, estimate: bool) -> Words {
    if n <= -100.0 { return unavailable(); }
    decimal_text(n, if estimate { 0 } else { 1 }, false, " °C")
}
fn thermal_tone(n: f64) -> i32 {
    if n < 0.0 { 0 } else { temperature_level((n + 0.5) as i64) as i32 }
}
fn put_cell(c: DetailCell&, key: Words, data: Words) {
    c.key[..25].move_from(key.units[..25]);
    c.key[25] = 0;
    let value = if data.units[0] == 0 { unavailable() } else { data };
    c.value[..103].move_from(value.units[..103]);
    c.value[103] = 0;
    c.load = -1;
    c.tone = 0;
}
fn summary(d: Details&, n: i32, key: const u8[:], v: Words) {
    put_cell(d.lead[n], literal_text(key), v);
}
fn add_row(d: Details&, kind: i32) -> i32 {
    if d.count >= d.rows.len { return -1; }
    let index = d.count;
    d.rows[index] = default<DetailRow>();
    d.rows[index].kind = kind;
    d.rows[index].side[0].load = -1;
    d.rows[index].side[1].load = -1;
    d.count++;
    index
}
fn heading(d: Details&, label: Words, note: Words) {
    let i = add_row(d, 1);
    if i < 0 { return; }
    d.rows[i].side[0].value[..103].move_from(label.units[..103]);
    d.rows[i].side[1].value[..103].move_from(note.units[..103]);
}
fn section(d: Details&, label: const u8[:], note: const u8[:]) {
    heading(d, literal_text(label), literal_text(note));
}
fn wide(d: Details&, key: const u8[:], v: Words) {
    let i = add_row(d, 2);
    if i >= 0 { put_cell(d.rows[i].side[0], literal_text(key), v); }
}
fn pair(d: Details&, k: const u8[:], v: Words, k2: const u8[:], v2: Words) {
    if d.narrow { wide(d, k, v); wide(d, k2, v2); return; }
    let i = add_row(d, 0);
    if i < 0 { return; }
    put_cell(d.rows[i].side[0], literal_text(k), v);
    put_cell(d.rows[i].side[1], literal_text(k2), v2);
}
fn load_cell(d: Details&, index: i64, key: Words, value: f64) {
    let right = !d.narrow && (index & 1) != 0;
    let i = if right { d.count - 1 } else { add_row(d, if d.narrow { 2 } else { 0 }) };
    if i < 0 { return; }
    let j = if right { 1 } else { 0 };
    put_cell(d.rows[i].side[j], key, percent(value));
    d.rows[i].side[j].load = signal_percent(value);
}

struct Processor {
    name: Words, uptime: Words, estimate: Words, source: Words,
    busy: f64, speed: f64, current: f64, firmware: u32, maximum: u32,
    sockets: u32, physical: u32, logical: u32, processes: u32, threads: u32, handles: u32,
    cache: u64[3], has_zone: bool, counters: bool, virt: bool
}
fn ghz(n: f64) -> Words {
    if n > 0.0 { decimal_text(n / 1000.0, 2, false, " GHz") } else { unavailable() }
}
fn optional_size(n: u64) -> Words { if n == 0 { unavailable() } else { size_text(n) } }
fn core_average(mask: u64, loads: const f64[:]) -> f64 {
    var sum = 0.0;
    var samples = 0;
    for load, j in loads {
        if j < 64 && (mask & ((1 as u64) << j)) != 0 && load >= 0.0 { sum += load; samples++; }
    }
    if samples > 0 { sum / samples } else { -1.0 }
}
fn cpu_details(d: Details&, input: const PanelInput&, loads: const f64[:], masks: const u64[:]) {
    let p = input.processor;
    d.title = p.name;
    summary(d, 0, "Utilization", percent(p.busy));
    summary(d, 1, "Speed", ghz(p.speed));
    if p.has_zone {
        summary(d, 2, "CPU temp (ACPI est.)", p.estimate);
        d.lead[2].tone = thermal_tone(p.current);
    } else { summary(d, 2, "Up time", p.uptime); }
    heading(d, literal_text("Processor"), suffix(digits(p.logical), " logical processors"));
    pair(d, "Firmware clock", ghz(p.firmware), "Firmware max", ghz(p.maximum));
    pair(d, "Sockets", known(p.sockets), "Physical cores", known(p.physical));
    pair(d, "Logical processors", digits(p.logical), "Virtualization",
         literal_text(if p.virt { "Enabled" } else { "Not reported" }));
    pair(d, "L1 cache", optional_size(p.cache[0]), "L2 cache", optional_size(p.cache[1]));
    pair(d, "L3 cache", optional_size(p.cache[2]), "Architecture", literal_text("x64"));
    section(d, "System activity", "");
    if p.has_zone { pair(d, "Up time", p.uptime, "Thermal source", join_text(literal_text("ACPI "), p.source)); }
    pair(d, "Processes", digits(p.processes), "Threads", digits(p.threads));
    pair(d, "Handles", if p.counters { digits(p.handles) } else { unavailable() },
         "Idle", if p.busy >= 0.0 { percent(100.0 - p.busy) } else { unavailable() });
    section(d, "Logical load", "Per processor");
    for v, i in loads { load_cell(d, i, indexed("CPU ", i), v); }
    if masks.len > 0 { section(d, "Physical load", "Mean across threads"); }
    for mask, i in masks { load_cell(d, i, indexed("Core ", i), core_average(mask, loads)); }
}

struct MemoryInfo {
    total: u64, available: u64, installed: u64, page_size: u64, used: f64, percent: f64,
    cache: f64, commit: f64, limit: f64, peak: f64, kernel: f64, paged: f64, nonpaged: f64,
    speed: u32, used_slots: u32, slots: u32, kind: u32, form: u32, unknown: bool
}
struct TrimSummary {
    selected: i32, trimmed: i32, previous: u64, current: u64, working_before: u64, working_after: u64,
    stopped: bool, measured: bool, before_valid: bool, after_valid: bool
}
fn ram_kind(kind: u32) -> Words {
    literal_text(match kind {
        18 => "DDR", 19 => "DDR2", 24 => "DDR3", 26 => "DDR4", 29 => "LPDDR3",
        30 => "LPDDR4", 34 => "DDR5", 35 => "LPDDR5", _ => "N/A"
    })
}
fn mib(value: f64, valid: bool, sign: bool) -> Words {
    if valid { decimal_text(value / 1048576.0, 1, sign, " MiB") } else { unavailable() }
}
fn memory_details(d: Details&, input: const PanelInput&) {
    let m = input.memory;
    d.title = suffix(size_text(m.total), " usable RAM");
    summary(d, 0, "In use", size_text(m.used));
    summary(d, 1, "Available", size_text(m.available));
    summary(d, 2, "Cached", size_text(m.cache));
    heading(d, literal_text("Physical memory"), percent(m.percent));
    pair(d, "Installed", optional_size(m.installed), "Usable", size_text(m.total));
    pair(d, "HW reserved (est.)", if m.installed >= m.total { size_text(m.installed - m.total) }
                                  else { unavailable() }, "Page size", size_text(m.page_size));
    section(d, "Commit and pools", "");
    pair(d, "Committed", size_text(m.commit), "Commit limit", size_text(m.limit));
    pair(d, "Peak commit", size_text(m.peak), "Kernel total", size_text(m.kernel));
    pair(d, "Paged pool", size_text(m.paged), "Non-paged pool", size_text(m.nonpaged));
    section(d, "Memory devices", "Firmware report");
    let slots = if m.slots != 0 && !m.unknown { join_text(suffix(digits(m.used_slots), " of "), digits(m.slots)) }
                else { unavailable() };
    pair(d, "Configured speed", if m.speed != 0 { suffix(digits(m.speed), " MT/s") } else { unavailable() },
         "Slots used", slots);
    pair(d, "Memory type", ram_kind(m.kind), "Form factor",
         literal_text(match m.form { 13 => "SO-DIMM", 9 => "DIMM", 11 => "Row of chips", _ => "N/A" }));
    let r = input.trim;
    if r.selected == 0 { return; }
    let counts = join_text(suffix(digits(r.trimmed as u64), " of "), digits(r.selected as u64));
    heading(d, literal_text("Last memory trim"), suffix(counts, if r.stopped { " trimmed  /  stopped" } else { " trimmed" }));
    pair(d, "Available before", mib(r.previous, r.before_valid, false),
         "Available after", mib(r.current, r.after_valid, false));
    pair(d, "Available change", mib((r.current as f64) - r.previous, r.before_valid && r.after_valid, true),
         "Working set change", mib((r.working_after as f64) - r.working_before, r.measured, true));
}

struct Adapter {
    name: Words, version: Words, date: Words, mode: Words, temperature: Words,
    load: f64, dedicated: f64, shared: f64, local_limit: f64, shared_limit: f64, valid: bool
}
struct Engine { name: Words, load: f64 }
fn combined(a: f64, b: f64) -> f64 { if a >= 0.0 && b >= 0.0 { a + b } else { -1.0 } }
fn gpu_details(d: Details&, input: const PanelInput&, engines: const Engine[:]) {
    let a = input.adapter;
    d.title = a.name;
    summary(d, 0, "Utilization", percent(a.load));
    summary(d, 1, "Dedicated usage", size_text(a.dedicated));
    summary(d, 2, "Shared usage", size_text(a.shared));
    section(d, "GPU memory", "Primary adapter limits");
    pair(d, "Dedicated limit", if a.valid { size_text(a.local_limit) } else { unavailable() },
         "Shared limit", if a.valid { size_text(a.shared_limit) } else { unavailable() });
    pair(d, "Total usage", size_text(combined(a.shared, a.dedicated)), "Combined limit",
         if a.valid { size_text(a.local_limit + a.shared_limit) } else { unavailable() });
    section(d, "GPU engines", "Current load");
    var n = 0;
    for i in engines.len {
        let e = engines[i];
        if e.name.units[0] == 0 { continue; }
        load_cell(d, n, join_text(suffix(digits(i as u64), "  "), e.name),
                  if e.load > 100.0 { 100.0 } else { e.load });
        n++;
    }
    if n == 0 { wide(d, "Engine data", unavailable()); }
    section(d, "Display adapter", "");
    pair(d, "Driver version", a.version, "Driver date", a.date);
    pair(d, "Display mode", a.mode, "GPU temperature", a.temperature);
}

struct Device {
    name: Words, volumes: Words, model: Words, bus: Words, media: Words, seek: Words, trim: Words,
    capacity: u64, total: u64, free: u64, system: bool
}
struct DiskTotals { active: f64, read: f64, write: f64 }
fn latency(ms: f64) -> Words {
    if ms < 0.0 { unavailable() } else { decimal_text(ms, 2, false, " ms") }
}
fn operations(n: f64) -> Words {
    if n < 0.0 { unavailable() } else { decimal_text(n, 1, false, " /s") }
}
fn queue_size(n: i64) -> Words { if n < 0 { unavailable() } else { digits(n as u64) } }
fn disk_details(d: Details&, input: const PanelInput&, drives: const Drive[:], devices: const Device[:]) {
    if drives.len == 0 { return; }
    let totals = input.disk;
    summary(d, 0, "Active time", percent(totals.active));
    summary(d, 1, "Read speed", rate_text(totals.read));
    summary(d, 2, "Write speed", rate_text(totals.write));
    let last = drives.len - 1;
    let all = drives[last];
    section(d, "All disks", "PhysicalDisk");
    pair(d, "Avg. response", latency(all.latency), "Queue length", queue_size(all.queue));
    pair(d, "Read operations", operations(all.iopsR), "Write operations", operations(all.iopsW));
    var count = 0;
    for i in last {
        let drive = drives[i];
        if drive.name[0] == 0 { continue; }
        count++;
        let p = if i < devices.len { devices[i] } else { default<Device>() };
        heading(d, join_text(literal_text("Disk "), p.name), if p.system { literal_text("System disk") } else { p.volumes });
        wide(d, "Model", p.model);
        pair(d, "Bus", p.bus, "Media (estimate)", p.media);
        pair(d, "Seek penalty", p.seek, "TRIM enabled", p.trim);
        pair(d, "Capacity", optional_size(p.capacity), "Mounted volumes", optional_size(p.total));
        pair(d, "Free on volumes", if p.total > 0 { size_text(p.free) } else { unavailable() },
             "Queue length", queue_size(drive.queue));
        pair(d, "Active time", percent(drive.active), "Avg. response", latency(drive.latency));
        pair(d, "Read speed", rate_text(drive.read), "Write speed", rate_text(drive.write));
        pair(d, "Read operations", operations(drive.iopsR), "Write operations", operations(drive.iopsW));
    }
    d.title = indexed("Physical disks    /    ", count);
    if count == 0 { wide(d, "Device data", unavailable()); }
}

struct NetworkInfo { rx: f64, tx: f64, peak: f64, received: u64, sent: u64 }
struct Link {
    name: Words, model: Words, ipv4: Words, ipv6: Words,
    rx: f64, tx: f64, rx_link: u64, tx_link: u64, received: u64, sent: u64,
    packets: u64, errors: u64, drops: u64, index: u32, mtu: u32, wifi: bool, ethernet: bool, matched: bool
}
fn bitrate(n: u64) -> Words {
    if n == 0 || n == 0xffffffffffffffff { unavailable() } else { decimal_text(n / 1000000.0, 1, false, " Mbps") }
}
fn network_details(d: Details&, input: const PanelInput&, links: const Link[:]) {
    let count = links.len as i32;
    let net = input.network;
    d.title = suffix(digits(count as u64), if count == 1 { " active adapter" } else { " active adapters" });
    summary(d, 0, "Receive", rate_text(net.rx));
    summary(d, 1, "Send", rate_text(net.tx));
    summary(d, 2, "Combined", rate_text(combined(net.rx, net.tx)));
    section(d, "Traffic", "All active adapters");
    pair(d, "Received", if count > 0 { size_text(net.received) } else { unavailable() },
         "Sent", if count > 0 { size_text(net.sent) } else { unavailable() });
    wide(d, "Graph scale", suffix(rate_text(net.peak), "    /    Peak send or receive"));
    for i in count {
        let a = links[i];
        heading(d, a.name, literal_text(if a.wifi { "Wi-Fi" } else if a.ethernet { "Ethernet" } else { "Network" }));
        wide(d, "Adapter", a.model);
        pair(d, "Receive", rate_text(a.rx), "Send", rate_text(a.tx));
        pair(d, "Receive link", bitrate(a.rx_link), "Send link", bitrate(a.tx_link));
        pair(d, "Received", size_text(a.received), "Sent", size_text(a.sent));
        pair(d, "Packets", digits(a.packets), "MTU", suffix(digits(a.mtu), " B"));
        pair(d, "Errors", digits(a.errors), "Discarded", digits(a.drops));
        pair(d, "IPv4", if a.matched { a.ipv4 } else { unavailable() }, "Interface index", digits(a.index));
        wide(d, "IPv6", if a.matched { a.ipv6 } else { unavailable() });
    }
    if count == 0 { wide(d, "Link status", literal_text("No active hardware adapter")); }
}

struct Supply { charge: Words, source: u32, seconds: u32, has_time: bool }
struct Battery {
    chemistry: Words, remaining: u32, full: u32, design: u32, cycles: u32, millivolts: u32, rate: i32,
    relative: bool, charging: bool, discharging: bool, has_design: bool, has_voltage: bool, has_rate: bool
}
fn capacity_text(n: u32, relative: bool) -> Words {
    suffix(digits(n), if relative { " units" } else { " mWh" })
}
fn battery_details(d: Details&, input: const PanelInput&, packs: const Battery[:]) {
    let count = packs.len as i32;
    let p = input.supply;
    d.title = suffix(indexed("Power supply    /    ", count), if count == 1 { " battery pack" } else { " battery packs" });
    summary(d, 0, "Charge", p.charge);
    summary(d, 1, "Power source", literal_text(match p.source { 1 => "AC power", 0 => "Battery", _ => "N/A" }));
    let hours = suffix(digits(p.seconds / 3600), " h ");
    let minutes = suffix(integer_text(p.seconds / 60 % 60, 2), " min");
    summary(d, 2, "Time remaining", if p.has_time { join_text(hours, minutes) } else { unavailable() });
    for i in count {
        let b = packs[i];
        let level = if b.full > 0 { percent(100.0 * b.remaining / b.full) } else { unavailable() };
        heading(d, join_text(suffix(indexed("Battery ", i + 1), "    /    "), level),
                literal_text(if b.charging { "Charging" } else if b.discharging { "Discharging" } else { "Idle" }));
        pair(d, "Remaining", capacity_text(b.remaining, b.relative), "Full charge", capacity_text(b.full, b.relative));
        let design = b.has_design && b.design > 0;
        pair(d, "Design capacity", if design { capacity_text(b.design, b.relative) } else { unavailable() },
             "Full / design", if design { percent(100.0 * b.full / b.design) } else { unavailable() });
        pair(d, "Voltage", if b.has_voltage { decimal_text(b.millivolts / 1000.0, 2, false, " V") } else { unavailable() },
             "Power rate", if b.has_rate && !b.relative { decimal_text(b.rate / 1000.0, 2, true, " W") } else { unavailable() });
        pair(d, "Chemistry", b.chemistry, "Charge cycles", known(b.cycles));
    }
    if count == 0 {
        section(d, "Battery information", "");
        wide(d, "Pack data", literal_text("No battery pack reported"));
    }
}

struct Thermal { estimate: Words, reading: Words, gpu: Words, graph: i32, cpu: i32 }
struct ZoneData { name: Words, current: f64, low: f64, high: f64 }
fn thermal_details(d: Details&, input: const PanelInput&, zones: const ZoneData[:]) {
    let count = zones.len as i32;
    let h = input.thermal;
    let estimate = h.cpu >= 0;
    let active = h.graph >= 0 && h.graph < count;
    d.title = literal_text(if estimate { "CPU temperature" } else { "ACPI thermal zones" });
    if estimate { summary(d, 0, "CPU temp (ACPI est.)", h.estimate); }
    else { summary(d, 0, "Current", h.reading); }
    let z = if active { zones[h.graph] } else { default<ZoneData>() };
    summary(d, 1, "Zone minimum", if active { temperature(z.low, estimate) } else { unavailable() });
    summary(d, 2, "Zone maximum", if active { temperature(z.high, estimate) } else { unavailable() });
    if active && h.graph == h.cpu {
        d.lead[0].tone = thermal_tone(z.current);
        d.lead[1].tone = thermal_tone(z.low);
        d.lead[2].tone = thermal_tone(z.high);
    }
    section(d, "Firmware readings", "Since launch");
    wide(d, "Graph source", if active { z.name } else { unavailable() });
    wide(d, "Sensor type", literal_text(if estimate { "ACPI zone    /    Package sensor unavailable" } else { "ACPI thermal zone" }));
    for i in count {
        let a = zones[i];
        let first = d.count;
        heading(d, join_text(suffix(indexed("Zone ", i + 1), "    /    "), a.name), temperature(a.current, estimate));
        pair(d, "Minimum", temperature(a.low, estimate), "Maximum", temperature(a.high, estimate));
        if i == h.cpu && d.count >= first + 2 {
            d.rows[first].side[1].tone = thermal_tone(a.current);
            d.rows[first + 1].side[0].tone = thermal_tone(a.low);
            let right = if d.narrow { 0 } else { 1 };
            d.rows[d.count - 1].side[right].tone = thermal_tone(a.high);
        }
    }
    section(d, "Graphics", "Primary display adapter");
    wide(d, "GPU temperature", h.gpu);
}

struct WindowsInfo {
    name: Words, release: Words, build: Words, manufacturer: Words, model: Words, bios: Words, graphics: Words,
    revision: u32, gpu: f64, disk: f64, v2: bool, raw: bool, pdh: bool
}
fn system_details(d: Details&, input: const PanelInput&, links: i32, packs: i32, zones: i32) {
    let os = input.windows;
    let p = input.processor;
    let m = input.memory;
    d.title = os.name;
    summary(d, 0, "Up time", p.uptime);
    summary(d, 1, "Processes", digits(p.processes));
    summary(d, 2, "Threads", digits(p.threads));
    section(d, "Windows", "x64");
    let build = if os.revision > 0 { join_text(suffix(os.build, "."), digits(os.revision)) } else { os.build };
    pair(d, "Version", os.release, "OS build", build);
    pair(d, "Handles", if p.counters { digits(p.handles) } else { unavailable() }, "Page size", size_text(m.page_size));
    section(d, "Device", "");
    pair(d, "Manufacturer", os.manufacturer, "Model", os.model);
    wide(d, "BIOS version", os.bios);
    wide(d, "Processor", p.name);
    wide(d, "Graphics", os.graphics);
    pair(d, "Cores", known(p.physical), "Logical processors", digits(p.logical));
    pair(d, "Physical memory", size_text(m.total), "Available", size_text(m.available));
    section(d, "Hardware monitoring", if os.v2 { "PerfLib V2 + PerfDisk" } else if os.raw { "Windows counters" }
                                    else if os.pdh { "PDH" } else { "Starting" });
    pair(d, "CPU load", percent(p.busy), "GPU load", percent(os.gpu));
    pair(d, "Active network links", digits(links as u64), "Battery packs", digits(packs as u64));
    pair(d, "Thermal zones", digits(zones as u64), "Disk activity", percent(os.disk));
}

// One synchronous panel snapshot. Variable-length records are borrowed
// from the active panel only. No adapter call occurs during field lookups.
struct PanelInput {
    processor: Processor, memory: MemoryInfo, trim: TrimSummary, adapter: Adapter,
    disk: DiskTotals, network: NetworkInfo, supply: Supply, thermal: Thermal,
    windows: WindowsInfo, links: i32, packs: i32, zones: i32
}
export fn detail_page(d: Details&, page: i32, width: i32, height: i32,
                      loads: const f64[:], masks: const u64[:], drives: const Drive[:],
                      input: const PanelInput&, engines: const Engine[:], devices: const Device[:],
                      links: const Link[:], packs: const Battery[:], zones: const ZoneData[:]) {
    d.narrow = width < 88;
    d.count = 0;
    match page {
        0 => cpu_details(d, input, loads, masks),
        1 => memory_details(d, input),
        2 => gpu_details(d, input, engines),
        3 => disk_details(d, input, drives, devices),
        4 => network_details(d, input, links),
        5 => battery_details(d, input, packs),
        6 => thermal_details(d, input, zones),
        7 => system_details(d, input, input.links, input.packs, input.zones),
        _ => return
    }
    let plot = within((height - 15) / 3, 2, 8);
    d.plot = if page == 7 { 0 } else { within(height - 9 - d.count, plot, 8) };
    d.visible = within(height - d.plot - 9, 0, height);
    let max_offset = if d.count > d.visible { d.count - d.visible } else { 0 };
    d.offset = within(d.offset, 0, max_offset);
}
