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

struct FirmwareFacts {
    installed: u64, slots: u32, used: u32, speed: u32, kind: u32, form: u32,
    clock: u32, maximum: u32, unknown: bool
}
fn little_word(b: const u8[:], at: i64) -> u32 {
    if at < 0 || at + 2 > b.len { return 0; }
    b[at] | ((b[at + 1] as u32) << 8)
}
fn little_dword(b: const u8[:], at: i64) -> u32 {
    if at < 0 || at + 4 > b.len { return 0; }
    little_word(b, at) | (little_word(b, at + 2) << 16)
}
fn dimm(info: FirmwareFacts&, record: const u8[:]) {
    if record.len < 19 { return; }
    info.slots++;
    let size = little_word(record, 12);
    if size == 0xffff { info.unknown = true; return; }
    if size == 0 { return; }
    let rate = little_word(record, 32);
    let speed = if rate == 0xffff { little_dword(record, 88) & 0x7fffffff } else { rate };
    if info.used == 0 {
        info.speed = speed;
        info.kind = record[18];
        info.form = record[14];
    } else {
        if info.speed != speed { info.speed = 0; }
        if info.kind != record[18] { info.kind = 0; }
        if info.form != record[14] { info.form = 0; }
    }
    info.used++;
}
// SMBIOS type 17 can precede its parent. Resolve system arrays before
// counting DIMMs, ignoring unrelated video and flash memory.
export fn decode_smbios(raw: const u8[:], installed: u64) -> FirmwareFacts {
    var info = default<FirmwareFacts>();
    info.installed = installed;
    let size = little_dword(raw, 4) as i64;
    if raw.len < 8 || size > raw.len - 8 { info.unknown = true; return info; }
    let data = raw[8..8 + size];
    var arrays: u32[32] = [0; 32];
    var count: i64 = 0;
    for pass in 2 {
        var pos: i64 = 0;
        while pos < data.len && data[pos] != 127 {
            if data.len - pos < 4 { info.unknown = true; break; }
            let n = data[pos + 1] as i64;
            if n < 4 || n > data.len - pos { info.unknown = true; break; }
            let record = data[pos..pos + n];
            pos += n;
            while pos + 1 < data.len && (data[pos] != 0 || data[pos + 1] != 0) { pos++; }
            if pos + 1 >= data.len { info.unknown = true; break; }
            pos += 2;
            if pass == 0 {
                if record[0] == 16 && n >= 6 && record[5] == 3 {
                    if count >= arrays.len { info.unknown = true; continue; }
                    arrays[count] = little_word(record, 2);
                    count++;
                }
                if record[0] == 4 && n >= 25 && (record[24] & 64) != 0 {
                    let maximum = little_word(record, 20);
                    let speed = little_word(record, 22);
                    if maximum != 0xffff { info.maximum = maximum; }
                    if speed != 0xffff { info.clock = speed; }
                }
            } else if record[0] == 17 && n >= 19 {
                for i in count {
                    if arrays[i] == little_word(record, 4) { dimm(info, record); break; }
                }
            }
        }
    }
    info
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
// A gauge needs one reading. A rate requires the same named instance
// in both frames. Native code performs exact UTF-16 lookup in the table.
enum CounterSource { Engine, Memory, Core, Frequency, PhysicalDisk { index: i32 }, Thermal, Unknown }
struct CounterPlan { source: CounterSource, pair: bool }
export fn counter_plan(family: i32, id: const u16[:], aggregate: i32) -> CounterPlan {
    let source: CounterSource = match family {
        0 => CounterSource.Engine,
        1 => CounterSource.Memory,
        2 => if label_matches(id, "_total") { CounterSource.Frequency } else { CounterSource.Core },
        3 => CounterSource.PhysicalDisk { drive_slot(id, aggregate) },
        4 => CounterSource.Thermal,
        _ => CounterSource.Unknown
    };
    let pair = match source {
        Engine, Core, PhysicalDisk => true,
        Memory, Frequency, Thermal, Unknown => false
    };
    CounterPlan { source, pair }
}
enum Gap { NoBaseline, Clock, Reset, Invalid }
enum Reading {
    Missing { reason: Gap }, Engine { load: f64 }, Memory { shared: f64, dedicated: f64 },
    Shared { bytes: f64 }, Dedicated { bytes: f64 }, Core { busy: f64 }, Frequency { mhz: f64 },
    Disk { idle: f64, read: f64, write: f64 }, Idle { percent: f64 }, Read { rate: f64 },
    Write { rate: f64 }, Temperature { celsius: f64 }
}
fn thermal_reading(kelvin: f64) -> Reading {
    if kelvin > 180.0 && kelvin < 500.0 { return Reading.Temperature { kelvin - 273.15 }; }
    Reading.Missing { Gap.Invalid }
}
// PDH provides already formatted percentages and bytes per second.
export fn formatted_reading(field: i32, value: f64) -> Reading {
    match field {
        2 => Reading.Engine { value }, 3 => Reading.Shared { value },
        4 => Reading.Dedicated { value }, 5 => Reading.Core { value },
        6 => Reading.Frequency { value }, 7 => Reading.Idle { value },
        8 => Reading.Read { value }, 9 => Reading.Write { value },
        10 => thermal_reading(value), _ => Reading.Missing { Gap.Invalid }
    }
}
export fn raw_reading(source: CounterSource, a: const u64[:], b: const u64[:], time: Interval) -> Reading {
    if b.len < 4 { return Reading.Missing { Gap.Invalid }; }
    match source {
        Unknown => Reading.Missing { Gap.Invalid },
        Thermal => thermal_reading(b[0]),
        Memory => Reading.Memory { b[0], b[1] },
        Frequency => Reading.Frequency { b[1] },
        Core, Engine => {
            if a.len == 0 { return Reading.Missing { Gap.NoBaseline }; }
            if time.elapsed <= 0.0 { return Reading.Missing { Gap.Clock }; }
            if b[0] < a[0] { return Reading.Missing { Gap.Reset }; }
            let percent = 100.0 * (b[0] - a[0]) / time.elapsed;
            if source == CounterSource.Core { return Reading.Core { 100.0 - percent }; }
            Reading.Engine { percent }
        },
        PhysicalDisk => {
            if a.len < 4 { return Reading.Missing { Gap.NoBaseline }; }
            if time.seconds <= 0.0 { return Reading.Missing { Gap.Clock }; }
            if b[1] <= a[1] || b[0] < a[0] || b[2] < a[2] || b[3] < a[3] {
                return Reading.Missing { Gap.Reset };
            }
            Reading.Disk { 100.0 * (b[0] - a[0]) / (b[1] - a[1]),
                           (b[2] - a[2]) / time.seconds, (b[3] - a[3]) / time.seconds }
        }
    }
}
struct SensorSums {
    gpu: f64, shared: f64, dedicated: f64, disk: f64, read: f64, write: f64,
    frequency: f64, zone: f64, has_zone: bool
}
fn accumulate_counter(prev: f64, v: f64) -> f64 {
    if prev < 0.0 { v } else { prev + v }
}
fn publish_disk(disks: Drive[:], name: const u16[:], sample: Reading, totals: SensorSums&) {
    if disks.len == 0 { return; }
    let aggregate = (disks.len - 1) as i32;
    let i = drive_slot(name, aggregate);
    if i < 0 || i >= disks.len { return; }
    copy_label(disks[i].name[..], name);
    match sample {
        Disk d => {
            disks[i].active = bounded_percent(100.0 - d.idle);
            disks[i].read = d.read;
            disks[i].write = d.write;
        },
        Idle v => { disks[i].active = bounded_percent(100.0 - v.percent); },
        Read v => { disks[i].read = v.rate; },
        Write v => { disks[i].write = v.rate; },
        _ => { return; }
    }
    if i == aggregate {
        totals.disk = disks[i].active;
        totals.read = disks[i].read;
        totals.write = disks[i].write;
    }
}
export fn sensor_input(samples: Sample[:], loads: f64[:], names: EngineName[:], cores: f64[:],
                       disks: Drive[:], current: SensorSums, id: const u16[:], sample: Reading) -> SensorSums {
    var result = current;
    result.has_zone = false;
    match sample {
        Missing => {},
        Engine v => { result.gpu = update_engine(samples, loads, names, current.gpu, id, v.load); },
        Memory v => {
            result.shared = accumulate_counter(current.shared, v.shared);
            result.dedicated = accumulate_counter(current.dedicated, v.dedicated);
        },
        Shared v => { result.shared = accumulate_counter(current.shared, v.bytes); },
        Dedicated v => { result.dedicated = accumulate_counter(current.dedicated, v.bytes); },
        Core v => { update_core(cores, id, v.busy); },
        Frequency v => { result.frequency = v.mhz; },
        Disk, Idle, Read, Write => { publish_disk(disks, id, sample, result); },
        Temperature v => { result.zone = v.celsius; result.has_zone = true; }
    }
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

struct CounterIds { id: u32[64], count: i32 }
fn counter_label(i: i32, name: const u16[:]) -> bool {
    match i {
        0 => label_matches(name, "gpu engine"),
        1 => label_matches(name, "gpu adapter memory"),
        2 => label_matches(name, "processor information"),
        3 => label_matches(name, "physicaldisk"),
        4 => label_matches(name, "thermal zone information"),
        5 => label_matches(name, "utilization percentage"),
        6 => label_matches(name, "shared usage"),
        7 => label_matches(name, "dedicated usage"),
        8 => label_matches(name, "% processor time"),
        9 => label_matches(name, "processor frequency"),
        10 => label_matches(name, "% idle time"),
        11 => label_matches(name, "% idle time"),
        12 => label_matches(name, "disk read bytes/sec"),
        13 => label_matches(name, "disk write bytes/sec"),
        14 => label_matches(name, "temperature"),
        _ => false
    }
}
fn add_id(ids: CounterIds&, id: u32) -> bool {
    if ids.count < 0 || ids.count > ids.id.len { return false; }
    for i in ids.count { if ids.id[i] == id { return true; } }
    if ids.count == ids.id.len { return false; }
    ids.id[ids.count] = id;
    ids.count++;
    true
}
// English Perflib MULTI_SZ. Each numeric ID and label must terminate inside
// the reported byte count. Idle time deliberately supplies two typed fields.
export fn counter_dictionary(data: const u16[:], keys: CounterIds[:]) -> bool {
    if keys.len != 15 || data.len == 0 { return false; }
    for i in keys.len { keys[i].count = 0; }
    var p: i64 = 0;
    while p < data.len && data[p] != 0 {
        var id: u64 = 0;
        while p < data.len && data[p] != 0 {
            if data[p] < 48 || data[p] > 57 { return false; }
            id = id * 10 + (data[p] - 48);
            if id >= 0xffffffff { return false; }
            p++;
        }
        if p >= data.len { return false; }
        p++;
        let start = p;
        while p < data.len && data[p] != 0 { p++; }
        if p == data.len { return false; }
        for i in keys.len {
            if counter_label(i as i32, data[start..p]) && !add_id(keys[i], id as u32) { return false; }
        }
        p++;
    }
    true
}
export fn counter_query(keys: const CounterIds[:], thermal: bool, dst: u16[:]) -> bool {
    if keys.len != 15 || dst.len == 0 { return false; }
    for key in keys { if key.count <= 0 || key.count > key.id.len { return false; } }
    let sets = if thermal { 5 } else { 4 };
    var p: i64 = 0;
    for i in sets {
        if keys[i].count != 1 { return false; }
        let word = digits(keys[i].id[0]);
        if i > 0 {
            if p + 1 >= dst.len { return false; }
            dst[p] = 32;
            p++;
        }
        for c in word.units {
            if c == 0 { break; }
            if p + 1 >= dst.len { return false; }
            dst[p] = c;
            p++;
        }
    }
    dst[p] = 0;
    true
}
struct InstanceLink { next: i32, equal: bool }
extern fn instance_link(index: i32, name: const u16[:]) -> InstanceLink;
export fn paired_instance(first: i32, count: i32, name: const u16[:]) -> i32 {
    if count <= 0 { return -1; }
    var cursor = first;
    for i in count {
        if cursor <= 0 || cursor > count { break; }
        let link = instance_link(cursor - 1, name);
        if link.equal { return cursor - 1; }
        cursor = link.next;
    }
    -1
}
