// SPDX-License-Identifier: GPL-3.0-only
import pages;
// All sampling deadlines use the same monotonic Windows tick count.
// Bit mask returned to the native host. The UI loop does not busy-wait.
var due: u64[7] = [0; 7];
// Active, idle, background and minimized. Mode 4 preserves legacy minimized timing.
var prior_mode: i64 = -1;
export fn pace(mode: i64) -> u64 {
    match mode { 1 => 1000, 2 => 2000, 3 => 5000, 4 => 2000, _ => 250 }
}
export fn schedule(tick: u64, mode: i64) -> i64 {
    let intervals: u64[7] = [250, 500, 1000, 5000, 2000, 1000, 1000];
    var events = 0;
    let period = pace(mode);
    for base, i in intervals {
        let dt = if base < period { period } else { base };
        if tick >= due[i] || (mode != prior_mode && base < 5000) {
            due[i] = tick + dt;
            events = events | (1 << i);
        }
    }
    prior_mode = mode;
    events
}
export fn next_delay(tick: u64) -> i64 {
    var dt: u64 = 5000;
    for deadline in due {
        if tick >= deadline { return 0; }
        if deadline - tick < dt { dt = deadline - tick; }
    }
    dt as i64
}
// Compare only adjacent valid samples. No log, time series, or notification.
export fn load_jump(prev: f64, current: f64, min_jump: f64) -> i64 {
    if prev >= 0.0 && current >= prev + min_jump { 1 } else { 0 }
}
export fn age_seconds(start: u64, timestamp: u64) -> i64 {
    if start == 0 || timestamp < start { return -1; }
    ((timestamp - start) / 10000000) as i64
}
export fn percent_ticks(delta: u64, ticks: u64) -> f64 {
    if ticks == 0 { return -1.0; }
    if delta >= ticks { return 100.0; }
    return delta * 100.0 / ticks;
}
export fn rate_bytes(current: u64, prior: u64, elapsed: u64) -> f64 {
    if elapsed == 0 || current < prior { return -1.0; }
    return (current - prior) * 1000.0 / elapsed;
}
// Display thresholds, not a diagnosis of hardware health.
// The CPU estimate is rounded to whole degrees on screen. Use those same
// degrees for the graph, the value, and the legend. Never classify other zones.
fn warm_celsius() -> i64 { 70 }
fn hot_celsius() -> i64 { 90 }
export fn temperature_level(degrees: i64) -> i64 {
    if degrees < 0 { return 0; }
    if degrees >= hot_celsius() { 3 } else if degrees >= warm_celsius() { 2 } else { 1 }
}
// No universal limit exists for bandwidth or an unidentified ACPI sensor.
export fn signal_level(k: i64, v: i64) -> i64 {
    if v < 0 { return 0; }
    if k == 5 { return if v <= 10 { 3 } else if v <= 25 { 2 } else { 1 }; }
    if k < 0 || k > 3 { return 0; }
    if v >= 90 { 3 } else if v >= 70 { 2 } else { 1 }
}

export fn heat_level(col: i64, v: f64, ram: f64) -> i64 {
    if v <= 0.0 { return 0; }
    if col == 3 && ram > 0.0 {
        let share = v * 100.0 / ram;
        return if share >= 25.0 { 3 } else if share >= 10.0 { 2 } else if share >= 1.0 { 1 } else { 0 };
    }
    if col == 2 || col == 6 {
        return if v >= 50.0 { 3 } else if v >= 25.0 { 2 } else if v >= 0.5 { 1 } else { 0 };
    }
    if col == 4 || col == 5 {
        let t = if col == 4 { v / 1048576.0 } else { v / 131072.0 };
        return if t >= 20.0 { 51 } else if t >= 5.0 { 50 } else if t >= 0.5 { 49 } else { 0 };
    }
    0
}

export fn update_mode(tick: u64, last_input: u64, adaptive: bool, hidden: bool, background: bool) -> i32 {
    if !adaptive { return if hidden { 4 } else { 0 }; }
    if hidden { 3 } else if background { 2 } else if tick >= last_input + 5000 { 1 } else { 0 }
}
fn earlier(tick: u64, wait: u64, active: bool, deadline: u64) -> u64 {
    if !active { return wait; }
    if deadline <= tick { return 0; }
    if deadline - tick < wait { deadline - tick } else { wait }
}
export fn next_wakeup(tick: u64, next_sample: u64, watching: bool, task: u64,
                      trimming: bool, trim: u64, hold: u64, interacting: bool) -> u32 {
    let a = earlier(tick, next_sample, watching, task);
    let b = earlier(tick, a, trimming, trim);
    earlier(tick, b, hold != 0 && !interacting, hold) as u32
}
enum Redraw { None, CpuColumn, Rows, Order }
struct Refresh {
    discover: bool, measure: bool, slow: bool, battery: bool, metrics: bool,
    record: bool, redraw: Redraw, gaps: u64
}
var last_second: u64 = 0;
export fn plan_refresh(tick: u64, mask: i32, initializing: bool, page: i32, refresh: bool,
                       searching: bool, complete: bool, reorder: bool) -> Refresh {
    let fast = (mask & 1) != 0;
    let inventory = (mask & 2) != 0;
    let slow = !initializing && (mask & 4) != 0;
    let metrics = fast || slow || refresh;
    let second = tick / 1000;
    let record = metrics && (mask & 32) != 0 && second > last_second;
    var gaps: u64 = 0;
    if record {
        if last_second != 0 { gaps = second - last_second - 1; }
        last_second = second;
    }
    let processes = process_table(page) || page_at(page) == Page.History;
    let system = page_at(page) == Page.Users || page_at(page) == Page.Services || page_at(page) == Page.Network || page_at(page) == Page.SystemInfo;
    var redraw = Redraw.None;
    if fast && !inventory && !slow && page_at(page) == Page.Processes && !refresh && !searching && complete {
        redraw = Redraw.CpuColumn;
    } else if ((fast || inventory || slow) && processes) || ((mask & 16) != 0 && system) || refresh {
        redraw = Redraw.Rows;
    } else if reorder { redraw = Redraw.Order; }
    Refresh { inventory, fast, slow, (mask & 8) != 0, metrics, record, redraw, gaps }
}

struct DiskSample {
    time: u64, ops: u32, reads: u32, writes: u32, queue: u32, have: u32, tail: u32
}
struct Drive {
    active: f64, read: f64, write: f64, latency: f64, iopsR: f64, iopsW: f64,
    queue: i64, name: u16[96]
}
export fn disk_rates(out: Drive&, a: const DiskSample&, b: const DiskSample&,
                     hz: u64, seconds: f64, same: bool) {
    if (b.have & 1) != 0 { out.queue = b.queue; }
    if !same || hz == 0 || seconds <= 0.0 { return; }
    let both = a.have & b.have;
    if (both & 6) == 6 && b.ops > a.ops && b.time >= a.time {
        out.latency = (b.time - a.time) * 1000.0 / hz / (b.ops - a.ops);
    }
    if (both & 8) != 0 && b.reads >= a.reads { out.iopsR = (b.reads - a.reads) / seconds; }
    if (both & 16) != 0 && b.writes >= a.writes { out.iopsW = (b.writes - a.writes) / seconds; }
}
struct RatesResult { valid: bool, primary: f64, read: f64, write: f64 }
export fn counter_rates(a: const u64[:], b: const u64[:], disk: bool, cpu: bool,
                        dt: f64, seconds: f64) -> RatesResult {
    var result = RatesResult { false, -1.0, -1.0, -1.0 };
    if b[0] < a[0] { return result; }
    if disk {
        if b[1] <= a[1] || b[2] < a[2] || b[3] < a[3] || seconds <= 0.0 { return result; }
        result.primary = 100.0 * (b[0] - a[0]) / (b[1] - a[1]);
        result.read = (b[2] - a[2]) / seconds;
        result.write = (b[3] - a[3]) / seconds;
    } else {
        if dt <= 0.0 { return result; }
        let pct = 100.0 * (b[0] - a[0]) / dt;
        result.primary = if cpu { 100.0 - pct } else { pct };
    }
    result.valid = true;
    result
}
struct Bandwidth { rx: f64, tx: f64, peak: f64 }
export fn bandwidth(active: bool, tick: u64, last: u64, rx: u64, tx: u64,
                    prior_rx: u64, prior_tx: u64, peak: f64) -> Bandwidth {
    var result = Bandwidth { -1.0, -1.0, peak };
    if active && last != 0 && tick > last && rx >= prior_rx && tx >= prior_tx {
        result.rx = rate_bytes(rx, prior_rx, tick - last);
        result.tx = rate_bytes(tx, prior_tx, tick - last);
        if result.rx > result.peak { result.peak = result.rx; }
        if result.tx > result.peak { result.peak = result.tx; }
    }
    result
}
export fn signal_percent(v: f64) -> i32 {
    if v < 0.0 { -1 } else if v >= 100.0 { 100 } else { (v + 0.5) as i32 }
}

// Resident bytes are sampled only while Statistics is visible. Stamped slots
// prevent a previous visit from filling gaps in the current 60-second window.
var resident_bytes: u64[60] = [0; 60];
var resident_time: u64[60] = [0; 60];
let private_target: u64 = 5000000;
fn bytes_at(second: u64) -> u64 {
    let slot = second % 60;
    if second == 0 || resident_time[slot] != second { 0 } else { resident_bytes[slot] }
}
export fn resident_point(second: u64, age: i64) -> u64 {
    if age < 0 || age >= 60 || (age as u64) > second { return 0; }
    bytes_at(second - (age as u64))
}
struct Trend { peak: u64, sum: u64, scale: u64, count: i32 }
export fn track_memory(second: u64, bytes: u64) -> Trend {
    resident_bytes[second % 60] = bytes;
    resident_time[second % 60] = second;
    var result = Trend { 0, 0, private_target, 0 };
    for age in 60 {
        if (age as u64) > second { break; }
        let b = bytes_at(second - (age as u64));
        if b == 0 { continue; }
        if b > result.peak { result.peak = b; }
        result.sum += b;
        result.count++;
    }
    let rounded = ((result.peak + 999999) / 1000000) * 1000000;
    if rounded > private_target { result.scale = rounded; }
    result
}
export fn memory_level(valid: bool, bytes: u64) -> i64 {
    if !valid { 0 } else if bytes < private_target { 1 } else if bytes < 6000000 { 2 } else { 3 }
}
