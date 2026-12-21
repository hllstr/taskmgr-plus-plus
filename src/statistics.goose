// SPDX-License-Identifier: GPL-3.0-only
import std;

// The native working-set reader sends bounded batches. A page has exactly one
// owner and the shared bit always wins, even for a writable executable image.
struct ResidentBytes {
    total: u64, priv: u64, shareable: u64, bytes: u64[9], valid: bool, tail: u8[7]
}
struct ModuleBytes { base: u64, priv: u64, shareable: u64, name: u16[48] }
struct PageOwner { index: u8, shared: bool }
let images: i32 = 6;
export fn count_pages(out: ResidentBytes&, map: ModuleBytes[:], pages: const PageOwner[:], size: u32) {
    for page in pages {
        let i = page.index;
        let category = if i >= out.bytes.len { images } else { i as i32 };
        out.total += size;
        if page.shared {
            out.shareable += size;
            if i < map.len { map[i].shareable += size; }
        } else {
            out.priv += size;
            out.bytes[category] += size;
            if i < map.len { map[i].priv += size; }
        }
    }
}
extern fn module_before(a: const u16[:], b: const u16[:]) -> bool;
export fn order_modules(items: ModuleBytes[:], private_only: bool) -> i32 {
    var n = 0;
    for i in items.len {
        if items[i].priv == 0 && items[i].shareable == 0 { continue; }
        if n != i { items[n] = items[i]; }
        n++;
    }
    sort(items[..n]) { a, b =>
        let x = a.priv + (if private_only { 0 } else { a.shareable });
        let y = b.priv + (if private_only { 0 } else { b.shareable });
        if x != y { x > y } else { module_before(a.name, b.name) }
    };
    n as i32
}
export fn sample_report(tick: u64, last: u64, requested: bool, map: bool, other: bool) -> bool {
    requested || last == 0 || (!map && !other && tick >= last && tick - last >= 950)
}

struct HeapPage {
    addr: u64, busy: u32, idle: u32, last: u32, bySize: u32[3],
    overlap: bool, skip: bool, tail: u8[6]
}
struct HeapBreakdown {
    bytes: u64[10], bySize: u64[3], busy: u64, idle: u64, total: u64, defaultBytes: u64,
    regions: u32, valid: bool, walked: bool, canSum: bool, gap: u8, stamp: u16[8]
}
struct Ownership { sampler: bool, edge: bool, primary: bool, secondary: bool, stack: bool, mapped: bool }
export fn order_heap_pages(pages: HeapPage[:]) {
    sort(pages) { a, b => a.addr < b.addr };
}
// Only called after HeapUnlock. A failed walk cannot supply partial byte
// totals. Unknown and overlapping pages remain visible in the page totals.
export fn account_other(out: HeapBreakdown&, page: const HeapPage&, flags: Ownership, size: u32) {
    var group = 9;
    if flags.sampler { group = 8; }
    else if flags.edge { group = 4; }
    else if out.walked && (flags.primary || page.busy != 0 || page.idle != 0) {
        group = if page.busy != 0 { if page.idle != 0 { 1 } else { 0 } }
                else if page.idle != 0 { 2 } else { 3 };
        out.defaultBytes += size;
        if page.overlap || (page.busy as u64) + page.idle > size { out.canSum = false; }
        else {
            out.busy += page.busy;
            out.idle += page.idle;
            for k in page.bySize.len { out.bySize[k] += page.bySize[k]; }
        }
    } else if flags.secondary { group = 5; }
    else if flags.stack { group = 6; }
    else if flags.mapped { group = 7; }
    out.bytes[group] += size;
    out.total += size;
}
