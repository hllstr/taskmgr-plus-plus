// SPDX-License-Identifier: GPL-3.0-only
import commands;

// Page text is addressed by UTF-16 offsets. Slot zero is always the empty
// string. Capacity changes only at the page boundary or before appending.
export fn text_capacity(used: i32, extra: i64, limit: i32) -> i32 {
    if limit < 4096 || used < 0 || extra < 0 || extra > limit - used { return 0; }
    let units = used + extra;
    let n = ((units + 4095) / 4096) * 4096;
    if n > limit { limit } else if n == 0 { 4096 } else { n as i32 }
}
export fn text_append(dst: u16[:], start: i32, source: const u16[:]) -> i32 {
    if start < 0 || start >= dst.len || source.len >= dst.len - start { return -1; }
    let end = start + source.len;
    dst[start..end].move_from(source);
    dst[end] = 0;
    (end + 1) as i32
}
// Leave room for incremental CPU values between full table updates.
export fn text_retained(used: i32, capacity: i32) -> i32 {
    if used < 0 || used > capacity || capacity < 16384 || used > capacity / 3 { return capacity; }
    let keep = text_capacity(used, 512, capacity);
    if keep == 0 { capacity } else { keep }
}
export fn row_identity(key: const u16[:], seed: u64) -> u64 { hash_label(key, seed) }
fn hash_label(key: const u16[:], seed: u64) -> u64 {
    var id = seed + 1469598103934665603;
    for c in key { id = (id ^ c) * 1099511628211; }
    id | 1
}

fn high_surrogate(c: u16) -> bool { c >= 0xd800 && c <= 0xdbff }
fn low_surrogate(c: u16) -> bool { c >= 0xdc00 && c <= 0xdfff }
fn entry_end(s: const u16[:]) -> i64 {
    for c, i in s { if c == 0 { return i; } }
    s.len
}
export fn type_unit(input: u16[:], mode: i32, unit: u16) -> bool {
    if mode != D_SEARCH && mode != D_PALETTE && mode != D_RUN { return false; }
    if unit < 32 || unit == 127 { return false; }
    let i = entry_end(input);
    if i + 1 >= input.len || (mode == D_SEARCH && i == 0 && unit == 47) { return false; }
    if high_surrogate(unit) && i + 2 >= input.len { return false; }
    input[i] = unit;
    input[i + 1] = 0;
    true
}
export fn erase_entry(input: u16[:]) {
    let n = entry_end(input);
    if n == 0 { return; }
    let pair = n >= 2 && low_surrogate(input[n - 1]) && high_surrogate(input[n - 2]);
    input[if pair { n - 2 } else { n - 1 }] = 0;
}
export fn paste_entry(input: u16[:], source: const u16[:]) {
    if input.len == 0 { return; }
    var n = 0;
    while n + 1 < input.len && n < source.len {
        let c = source[n];
        if c == 0 || c == 10 || c == 13 { break; }
        n++;
    }
    if n > 0 && high_surrogate(source[n - 1]) { n--; }
    input[..n].move_from(source[..n]);
    input[n] = 0;
}


// A negative cursor requests growth. No pointer to the native reservation
// escapes a call and no uncommitted page is ever lent as a Goose slice.
extern fn append_units(source: const u16[:], grow: i32) -> i32;
var arena_limit: i32 = 0;
export fn bind_arena(limit: i32) { arena_limit = limit; }
fn store_units(source: const u16[:]) -> i32 {
    if source.len == 0 { return 0; }
    let cursor = append_units(source, 0);
    if cursor >= 0 { return cursor; }
    let cap = text_capacity(-cursor, source.len + 1, arena_limit);
    if cap == 0 { return 0; }
    let pos = append_units(source, cap);
    if pos > 0 { pos } else { 0 }
}
fn store_z(units: const u16[:]) -> i32 { store_units(units[..entry_end(units)]) }

// Leave one normal process view ready when a large page closes. A block
// holds 128 records. Release whole OS pages only, never a live row.
export fn retained_rows(active: i32, processes: i32, high: i32) -> i32 {
    if active < 0 || processes < 0 || high < 384 { return high; }
    let normal = processes + processes / 2;
    let required = if normal > active { normal } else { active };
    let keep = (required + 127) / 128 * 128;
    if keep + 128 <= high { keep } else { high }
}
