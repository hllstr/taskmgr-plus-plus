// SPDX-License-Identifier: GPL-3.0-only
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
