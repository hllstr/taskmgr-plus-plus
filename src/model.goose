// SPDX-License-Identifier: GPL-3.0-only
import monitor;
import details;
import text;

// Win64 snapshots are borrowed only for the duration of a call.
// The host checks the packed layouts against its native records in bridge.h.
struct Sample {
    pid: u32, ppid: u32, threads: u32, align_key: u32,
    key: u64, start: u64, time: u64, arrivedUntil: u64, burstUntil: u64,
    group: i32, active: i32, history: i32,
    name: u16[32], longSlot: u32,
    cpu: f64, mem: f64, gpu: f64, priorGpu: f64, read: f64, write: f64, rb: u64, wb: u64, ioAt: u64,
    capturedAt: u64, capturedTime: u64, capturedRead: u64, capturedWrite: u64,
    engine: u16[24], hung: bool, fresh: bool, priv: bool, accessible: bool, visible: bool, tail: u8[3]
}
struct Totals {
    name: u16[32], longSlot: u32, gap: u32, ticks: u64, rd: f64, wr: f64, peak: f64, running: i32, tail: u32
}
// Processes and Details share a compact row. Name the columns explicitly
// because the same slot has a different meaning in each view.
let col_image: i32 = 0;
let col_status: i32 = 1;
let col_cpu: i32 = 2;
let col_memory: i32 = 3;
let col_disk: i32 = 4;
let col_network: i32 = 5;
let col_gpu: i32 = 6;
let col_engine: i32 = 7;
let col_power: i32 = 8;
let col_trend: i32 = 9;
let col_pid: i32 = 1;
let col_working_set: i32 = 3;
let col_age: i32 = 4;
let col_threads: i32 = 5;
let col_priority: i32 = 6;
let col_read: i32 = 7;
let col_write: i32 = 8;
let col_parent: i32 = 9;
let col_detail_gpu: i32 = 10;
let col_path: i32 = 11;

struct Record {
    key: u64, pid: u32, group: i32, family: i32, child: i32, ref: i32,
    show: bool, pin: bool, flash: u8, valueTone: u8, text: i32[12], val: f64[12]
}
struct Departed { key: u64, until: u64, pid: u32, position: i32, name: u16[96] }
struct Traffic { key: u64, net: u64, io: u64, netRate: f64, diskRate: f64 }

export fn pulse(enabled: bool, tick: u64, arrived: u64, burst: u64) -> u8 {
    if !enabled { 0 } else if arrived > tick { 1 } else if burst > tick { 2 } else { 0 }
}
// Each live sample holds its own prior value. Missing observations and
// disabled highlights use the same sentinel as a missing GPU reading.
export fn begin_gpu(samples: Sample[:], native: bool, highlight: bool) {
    for i in samples.len {
        samples[i].priorGpu = if highlight { samples[i].gpu } else { -1.0 };
        if !native { samples[i].priv = false; }
        samples[i].gpu = -1.0;
        samples[i].engine[0] = 0;
    }
}
export fn finish_gpu(samples: Sample[:], tick: u64) {
    for i in samples.len {
        if load_jump(samples[i].priorGpu, samples[i].gpu, 20.0) != 0 {
            samples[i].burstUntil = tick + 2000;
        }
    }
}

export fn count_running(samples: const Sample[:], totals: Totals[:]) {
    for i in totals.len { totals[i].running = 0; }
    for i in samples.len {
        let h = samples[i].history;
        if h >= 0 && h < totals.len { totals[h].running++; }
    }
}
export fn roll_traffic(samples: const Sample[:], rates: Traffic[:], tick: u64, last: u64) {
    let valid = last != 0 && tick > last;
    for i in samples.len {
        if i >= rates.len { break; }
        let prev = rates[i];
        let key = samples[i].key;
        var next = Traffic { key, 0, 0, -1.0, -1.0 };
        if valid && prev.key == key {
            let seconds = (tick - last) / 1000.0;
            next.netRate = prev.net / seconds;
            next.diskRate = prev.io / seconds;
        }
        rates[i] = next;
    }
}


// If one I/O query fails, the next delta spans the entire gap. Never
// divide two samples by the shorter interval since an unrelated CPU tick.
enum Transfers { Missing, Observed { read: u64, write: u64 } }
fn account_transfers(p: Sample&, totals: Totals[:], tick: u64, sample: Transfers) {
    p.read = -1.0;
    p.write = -1.0;
    match sample {
        Missing => {},
        Observed current => {
            if p.ioAt != 0 && tick > p.ioAt {
                p.read = rate_bytes(current.read, p.rb, tick - p.ioAt);
                p.write = rate_bytes(current.write, p.wb, tick - p.ioAt);
                let h = p.history;
                if h >= 0 && h < totals.len && current.read >= p.rb && current.write >= p.wb {
                    totals[h].rd += current.read - p.rb;
                    totals[h].wr += current.write - p.wb;
                }
            }
            p.ioAt = tick;
            p.rb = current.read;
            p.wb = current.write;
        }
    }
}
export fn missed_sample(p: Sample&) {
    p.fresh = true;
    p.cpu = -1.0;
    p.read = -1.0;
    p.write = -1.0;
}
export fn account(p: Sample&, totals: Totals[:], ticks: u64, system: u64,
                  tick: u64, highlight: bool, io: bool, rd: u64, wr: u64) {
    let h = p.history;
    let tracked = h >= 0 && h < totals.len;
    if !p.fresh && system != 0 && ticks >= p.time {
        let delta = ticks - p.time;
        let cpu = percent_ticks(delta, system);
        if highlight && load_jump(p.cpu, cpu, 20.0) != 0 { p.burstUntil = tick + 2000; }
        p.cpu = cpu;
        if tracked { totals[h].ticks += delta; }
    }
    p.time = ticks;
    if tracked && p.mem > totals[h].peak { totals[h].peak = p.mem; }
    let sample: Transfers = if io { Transfers.Observed { rd, wr } } else { Transfers.Missing };
    account_transfers(p, totals, tick, sample);
    p.fresh = false;
}

fn find_key(keys: const u64[:], key: u64) -> i32 {
    for k, i in keys { if k == key { return i as i32; } }
    -1
}
export fn key_index(keys: const u64[:], key: u64) -> i32 { find_key(keys, key) }
export fn toggle_key(keys: u64[:], count: i32, key: u64) -> i32 {
    if count < 0 || count > keys.len { return 0; }
    let i = find_key(keys[..count], key);
    if i >= 0 {
        keys[i] = keys[count - 1];
        return count - 1;
    }
    if count >= keys.len { return count; }
    keys[count] = key;
    count + 1
}
export fn prune_keys(keys: u64[:], samples: const Sample[:]) -> i32 {
    var n = keys.len;
    var i = n;
    while i > 0 {
        i--;
        var live = false;
        for j in samples.len {
            if samples[j].key == keys[i] { live = true; break; }
        }
        if !live { n--; keys[i] = keys[n]; }
    }
    n as i32
}

// Keep lookup space proportional to the live inventory. The native table can
// move a row when a process exits, so never retain a slot across snapshots.
fn slot_count(n: i64) -> i64 {
    var size = 16;
    while size < n * 2 { size *= 2; }
    size
}
fn pid_bucket(pid: u32, n: i64) -> i64 {
    ((((pid as u64) * 2654435761) >> 12) as i64) % n
}
extern fn same_image(left: i32, right: i32) -> bool;
extern fn contains_text(offset: i32) -> bool;
fn matches_pid(pid: u32, query: const u16[:]) -> bool {
    if pid == 0 || query.len == 0 || query.len > 10 { return false; }
    let digits = str(pid);
    if query.len > digits.len { return false; }
    for start in digits.len - query.len + 1 {
        var same = true;
        for ch, i in query {
            if digits[start + i] != ch { same = false; break; }
        }
        if same { return true; }
    }
    false
}

fn matches_query(rows: const Record[:], i: i64, cols: i64, query: const u16[:]) -> bool {
    if matches_pid(rows[i].pid, query) { return true; }
    for c in cols {
        if contains_text(rows[i].text[c]) { return true; }
    }
    false
}
export fn filter_rows(rows: Record[:], cols: i64, query: const u16[:]) {
    for i in rows.len { rows[i].show = matches_query(rows, i, cols, query); }
}
// One scratch record per process. Each record doubles as a bucket head,
// with collision chains linked by index. No second growable array is needed.
struct Family { root: i32, size: i32, header: i32, head: i32, next: i32, opened: bool }
export fn assemble(samples: const Sample[:], rows: Record[:], pins: const u64[:],
                   expanded: const u64[:], groups: i32[:], tick: u64, highlight: bool,
                   grouped: bool, query: const u16[:], cols: i64) -> i32 {
    let searching = query.len != 0;
    let n = samples.len;
    let na = if grouped { store_utf8("N/A") } else { 0 };
    var links: Family[>..] = [];
    if grouped {
        for i in n { links.push(Family { i as i32, 0, -1, -1, -1, false }); }
    }
    for i in n {
        rows[i].flash = pulse(highlight, tick, samples[i].arrivedUntil, samples[i].burstUntil);
        rows[i].pin = find_key(pins, samples[i].key) >= 0;
        rows[i].show = !searching || matches_query(rows, i, cols, query);
        if grouped {
            rows[i].group = if samples[i].visible { 0 } else { samples[i].group };
            let bucket = pid_bucket(samples[i].pid, n);
            links[i].next = links[bucket].head;
            links[bucket].head = i as i32;
        }
    }
    if !grouped { return n as i32; }
    for i in n {
        var root = i as i32;
        for depth in 64 {
            let pid = samples[root].ppid;
            var parent = links[pid_bucket(pid, n)].head;
            while parent >= 0 && samples[parent].pid != pid { parent = links[parent].next; }
            if parent < 0 || parent == root || samples[parent].start > samples[root].start ||
               !same_image(parent, i as i32) { break; }
            root = parent;
        }
        links[i].root = root;
        links[root].size++;
    }
    var size = n;
    for i in n {
        if links[i].size < 2 || size == rows.len { continue; }
        let key = samples[i].key ^ 0x8000000000000000;
        links[i].header = size as i32;
        links[i].opened = searching || find_key(expanded, key) >= 0;
        rows[size].key = key;
        rows[size].pid = samples[i].pid;
        rows[size].ref = i as i32;
        rows[size].group = rows[i].group;
        rows[size].family = size as i32;
        rows[size].child = -1;
        rows[size].show = false;
        rows[size].pin = false;
        rows[size].flash = 0;
        rows[size].valueTone = 0;
        rows[size].text = [0; 12];
        rows[size].val = [0.0; 12];
        rows[size].text[col_image] = process_name(i as i32, links[i].size);
        for c in 5 { rows[size].val[c + col_cpu] = -1.0; }
        size++;
    }
    // Accumulate each member once, regardless of the number of families.
    for i in n {
        let root = links[i].root;
        let h = links[root].header;
        if h < 0 { continue; }
        rows[h].show = rows[h].show || rows[i].show;
        rows[h].pin = rows[h].pin || rows[i].pin;
        if !links[root].opened {
            if rows[i].flash > rows[h].flash { rows[h].flash = rows[i].flash; }
            rows[i].show = false;
        }
        if rows[i].group < rows[h].group { rows[h].group = rows[i].group; }
        rows[i].child = 1;
        rows[i].family = h;
        for k in 4 {
            let c = k + col_cpu;
            let v = rows[i].val[c];
            if v >= 0.0 {
                if rows[h].val[c] < 0.0 { rows[h].val[c] = 0.0; }
                rows[h].val[c] += v;
            }
        }
        if samples[i].gpu > rows[h].val[col_gpu] { rows[h].val[col_gpu] = samples[i].gpu; }
    }
    for i in groups.len { groups[i] = 0; }
    for i in size {
        if rows[i].child > 0 {
            let h = rows[i].family;
            rows[i].group = rows[h].group;
            rows[i].pin = rows[h].pin;
        } else {
            if rows[i].child < 0 {
                for k in 8 {
                    let c = k + col_cpu;
                    let v = rows[i].val[c];
                    rows[i].text[c] = if c > col_gpu || v < 0.0 { na }
                                      else if c == col_cpu || c == col_gpu { format_percent(v) }
                                      else { format_bytes(v, c != col_memory) };
                }
            }
            if rows[i].show { groups[rows[i].group]++; }
        }
    }
    size as i32
}

export fn refresh_cpu(samples: const Sample[:], rows: Record[:], tick: u64, highlight: bool) {
    for i in rows.len {
        if rows[i].child < 0 { rows[i].val[col_cpu] = -1.0; }
    }
    for i in samples.len {
        rows[i].flash = pulse(highlight, tick, samples[i].arrivedUntil, samples[i].burstUntil);
        let cpu = samples[i].cpu;
        rows[i].val[col_cpu] = cpu;
        if rows[i].child > 0 && cpu >= 0.0 {
            let h = rows[i].family;
            if rows[h].val[col_cpu] < 0.0 { rows[h].val[col_cpu] = 0.0; }
            rows[h].val[col_cpu] += cpu;
        }
    }
    let idle = format_percent(0.0);
    for i in rows.len {
        let v = rows[i].val[col_cpu];
        if v >= 0.0 { rows[i].text[col_cpu] = if v == 0.0 { idle } else { format_percent(v) }; }
    }
}

// The ABI returns offsets into the active page and borrows each input synchronously.
fn store_words(value: Words) -> i32 { store_z(value.units) }
fn format_number(value: u32) -> i32 { store_words(digits(value)) }
fn format_percent(value: f64) -> i32 { store_words(percent(value)) }
fn format_bytes(value: f64, rate: bool) -> i32 { store_words(human_size(value, rate)) }
fn format_time(value: i64) -> i32 { store_words(elapsed_text(value)) }
extern fn read_image(index: i32, out: u16[:]) -> i32;
fn process_name(index: i32, members: i32) -> i32 {
    var name: u16[300] = [0; 300];
    let n = read_image(index, name[..260]);
    if members <= 0 { return store_units(name[..n]); }
    let tail = suffix(join_text(literal_text(" ("), digits(members as u64)), ")");
    let count = entry_end(tail.units);
    name[n..n + count].move_from(tail.units[..count]);
    store_units(name[..n + count])
}
extern fn working_set(index: i32, fallback: f64) -> f64;
extern fn priority_class(index: i32) -> u32;
fn priority_name(index: i32) -> i32 {
    let label = match priority_class(index) {
        32 => "Normal", 64 => "Low", 32768 => "Above normal", 16384 => "Below normal",
        128 => "High", 256 => "Realtime", _ => "N/A"
    };
    store_utf8(label)
}
extern fn read_path(index: i32, out: u16[:]) -> i32;
fn process_path(index: i32, missing: i32) -> i32 {
    var path: u16[1024] = [0; 1024];
    let n = read_path(index, path);
    if n <= 0 { missing } else { store_units(path[..n]) }
}
fn store_utf8(value: const u8[:]) -> i32 { store_words(literal_text(value)) }
fn put_bytes(row: Record&, col: i32, v: f64, rate: bool) {
    row.val[col] = v;
    row.text[col] = format_bytes(v, rate);
}
fn put_load(row: Record&, col: i32, v: f64, fallback: i32, idle: i32) {
    if v >= 0.0 {
        row.val[col] = v;
        row.text[col] = if v == 0.0 { idle } else { format_percent(v) };
    } else { row.text[col] = fallback; }
}
export fn process_rows(samples: const Sample[:], rows: Record[:], traffic: const Traffic[:],
                       details: bool, clock: u64) {
    let na = store_utf8("N/A");
    // Identical idle values share one immutable arena entry per refresh.
    let idle = format_percent(0.0);
    let pending = store_utf8("…");
    let restricted = store_utf8("Restricted");
    let unresponsive = store_utf8("Not responding");
    for i in samples.len {
        let index = i as i32;
        rows[i].key = samples[i].key;
        rows[i].family = index;
        rows[i].ref = index;
        rows[i].pid = samples[i].pid;
        rows[i].group = 0;
        rows[i].child = 0;
        rows[i].valueTone = 0;
        rows[i].text = [0; 12];
        rows[i].val = [0.0; 12];
        rows[i].text[col_image] = if samples[i].longSlot == 0 { store_z(samples[i].name) } else { process_name(index, 0) };
        if !details { rows[i].val[col_cpu] = -1.0; }
        put_load(rows[i], col_cpu, samples[i].cpu, if samples[i].start != 0 { pending } else { na }, idle);
        if details {
            rows[i].text[col_pid] = format_number(samples[i].pid);
            rows[i].val[col_pid] = samples[i].pid;
            put_bytes(rows[i], col_working_set, working_set(index, samples[i].mem), false);
            let age = age_seconds(samples[i].start, clock);
            rows[i].val[col_age] = age;
            rows[i].text[col_age] = format_time(age);
            rows[i].val[col_threads] = samples[i].threads;
            rows[i].text[col_threads] = format_number(samples[i].threads);
            rows[i].text[col_priority] = priority_name(index);
            put_bytes(rows[i], col_read, samples[i].read, true);
            put_bytes(rows[i], col_write, samples[i].write, true);
            rows[i].val[col_parent] = samples[i].ppid;
            rows[i].text[col_parent] = format_number(samples[i].ppid);
            put_load(rows[i], col_detail_gpu, samples[i].gpu, na, idle);
            rows[i].text[col_path] = process_path(index, na);
        } else {
            rows[i].text[col_status] = if samples[i].hung { unresponsive }
                              else if !samples[i].accessible || samples[i].start == 0 { restricted }
                              else { 0 };
            put_bytes(rows[i], col_memory, samples[i].mem, false);
            if i < traffic.len && traffic[i].key == samples[i].key {
                put_bytes(rows[i], col_disk, traffic[i].diskRate, true);
                put_bytes(rows[i], col_network, traffic[i].netRate, true);
            } else {
                rows[i].text[col_disk] = na;
                rows[i].text[col_network] = na;
                rows[i].val[col_disk] = -1.0;
                rows[i].val[col_network] = -1.0;
            }
            rows[i].val[col_gpu] = -1.0;
            put_load(rows[i], col_gpu, samples[i].gpu, na, idle);
            rows[i].text[col_engine] = if samples[i].engine[0] != 0 { store_z(samples[i].engine) } else { na };
            rows[i].text[col_power] = na;
            rows[i].text[col_trend] = na;
        }
    }
}
