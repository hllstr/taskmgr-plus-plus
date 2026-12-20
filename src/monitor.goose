// SPDX-License-Identifier: GPL-3.0-only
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
