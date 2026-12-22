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
struct BufferSpan { base: u64, bytes: u64, owner: u8 }
fn intersects(address: u64, size: u32, span: BufferSpan) -> bool {
    if span.base == 0 || span.bytes == 0 || size == 0 { return false; }
    if span.base > address { span.base - address < size } else { address - span.base < span.bytes }
}
export fn page_flags(address: u64, size: u32, sampler: BufferSpan,
                     edges: const BufferSpan[:], region: Ownership) -> Ownership {
    var flags = region;
    flags.sampler = intersects(address, size, sampler);
    for span in edges {
        if intersects(address, size, span) { flags.edge = true; break; }
    }
    flags
}
// Heap handles are opaque. An address match is only a hint for a committed
// private region. Nothing here can dereference a handle or an address.
export fn region_flags(base: u64, primary: u64, regions: const u64[:], heaps: const u64[:],
                       stack: bool, mapped: bool) -> Ownership {
    var flags = Ownership { false, false, false, false, stack, mapped };
    if base != 0 {
        for address in regions { if address == base { flags.primary = true; break; } }
        for hint in heaps { if hint != primary && hint == base { flags.secondary = true; break; } }
    }
    flags
}
enum HeapClass { Busy, Mixed, Free, Region, Edge, Secondary, Stack, Mapped, Sampler, Unknown }
fn classify_heap(page: const HeapPage&, flags: Ownership, walked: bool) -> HeapClass {
    if flags.sampler { return HeapClass.Sampler; }
    if flags.edge { return HeapClass.Edge; }
    if walked {
        if page.busy != 0 { return if page.idle != 0 { HeapClass.Mixed } else { HeapClass.Busy }; }
        if page.idle != 0 { return HeapClass.Free; }
        if flags.primary { return HeapClass.Region; }
    }
    if flags.secondary { return HeapClass.Secondary; }
    if flags.stack { return HeapClass.Stack; }
    if flags.mapped { return HeapClass.Mapped; }
    HeapClass.Unknown
}
fn heap_slot(kind: HeapClass) -> i32 {
    match kind {
        Busy => 0, Mixed => 1, Free => 2, Region => 3, Edge => 4, Secondary => 5,
        Stack => 6, Mapped => 7, Sampler => 8, Unknown => 9
    }
}
// Called after HeapUnlock. Ignore partial walks and count each page once.
export fn account_other(out: HeapBreakdown&, page: const HeapPage&, flags: Ownership, size: u32) {
    let kind = classify_heap(page, flags, out.walked);
    let primary = match kind {
        Busy, Mixed, Free, Region => true,
        Edge, Secondary, Stack, Mapped, Sampler, Unknown => false
    };
    if primary {
        out.defaultBytes += size;
        if page.overlap || (page.busy as u64) + page.idle > size { out.canSum = false; }
        else {
            out.busy += page.busy;
            out.idle += page.idle;
            for k in page.bySize.len { out.bySize[k] += page.bySize[k]; }
        }
    }
    out.bytes[heap_slot(kind)] += size;
    out.total += size;
}

// Numeric ranges carry no dereferenceable pointers. Whole pages alone are
// attributable. The host queries the region type for unresolved pages.
export fn classify_pages(pages: PageOwner[:], addresses: const u64[:], spans: const BufferSpan[:],
                         page_size: u32, stack_lo: u64, stack_hi: u64, include_shared: bool) {
    assert(addresses.len == pages.len && page_size != 0);
    for address, i in addresses {
        if !include_shared && pages[i].shared { continue; }
        var owner: u8 = 255;
        for buffer in spans {
            if buffer.base != 0 && buffer.bytes >= page_size && address >= buffer.base &&
               address - buffer.base <= buffer.bytes - page_size {
                owner = buffer.owner;
                break;
            }
        }
        if owner == 255 && address >= stack_lo && address < stack_hi { owner = 7; }
        pages[i].index = owner;
    }
}
export fn report_rows(stats: bool, map: bool, other: bool, modules: i32) -> i32 {
    if stats && map { modules + 3 } else if stats && other { 21 } else { 20 }
}
export fn report_offset(total: i32, height: i32, offset: i32, step: i32) -> i32 {
    let visible = if height > 5 { height - 5 } else { 1 };
    let n = (offset as i64) + step;
    if total <= visible || n < 0 { 0 } else if n > total - visible { total - visible } else { n as i32 }
}

// Never publish a partial page scan as a complete working set.
export fn complete_resident(r: ResidentBytes&, pages: u64, size: u32) -> bool {
    var attributed: u64 = 0;
    for bytes in r.bytes {
        if bytes > r.priv - attributed { r.valid = false; return false; }
        attributed += bytes;
    }
    r.valid = size != 0 && pages > 0 && r.total / size == pages && r.total % size == 0 &&
              attributed == r.priv && r.priv <= r.total && r.shareable == r.total - r.priv;
    r.valid
}
