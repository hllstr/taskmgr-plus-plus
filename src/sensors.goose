// SPDX-License-Identifier: GPL-3.0-only
import pages;
import inventory;
import model;
import monitor;
import paint;
import details;

// Firmware labels and counter tokens are ASCII, while device names stay UTF-16.
fn ascii_lower(c: u16) -> u16 { if c >= 65 && c <= 90 { c + 32 } else { c } }
fn label_matches(s: const u16[:], lower: const u8[:]) -> bool {
    if s.len != lower.len { return false; }
    for c, i in lower { if ascii_lower(s[i]) != c { return false; } }
    true
}
export fn thinkpad_x270(vendor: const u16[:], family: const u16[:]) -> bool {
    let model = "thinkpad x270";
    label_matches(vendor, "lenovo") && family.len >= model.len &&
        label_matches(family[..model.len], model) && (family.len == model.len || family[model.len] == 32)
}
fn after_last(s: const u16[:], ch: u16) -> i64 {
    var at = s.len;
    while at > 0 && s[at - 1] != ch { at--; }
    at
}
// On the X270, THM0 maps to EC.TMP0. Keep treating it as an ACPI estimate.
fn cpu_label(id: const u16[:], x270: bool) -> bool {
    if x270 {
        return label_matches(id, "\\_tz.thm0") || label_matches(id, "\\_tz_.thm0") ||
               label_matches(id, "thm0") || label_matches(id, "_tz.thm0");
    }
    let leaf = id[after_last(id, 46)..];
    label_matches(leaf, "cpu") || label_matches(leaf, "cpuz") ||
        label_matches(leaf, "tcpu") || label_matches(leaf, "cpu0")
}
export fn cpu_candidate(id: const u16[:], x270: bool) -> bool { cpu_label(id, x270) }
struct ThermalSample { name: u16[68], current: f64, low: f64, high: f64 }
struct Zones { known: i32, cpu: i32, graph: i32, temp: f64 }
export fn reset_zones(table: ThermalSample[:], state: Zones) -> Zones {
    // Never replace a missing CPU reading with an unrelated thermal zone.
    for i in table.len { if i < state.known { table[i].current = -1000.0; } }
    Zones { state.known, state.cpu, state.cpu, -1.0 }
}
export fn observe_zone(table: ThermalSample[:], state: Zones, slot: i32,
                       id: const u16[:], c: f64, x270: bool) -> Zones {
    if slot < 0 || slot > state.known || slot >= table.len ||
       id.len == 0 || id.len >= table[slot].name.len { return state; }
    let candidate = cpu_label(id, x270);
    if candidate && !(c > 0.0 && c <= 125.0) { return state; }
    var next = state;
    if slot == state.known {
        table[slot].name[..id.len].move_from(id);
        table[slot].name[id.len] = 0;
        table[slot].low = c;
        table[slot].high = c;
        next.known++;
    }
    table[slot].current = c;
    if c < table[slot].low { table[slot].low = c; }
    if c > table[slot].high { table[slot].high = c; }
    if next.cpu < 0 && candidate { next.cpu = slot; }
    if slot == next.cpu || next.graph < 0 {
        next.graph = slot;
        next.temp = c;
    }
    next
}

export fn sample_thermal(adaptive: bool, page: i32, now: u64, deadline: u64, separate: bool) -> bool {
    !adaptive || page_at(page) == Page.Performance || page_at(page) == Page.SystemInfo || now >= deadline || !separate
}
export fn valid_pack(full: u32, current: u32) -> bool {
    full != 0 && full != 0xffffffff && current != 0xffffffff
}
// A missing driver, an invalid sample, and a usable reading have different
// backoff intervals. Validity must not depend on the chosen polling rate.
struct GpuReading { display: Words, delay: u64, valid: bool }
export fn gpu_observation(version: u32, ok: bool, tenths: u32) -> GpuReading {
    if version < 2400 || !ok { return GpuReading { unavailable(), 60000, false }; }
    if tenths == 0 || tenths > 1500 { return GpuReading { unavailable(), 10000, false }; }
    GpuReading { temperature(tenths / 10.0, false), 2000, true }
}

fn copy_label(dst: u16[:], src: const u16[:]) {
    if dst.len == 0 { return; }
    let n = if src.len < dst.len { src.len } else { dst.len - 1 };
    dst[..n].move_from(src[..n]);
    dst[n] = 0;
}
fn token_end(s: const u16[:], token: const u8[:]) -> i64 {
    if token.len > s.len { return -1; }
    for i in s.len - token.len + 1 {
        if s[i] == token[0] && equals_ascii(s[i..i + token.len], token) { return i + token.len; }
    }
    -1
}
// Reject overflow and missing numeric fields before converting to an index.
fn counter_index(s: const u16[:], first: i64, strict: bool) -> i64 {
    if first < 0 || first >= s.len { return -1; }
    var n = 0;
    var i = first;
    while i < s.len && s[i] >= 48 && s[i] <= 57 {
        n = n * 10 + s[i] - 48;
        if n > 0xffffffff { return -1; }
        i++;
    }
    if i == first || (strict && i < s.len && s[i] != 32) { return -1; }
    n
}
fn bounded_percent(n: f64) -> f64 { if n < 0.0 { 0.0 } else if n > 100.0 { 100.0 } else { n } }
export fn core_reading(cores: f64[:], id: const u16[:], value: f64) {
    update_core(cores, id, value);
}
fn update_core(cores: f64[:], id: const u16[:], value: f64) {
    let start = after_last(id, 44);
    if start == 0 { return; }
    let i = counter_index(id, start, false);
    if i >= 0 && i < cores.len { cores[i] = bounded_percent(value); }
}
export fn disk_index(s: const u16[:], aggregate: i32) -> i32 {
    drive_slot(s, aggregate)
}
fn drive_slot(s: const u16[:], aggregate: i32) -> i32 {
    if label_matches(s, "_total") { return aggregate; }
    let n = counter_index(s, 0, true);
    if n >= 0 && n < aggregate { n as i32 } else { -1 }
}
fn disk_reading(disks: Drive[:], i: i32, name: const u16[:], kind: i32, value: f64) {
    if i < 0 || i >= disks.len { return; }
    copy_label(disks[i].name[..], name);
    if kind == 7 { disks[i].active = bounded_percent(100.0 - value); }
    if kind == 8 { disks[i].read = value; }
    if kind == 9 { disks[i].write = value; }
}

struct EngineName { units: u16[28] }
export fn gpu_reading(samples: Sample[:], loads: f64[:], names: EngineName[:],
                      previous: f64, s: const u16[:], value: f64) -> f64 {
    update_engine(samples, loads, names, previous, s, value)
}
fn update_engine(samples: Sample[:], loads: f64[:], names: EngineName[:],
                      previous: f64, s: const u16[:], value: f64) -> f64 {
    let engine = token_end(s, "_eng_");
    let label = token_end(s, "_engtype_");
    let index = if engine < 0 { 0 } else { counter_index(s, engine, false) };
    var peak = previous;
    if index >= 0 && index < loads.len && index < names.len {
        loads[index] += value;
        if label >= 0 { copy_label(names[index].units[..], s[label..]); }
        if loads[index] > peak { peak = bounded_percent(loads[index]); }
    }
    if s.len <= 4 || !label_matches(s[..4], "pid_") { return peak; }
    let pid = counter_index(s, 4, false);
    if pid < 0 { return peak; }
    let at = lookup_pid(samples, pid as u32);
    if at < 0 || value <= samples[at].gpu { return peak; }
    samples[at].gpu = bounded_percent(value);
    let prefix = "GPU 0 - ";
    for b, i in prefix { samples[at].engine[i] = b; }
    if label >= 0 {
        copy_label(samples[at].engine[prefix.len..prefix.len + 13], s[label..]);
    } else {
        let fallback = "Engine";
        for b, i in fallback { samples[at].engine[prefix.len + i] = b; }
        samples[at].engine[prefix.len + fallback.len] = 0;
    }
    peak
}
struct CpuInterval { elapsed: u64, usage: f64 }
export fn cpu_interval(clock: u64, idle: u64, prior: u64, prior_idle: u64, previous: f64) -> CpuInterval {
    if prior == 0 || clock <= prior || idle < prior_idle { return CpuInterval { 0, previous }; }
    let elapsed = clock - prior;
    CpuInterval { elapsed, 100.0 - percent_ticks(idle - prior_idle, elapsed) }
}
export fn legacy_private(samples: Sample[:], pid: u32, value: f64, highlights: bool, now: u64) {
    let index = lookup_pid(samples, pid);
    if index < 0 || value < 0.0 { return; }
    if highlights && load_jump(samples[index].mem, value, 67108864.0) != 0 {
        samples[index].burstUntil = now + 2000;
    }
    samples[index].mem = value;
    samples[index].priv = true;
}

// Each step returns to the host before parsing a provider buffer. Discard
// the first replacement frame so that rates never cross a provider change.
enum CounterStep { Perflib, Registry, Baseline, Pdh, Switch, Publish, Skip }
export fn counter_start(raw: bool, v2: bool, inventory: bool) -> CounterStep {
    if !raw { CounterStep.Pdh } else if !inventory { CounterStep.Switch }
    else if v2 { CounterStep.Perflib } else { CounterStep.Registry }
}
export fn counter_next(step: CounterStep, ok: bool) -> CounterStep {
    match step {
        Perflib => if ok { CounterStep.Publish } else { CounterStep.Baseline },
        Registry => if ok { CounterStep.Publish } else { CounterStep.Switch },
        Baseline => if ok { CounterStep.Skip } else { CounterStep.Switch },
        Pdh => if ok { CounterStep.Publish } else { CounterStep.Skip },
        _ => CounterStep.Skip
    }
}
struct Interval { elapsed: f64, seconds: f64 }
export fn sensor_interval(first: u64, last: u64, a: u64, b: u64, hz: u64, prior: u64) -> Interval {
    let dt = if last > first { (last - first) as f64 } else { 0.0 };
    let seconds = if hz != 0 && prior == hz && b > a { (b - a) as f64 / hz } else { 0.0 };
    Interval { dt, seconds }
}
struct SensorSums { gpu: f64, shared: f64, dedicated: f64, disk: f64, read: f64, write: f64, zone: f64 }
fn accumulate_counter(prev: f64, v: f64) -> f64 {
    if prev < 0.0 { v } else { prev + v }
}
export fn sensor_input(samples: Sample[:], loads: f64[:], names: EngineName[:], cores: f64[:],
                       disks: Drive[:], current: SensorSums, kind: i32, id: const u16[:], value: f64) -> SensorSums {
    var result = current;
    result.zone = -1000.0;
    if kind == 2 { result.gpu = update_engine(samples, loads, names, current.gpu, id, value); }
    else if kind == 3 { result.shared = accumulate_counter(current.shared, value); }
    else if kind == 4 { result.dedicated = accumulate_counter(current.dedicated, value); }
    else if kind == 5 { update_core(cores, id, value); }
    else if kind >= 7 && kind <= 9 && disks.len != 0 {
        let total = (disks.len - 1) as i32;
        let i = drive_slot(id, total);
        disk_reading(disks, i, id, kind, value);
        if i == total {
            result.disk = disks[i].active;
            result.read = disks[i].read;
            result.write = disks[i].write;
        }
    } else if kind == 10 && value > 180.0 && value < 500.0 { result.zone = value - 273.15; }
    result
}
struct DevicePlan { due: bool, mask: u32, next: u64 }
export fn device_plan(index: i32, tick: u64, deadline: u64, prior: u32, disks: const Drive[:]) -> DevicePlan {
    var mask = prior;
    if index == 3 {
        mask = 0;
        for d, i in disks { if i < 32 && d.name[0] != 0 { mask |= 1 << i; } }
    }
    if prior == mask && tick < deadline { return DevicePlan { false, mask, deadline }; }
    let delay: u64 = match index { 4 => 5000, 3 => 15000, _ => 60000 };
    DevicePlan { true, mask, tick + delay }
}

// Only clear populated engines. A zero-length UTF-16 label hides stale
// suffixes and the next reading always writes its own terminator.
export fn reset_engines(loads: f64[:], names: EngineName[:]) {
    for i in loads.len { if loads[i] != 0.0 { loads[i] = 0.0; } }
    for i in names.len { if names[i].units[0] != 0 { names[i].units[0] = 0; } }
}
