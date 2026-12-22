// SPDX-License-Identifier: GPL-3.0-only
import pages;
import std;
import model;

extern fn compare_text(left: i32, right: i32) -> i32;

// Only indexes move. UTF-16 strings stay in the native arena, and only tied
// numeric values need an ordinal comparison in the host.
fn before(rows: const Record[:], a: i32, b: i32, page: i64, col: i64, desc: bool) -> bool {
    if page_at(page) == Page.Processes && col != 0 {
        if col >= col_cpu && col <= col_gpu {
            let missing = rows[a].val[col] < 0.0;
            if missing != (rows[b].val[col] < 0.0) { return !missing; }
        }
    } else {
        if rows[a].group != rows[b].group { return rows[a].group < rows[b].group; }
        if rows[a].pin != rows[b].pin { return rows[a].pin; }
    }
    let grouped = page_at(page) == Page.Processes && col == 0;
    let x = if grouped { rows[a].family } else { a };
    let y = if grouped { rows[b].family } else { b };
    if x != y {
        if page_at(page) == Page.SystemInfo || page_at(page) == Page.Settings { return if desc { x > y } else { x < y }; }
        let lhs = rows[x].val[col];
        let rhs = rows[y].val[col];
        if lhs != rhs { return if desc { lhs > rhs } else { lhs < rhs }; }
        let order = compare_text(rows[x].text[col], rows[y].text[col]);
        if order != 0 { return if desc { order > 0 } else { order < 0 }; }
        return x < y;
    }
    if rows[a].child != rows[b].child { return rows[a].child < rows[b].child; }
    a < b
}
export fn ordered_view(rows: const Record[:], view: i32[:], page: i64, col: i64,
                       desc: bool, folded: i64) -> i32 {
    // Leave room for the three category headers. Unfolding into the front
    // can never overtake an unread index. Flat lists need no second pass.
    let grouped = page_at(page) == Page.Processes && col == 0;
    let base = if grouped { 3 } else { 0 };
    var end = base;
    for i in rows.len {
        if rows[i].show { view[end] = i as i32; end++; }
    }
    sort(view[base..end]) { a, b => before(rows, a, b, page, col, desc) };
    if !grouped { return end as i32; }
    var section: i32 = -1;
    var n = 0;
    for j in base..end {
        let i = view[j];
        if section != rows[i].group {
            section = rows[i].group;
            view[n] = -1 - section;
            n++;
        }
        if (folded & (1 << section)) != 0 { continue; }
        view[n] = i;
        n++;
    }
    n as i32
}

// Reserved indexes are inert. -1..-3 are group headers, -100 a vacant
// position, and -101 and below transient highlights for departed processes.
export fn snapshot_order(rows: const Record[:], view: const i32[:],
                         dead: const Departed[:], frozen: u64[:]) {
    for id, i in view {
        frozen[i] = if id >= 0 { rows[id].key }
                    else if id >= -3 { id as u64 }
                    else if id <= -101 && -101 - id < dead.len { dead[-101 - id].key }
                    else { 0 };
    }
}
fn key_slot(key: u64, mask: i64) -> i64 { ((key ^ (key >> 32)) as i64) & mask }
export fn frozen_view(rows: const Record[:], view: i32[:], dead: const Departed[:],
                      frozen: const u64[:], tick: u64) -> i32 {
    let size = slot_count(rows.len);
    let mask = size - 1;
    var map: i32[>..] = [];
    map.resize(size, -1);
    for i in rows.len {
        var j = key_slot(rows[i].key, mask);
        while map[j] >= 0 { j = (j + 1) & mask; }
        map[j] = i as i32;
    }
    for key, i in frozen {
        if key >= 0xfffffffffffffffd { view[i] = key as i32; continue; }
        var j = key_slot(key, mask);
        while map[j] >= 0 && rows[map[j]].key != key { j = (j + 1) & mask; }
        if map[j] >= 0 { view[i] = map[j]; continue; }
        view[i] = -100;
        if key != 0 {
            for k in dead.len {
                if dead[k].key == key && dead[k].until > tick { view[i] = -101 - (k as i32); break; }
            }
        }
    }
    frozen.len as i32
}
export fn insert_exits(view: i32[:], length: i32, dead: const Departed[:],
                       samples: const Sample[:], tick: u64) -> i32 {
    var n = length;
    for k in dead.len {
        if n == view.len || dead[k].until <= tick { continue; }
        var live = false;
        for j in samples.len {
            if samples[j].key == dead[k].key { live = true; break; }
        }
        if live { continue; }
        let at = if dead[k].position < n { dead[k].position } else { n };
        view[at + 1..n + 1].move_from(view[at..n]);
        view[at] = -101 - (k as i32);
        n++;
    }
    n
}
export fn selected_index(rows: const Record[:], view: const i32[:], key: u64) -> i32 {
    for id, i in view {
        if id >= 0 && rows[id].key == key { return i as i32; }
    }
    -1
}
