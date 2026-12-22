// SPDX-License-Identifier: GPL-3.0-only
import pages;
import model;
import monitor;

// A hint only. The inventory compacts on exit and a PID may be reused.
var pid_cache: i32[2048] = [0; 2048];
fn lookup_pid(samples: const Sample[:], pid: u32) -> i32 {
    let slot = (((pid as u64) * 2654435761) >> 21) & 2047;
    let index = pid_cache[slot] - 1;
    if index >= 0 && index < samples.len && samples[index].pid == pid { return index; }
    for i in samples.len {
        if samples[i].pid == pid {
            pid_cache[slot] = (i as i32) + 1;
            return i as i32;
        }
    }
    -1
}
export fn by_pid(samples: const Sample[:], pid: u32) -> i32 { lookup_pid(samples, pid) }
export fn by_key(samples: const Sample[:], key: u64) -> i32 {
    for i in samples.len { if samples[i].key == key { return i as i32; } }
    -1
}
// Display keys are only for view retention. Native actions always recheck
// the full creation timestamp against the open process handle.
export fn process_key(pid: u32, start: u64) -> u64 {
    (start ^ ((pid as u64) * 0x9e3779b97f4a7c15)) | 1
}
export fn replaced(old: u64, birth: u64, same_name: bool, signaled: bool) -> bool {
    !same_name || (birth != 0 && old != 0 && birth != old) || (birth == 0 && signaled)
}
export fn first_sample(p: Sample&, key: u64, tick: u64, generation: i32,
                       highlight: bool, system_image: bool) {
    p.key = key;
    p.fresh = true;
    p.cpu = -1.0;
    p.gpu = -1.0;
    p.mem = -1.0;
    p.read = -1.0;
    p.write = -1.0;
    p.group = if p.pid <= 4 || system_image { 2 } else { 1 };
    if generation > 1 && highlight { p.arrivedUntil = tick + 3000; }
}
struct Observation {
    parent: u32, threads: u32, birth: u64, physical: i64,
    ticks: u64, read: u64, write: u64, captured: bool
}
export fn observe_process(p: Sample&, s: Observation, tick: u64, generation: i32, highlight: bool) {
    if s.captured && p.start == s.birth && s.birth != 0 {
        p.capturedAt = tick;
        p.capturedTime = s.ticks;
        p.capturedRead = s.read;
        p.capturedWrite = s.write;
    }
    p.ppid = s.parent;
    p.threads = s.threads;
    p.active = generation;
    p.window = 0;
    p.hung = false;
    if s.physical >= 0 {
        if highlight && p.priv && load_jump(p.mem, s.physical, 67108864.0) != 0 {
            p.burstUntil = tick + 2000;
        }
        p.priv = true;
        p.mem = s.physical;
    }
}
export fn clear_pulses(samples: Sample[:]) {
    for i in samples.len {
        samples[i].arrivedUntil = 0;
        samples[i].burstUntil = 0;
    }
}
fn retired_slot(rows: const Record[:], view: const i32[:], key: u64) -> i32 {
    for j, i in view {
        if j >= 0 && j < rows.len && rows[j].child >= 0 && rows[j].key == key { return i as i32; }
    }
    -1
}
export fn expire_rows(dead: Departed[:], tick: u64) -> bool {
    var changed = false;
    for i in dead.len {
        if dead[i].until != 0 && tick >= dead[i].until {
            dead[i].until = 0;
            dead[i].key = 0;
            changed = true;
        }
    }
    changed
}

export fn record_departure(dead: Departed[:], next: i32, rows: const Record[:], view: const i32[:],
                           key: u64, pid: u32, name: const u16[:], tick: u64, page: i32,
                           enabled: bool, visible: bool) -> i32 {
    if !enabled || !visible || (!process_table(page)) || next < 0 || next >= dead.len { return next; }
    let slot = retired_slot(rows, view, key);
    if slot < 0 { return next; }
    let n = if name.len < 96 { name.len } else { 95 };
    dead[next] = Departed { key, tick + 3000, pid, slot, [0; 96] };
    dead[next].name[..n].move_from(name[..n]);
    if next + 1 == dead.len { 0 } else { next + 1 }
}
struct MemoryUse { used: f64, percent: f64 }
export fn memory_usage(total: u64, available: u64) -> MemoryUse {
    if total == 0 || available > total { return MemoryUse { -1.0, -1.0 }; }
    let used = (total - available) as f64;
    MemoryUse { used, 100.0 * used / total }
}
struct LinkSample {
    id: u64, tick: u64, incoming: u64, outgoing: u64,
    in_errors: u64, out_errors: u64, in_drops: u64, out_drops: u64,
    in_packets: u64, out_packets: u64, in_other: u64, out_other: u64
}
struct LinkRates { rx: f64, tx: f64, errors: u64, drops: u64, packets: u64 }
export fn link_rates(current: LinkSample, id: u64, tick: u64, rx: u64, tx: u64) -> LinkRates {
    let adjacent = current.id == id && tick != 0 && current.tick > tick;
    let incoming = if adjacent && current.incoming >= rx { rate_bytes(current.incoming, rx, current.tick - tick) }
                   else { -1.0 };
    let outgoing = if adjacent && current.outgoing >= tx { rate_bytes(current.outgoing, tx, current.tick - tick) }
                   else { -1.0 };
    LinkRates { incoming, outgoing, current.in_errors + current.out_errors, current.in_drops + current.out_drops,
                current.in_packets + current.out_packets + current.in_other + current.out_other }
}
// Preserve the current baseline until the entire adapter scan has succeeded.
export fn adapter_inventory(active: u64[:], count: i32, found: const u64[:]) -> bool {
    assert(found.len <= active.len);
    var same = count == found.len;
    for id, i in found {
        if active[i] != id { same = false; }
        active[i] = id;
    }
    same
}
