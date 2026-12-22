// SPDX-License-Identifier: GPL-3.0-only
import pages;
// Each 32-bit cell is an opaque UTF-16 code unit and a style. The native
// adapter moves pixels with ScrollWindowEx or BitBlt before calling reuse_rows.
struct Scroll {
    src: i32, dst: i32, kept: i32, width: i32
}
export fn scroll_plan(delta: i32, width: i32, height: i32, sidebar: i32) -> Scroll {
    let lines = if delta < 0 { -delta } else { delta };
    let kept = height - 6 - lines;
    let cells = width - sidebar - 1;
    if lines == 0 || kept <= 0 || cells < 1 { return Scroll { 0, 0, 0, 0 }; }
    if delta > 0 { Scroll { 4 + lines, 4, kept, cells } }
    else { Scroll { 4, 4 + lines, kept, cells } }
}
export fn reuse_rows(grid: u32[:], stride: i32, sidebar: i32, s: Scroll) {
    let up = s.src > s.dst;
    for k in s.kept {
        let j = if up { k } else { s.kept - 1 - k };
        let a = (s.src + j) * stride + sidebar;
        let b = (s.dst + j) * stride + sidebar;
        grid[b..b + s.width].move_from(grid[a..a + s.width]);
    }
    let gap = if up { s.src - s.dst } else { s.dst - s.src };
    let start = if up { 4 + s.kept } else { 4 };
    for k in gap {
        let b = (start + k) * stride + sidebar;
        let line = grid[b..b + s.width];
        for i in line.len { line[i] = 0; }
    }
}

extern fn invalidate_cells(left: i32, y: i32, right: i32);
export fn dirty_grid(front: const u32[:], back: const u32[:], width: i32, height: i32) {
    for y in height {
        let start = width * y;
        let end = start + width;
        let a = front[start..end];
        let b = back[start..end];
        if a == b { continue; }
        var left = 0;
        while left < a.len && a[left] == b[left] { left++; }
        var right = b.len;
        while right > left && a[right - 1] == b[right - 1] { right--; }
        invalidate_cells(left as i32, y, right as i32);
    }
}
struct Region { x: i32, y: i32, w: i32, h: i32, id: i32 }
export fn hit_test(zones: const Region[:], x: i32, y: i32) -> i32 {
    var i = zones.len;
    while i > 0 {
        i--;
        let r = zones[i];
        if x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h { return r.id; }
    }
    0
}

// Only the current frame is borrowed. Clip before taking a slice and avoid
// computing a pointer for a negative column or for an offscreen row.
export fn clear_cells(grid: u32[:], stride: i32, x: i32, y: i32, w: i32, h: i32, color: u32) {
    clear_cells_impl(grid, stride, x, y, w, h, color);
}
fn clear_cells_impl(grid: u32[:], stride: i32, x: i32, y: i32, w: i32, h: i32, color: u32) {
    if stride <= 0 || w <= 0 || h <= 0 { return; }
    let height = grid.len / stride;
    let top = if y < 0 { 0 } else { y };
    let bottom = if y + h > height { height } else { (y + h) as i64 };
    let left = if x < 0 { 0 } else { x };
    let end = if x + w > stride { stride } else { x + w };
    if end <= left || bottom <= top { return; }
    let cell = (color << 16) | 32;
    for row in (top as i64)..bottom {
        let line = grid[row * stride + left..row * stride + end];
        for i in line.len { line[i] = cell; }
    }
}
export fn text_cells(grid: u32[:], stride: i32, x: i32, y: i32, width: i32, color: u32, text: const u16[:]) {
    text_cells_impl(grid, stride, x, y, width, color, text);
}
fn text_cells_impl(grid: u32[:], stride: i32, x: i32, y: i32, width: i32, color: u32, text: const u16[:]) {
    if stride <= 0 || x >= stride || y < 0 || y >= grid.len / stride || width <= 0 { return; }
    let end = if x + width < stride { x + width } else { stride };
    let row = grid[y * stride..(y + 1) * stride];
    let ink = color << 16;
    var col = x;
    for u in text {
        if col >= end {
            if width > 3 && col > 1 { row[col - 1] = ink | 0x2026; }
            break;
        }
        if col >= 0 {
            let glyph: u32 = if u < 32 || u == 127 { 32 } else { u };
            row[col] = ink | glyph;
        }
        col++;
    }
}
struct PreviousFrame {
    page: i32, width: i32, height: i32, sidebar: i32, top: i32, covered: bool
}
struct PaintPlan { next: PreviousFrame, shift: i32, report: bool, hardware: bool, button: i32 }
var previous_frame: PreviousFrame = PreviousFrame { -1, 0, 0, 0, 0, false };
export fn plan_paint(page: i32, width: i32, height: i32, top: i32, collapsed: bool,
                     mini: bool, popup: bool, wheel: bool, detail: i32, pressed: i32, hot: i32) -> PaintPlan {
    let report = is_report(page);
    let sidebar: i32 = if collapsed || width < 90 { 4 } else { 18 };
    let old = previous_frame;
    let reuse = wheel && !mini && !popup && !old.covered && !report && page_at(page) != Page.Performance &&
                old.page == page && old.width == width && old.height == height && old.sidebar == sidebar;
    let delta = if reuse { top - old.top } else { 0 };
    let button = if !popup && pressed == hot && pressed >= 1 && pressed <= 3 { pressed } else { 0 };
    previous_frame = PreviousFrame { page, width, height, sidebar, top, popup || mini };
    PaintPlan { previous_frame, delta, report && !mini, page_at(page) == Page.Performance && detail >= 0 && !mini, button }
}

// Each render borrows the host's back buffer and hit regions until it returns.
struct Surface { pixels: u32[:], stride: i32, hits: Region[:], count: i32 }
fn zone(s: Surface&, x: i64, y: i64, w: i64, h: i64, id: i64) {
    if s.count >= s.hits.len { return; }
    s.hits[s.count] = Region { x as i32, y as i32, w as i32, h as i32, id as i32 };
    s.count++;
}
fn box(s: Surface&, x: i64, y: i64, w: i64, h: i64, style: i64) {
    clear_cells_impl(s.pixels, s.stride, x as i32, y as i32, w as i32, h as i32, style as u32);
}
fn write_cells(s: Surface&, x: i64, y: i64, w: i64, style: i64, units: const u16[:]) {
    text_cells_impl(s.pixels, s.stride, x as i32, y as i32, w as i32, style as u32, units);
}
fn nul_length(units: const u16[:]) -> i64 {
    for c, i in units { if c == 0 { return i; } }
    units.len
}
fn write_label(s: Surface&, x: i64, y: i64, w: i64, style: i64, units: const u16[:]) {
    write_cells(s, x, y, w, style, units[..nul_length(units)]);
}
extern fn utf16_into(out: u16[:], source: const u8[:]) -> i32;
fn draw_txt(s: Surface&, x: i64, y: i64, w: i64, style: i64, text: const u8[:]) {
    var buf: u16[1024] = [0; 1024];
    let n = utf16_into(buf, text);
    write_cells(s, x, y, w, style, buf[..n]);
}
