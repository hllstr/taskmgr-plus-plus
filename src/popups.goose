// SPDX-License-Identifier: GPL-3.0-only
import navigation;
import commands;

import grid;
// Text remains in its original UTF-16 storage. No references to it survive a frame.
extern fn note_size(index: i32) -> i32;
extern fn note_unit(index: i32, pos: i32) -> u16;
extern fn popup_units(out: u16[:], index: i32, start: i32, units: i32) -> i32;
fn popup_text(target: Surface&, x: i32, y: i32, w: i32, style: i32, index: i32, start: i32, units: i32) {
    var buf: u16[2048] = [0; 2048];
    let n = popup_units(buf, index, start, units);
    write_cells(target, x, y, w, style, buf[..n]);
}
extern fn option_id(index: i32) -> i32;
extern fn option_unchecked(index: i32) -> bool;
struct Popup {
    mode: i32, width: i32, height: i32, x: i32, y: i32,
    count: i32, visible: i32, cursor: i32, first: i32, notes: i32, scroll: i32, entry: i32,
    license: bool, force: bool, retry: bool, admin: bool, incomplete: bool, selected: bool
}
struct PopupView { width: i32, height: i32, lines: i32, first: i32, page: i32, limit: i32, scroll: i32 }
fn title_style(p: Popup) -> i32 {
    if p.mode == D_REDUCE_RESULT { return if p.incomplete { 58 } else { 57 }; }
    if p.mode == D_REDUCE_REVIEW || p.mode == D_TASK_RESULT || (p.mode == D_TASK_REVIEW && p.admin && !p.force) { return 58; }
    if p.mode == D_TASK_REVIEW && (p.force || p.retry) { return 59; }
    if p.mode == D_CONFIRM { 58 } else { 3 }
}
fn option_style(p: Popup, index: i32) -> i32 {
    let selected = index == p.cursor;
    let id = option_id(index);
    if id == A_FORCE || id == A_BULK || id == A_TREE || id == A_TASK_KILL ||
       id == A_GROUP_FORCE || id == A_GROUP_TREE { return if selected { 31 } else { 35 }; }
    if p.mode == D_REDUCE_REVIEW && !selected {
        if id == A_REDUCE_APPLY { return if p.selected { 33 } else { 8 }; }
        if option_unchecked(index) { return 8; }
    }
    if selected { 4 } else { 10 }
}
// Wrap license prose at word boundaries. Preserve every unit of process
// paths and command lines, including a final partial line.
fn note_chunk(i: i32, start: i32, left: i32, width: i32, prose: bool) -> i32 {
    if left <= width { return left; }
    if prose {
        var n = width;
        while n > width / 2 {
            if note_unit(i, start + n - 1) == 32 { return n; }
            n--;
        }
    }
    width
}
export fn draw_popup(p: Popup, pixels: u32[:], hits: Region[:], count: i32&) -> PopupView {
    var surface = Surface { pixels, p.width, hits, 0 };
    let edit: i32 = if p.mode >= D_PALETTE && p.mode <= D_RUN { 1 } else { 0 };
    let target: i32 = if p.mode == D_MENU { 38 } else if p.mode == D_PALETTE { 52 } else if p.license { 84 } else { 78 };
    let w = within(target, 5, p.width - 4);
    let wrap = w - 4;
    var total: i32 = 0;
    var lengths: i32[>..] = [];
    for i in p.notes {
        let n = note_size(i);
        lengths.push(n);
        if !p.license { total += (n + wrap - 1) / wrap; continue; }
        var j: i32 = 0;
        while j < n {
            j += note_chunk(i, j, n - j, wrap, true);
            total++;
        }
    }
    let available = p.height - 6 - within(p.count, 0, 4);
    let notes = within(available, 1, if total > 0 { total } else { 1 });
    let page = if total == 0 { 0 } else { notes };
    let limit = total - page;
    let scroll = within(p.scroll, 0, limit);
    let room = p.height - 6 - page - edit;
    let shown = within(p.visible, 1 - edit, if room > 0 { room } else { 1 });
    let first = if shown == 0 { 0 } else { viewport(p.cursor, p.first, p.visible, shown, true).top };
    let h = 3 + page + edit + shown;
    let x = if p.x < 0 { (p.width - w) / 2 } else { within(p.x, 0, p.width - w) };
    let y = within(if p.y < 0 { (p.height - h) / 2 } else { p.y }, 1, p.height - h);
    let style = title_style(p);
    box(surface, x, y, w, h, 10);
    zone(surface, x, y, w, h, 991);
    box(surface, x, y, w, 1, style);
    popup_text(surface, x + 2, y, w - 6, style, -1, 0, 0);
    draw_txt(surface, x + w - 4, y, 4, style, "  ×");
    zone(surface, x + w - 4, y, 4, 1, 990);
    var line = y + 1;
    if edit != 0 {
        let start = within(p.entry - w + 8, 0, p.entry);
        box(surface, x + 1, line, w - 2, 1, 12);
        draw_txt(surface, x + 2, line, 2, 12, "› ");
        popup_text(surface, x + 4, line, w - 6, 12, -2, start, 0);
        draw_txt(surface, x + 4 + p.entry - start, line, 1, 12, "▏");
        zone(surface, x + 1, line, w - 2, 1, 991);
        line++;
    }
    var skip = scroll;
    var remaining = page;
    for length, index in lengths {
        if remaining == 0 { break; }
        let i = index as i32;
        var start: i32 = 0;
        while start < length && remaining > 0 {
            let step = note_chunk(i, start, length - start, wrap, p.license);
            if skip > 0 { skip--; }
            else {
                popup_text(surface, x + 2, line, wrap, 10, i, start, step);
                remaining--;
                line++;
            }
            start += step;
        }
    }
    if limit != 0 { draw_txt(surface, x + 2, line, wrap, 9, str("PgUp / PgDn    ", scroll + 1, "–", scroll + page, " of ", total)); }
    line++;
    for index in shown {
        let j = first + index;
        if j >= p.visible { break; }
        let tone = option_style(p, j);
        box(surface, x + 1, line, w - 2, 1, tone);
        popup_text(surface, x + 3, line, w - 5, tone, j, 0, 0);
        zone(surface, x + 1, line, w - 2, 1, 30000 + j);
        line++;
    }
    if p.visible > shown { draw_txt(surface, x + w - 14, y, 10, 3, str(" ", p.cursor + 1, " / ", p.visible, " ")); }
    if p.mode == D_SEARCH || p.mode == D_RUN { draw_txt(surface, x + 2, y + h - 1, w - 4, 10, "Enter  Confirm     Esc  Cancel"); }
    count = surface.count;
    PopupView { w, h, shown, first, page, limit, scroll }
}
