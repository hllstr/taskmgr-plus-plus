// SPDX-License-Identifier: GPL-3.0-only
// Decode Win32 virtual key codes into typed application requests. The host
// executes the request after Goose returns (a window message can re-enter it).
let backspace_key: i32 = 8;
let tab_key: i32 = 9;
let enter_key: i32 = 13;
let escape_key: i32 = 27;
let space_key: i32 = 32;
let prior_key: i32 = 33;
let next_key: i32 = 34;
let end_key: i32 = 35;
let home_key: i32 = 36;
let left_key: i32 = 37;
let up_key: i32 = 38;
let right_key: i32 = 39;
let down_key: i32 = 40;
let delete_key: i32 = 46;
let menu_key: i32 = 93;
let f1_key: i32 = 112;
let f3_key: i32 = 114;
let f5_key: i32 = 116;
let f6_key: i32 = 117;
let f8_key: i32 = 119;
let f9_key: i32 = 120;
let f10_key: i32 = 121;

struct Navigation {
    page: i32, pages: i32, height: i32, cursor: i32, count: i32, panel: i32,
    detail: bool, mini: bool, waiting: bool, other: bool, map: bool,
    holding: bool, searching: bool
}
enum Intent {
    Ignore, Mini, Quit, ChangeTheme, Zoom { delta: i32 }, StopWaiting, Other, Map, SortMap,
    CopyReport, Release, ClearSearch, CloseDetail, Help, Page { index: i32 },
    Hit { id: i32 }, Menu, Reduce, Run, Sidebar, ReportScroll { delta: i32 },
    Open, LogStep { forward: bool }, HardwareScroll { delta: i32 },
    Panel { index: i32, reset: bool }, Select { index: i32 }, EndTask, Mark, Remember
}
fn within(value: i32, low: i32, high: i32) -> i32 {
    if value < low { low } else if value > high { high } else { value }
}
fn movement(k: i32, stride: i32, extent: i32) -> i32 {
    if k == prior_key { -stride } else if k == next_key { stride }
    else if k == home_key { -extent } else if k == end_key { extent }
    else if k == up_key { -1 } else if k == down_key { 1 } else { 0 }
}
export fn interacting_key(k: i32, shift: bool) -> bool {
    movement(k, 1, 1) != 0 || k == menu_key || k == space_key ||
    k == enter_key || (k == f10_key && shift)
}
export fn repeatable(k: i32) -> bool {
    k == up_key || k == down_key || k == left_key || k == right_key ||
    k == backspace_key || k == prior_key || k == next_key
}
export fn key_intent(k: i32, ctrl: bool, shift: bool, n: Navigation) -> Intent {
    if k == f8_key || (k == escape_key && n.mini) { return Intent.Mini; }
    if k == f10_key && !shift { return Intent.Quit; }
    if n.mini { return Intent.Ignore; }
    if ctrl {
        if k == 'T' { return Intent.ChangeTheme; }
        if k == 187 || k == 107 { return Intent.Zoom { 1 }; }
        if k == 189 || k == 109 { return Intent.Zoom { -1 }; }
        if k == '0' || k == 96 { return Intent.Zoom { 0 }; }
    }
    if k == escape_key {
        if n.waiting { return Intent.StopWaiting; }
        if n.page == 11 && n.other { return Intent.Other; }
        if n.page == 11 && n.map { return Intent.Map; }
        if n.holding { return Intent.Release; }
        if n.searching { return Intent.ClearSearch; }
        if n.page == 1 && n.detail { return Intent.CloseDetail; }
        return Intent.Ignore;
    }
    if k == f1_key { return Intent.Help; }
    if k == tab_key {
        let step: i32 = if shift { n.pages - 1 } else { 1 };
        return Intent.Page { (n.page + step) % n.pages };
    }
    if k == f3_key || k == 191 { return Intent.Hit { 7 }; }
    if k == f5_key { return Intent.Hit { 14 }; }
    if k == f6_key { return Intent.Hit { 5 }; }
    if k == f10_key || k == menu_key { return Intent.Menu; }
    if ctrl {
        if !shift && k == 'R' { return Intent.Reduce; }
        if k == 'K' { return Intent.Hit { 12 }; }
        if k == 'N' { return Intent.Run; }
        if k == 'B' { return Intent.Sidebar; }
    }
    if n.page == 11 || n.page == 12 {
        if !ctrl && k == 'L' && n.page == 12 { return Intent.Hit { 19 }; }
        if !ctrl && k == 'O' { return Intent.Other; }
        if !ctrl && k == 'M' { return Intent.Map; }
        if !ctrl && k == 'S' { return Intent.SortMap; }
        if ctrl && k == 'C' { return Intent.CopyReport; }
        if k == enter_key { return Intent.Page { if n.page == 12 { 11 } else { 12 } }; }
        let delta = movement(k, n.height, n.count);
        if delta != 0 { return Intent.ReportScroll { delta }; }
        return Intent.Ignore;
    }
    if k == enter_key { return Intent.Open; }
    if n.page == 9 && (k == 219 || k == 221) { return Intent.LogStep { k == 221 }; }
    let horizontal = k == left_key || k == right_key;
    let delta = movement(k, n.height, n.count);
    if n.page == 1 {
        if n.detail && movement(k, 1, 1) != 0 { return Intent.HardwareScroll { delta }; }
        let step: i32 = if k == left_key { -1 } else if k == right_key { 1 }
                        else if k == up_key { -2 } else if k == down_key { 2 } else { 0 };
        return Intent.Panel { (n.panel + step + 8) % 8, n.detail && horizontal };
    }
    if horizontal { return Intent.Hit { if k == left_key { 8 } else { 9 } }; }
    if k == home_key { return Intent.Select { 0 }; }
    if k == end_key { return Intent.Select { n.count - 1 }; }
    if delta != 0 { return Intent.Select { n.cursor + delta }; }
    if n.page == 0 || n.page == 5 {
        if k == f9_key || k == delete_key { return Intent.EndTask; }
        if k == space_key { return Intent.Mark; }
        return Intent.Remember;
    }
    Intent.Select { n.cursor }
}
struct Viewport { cursor: i32, top: i32 }
export fn viewport(cursor: i32, top: i32, count: i32, height: i32, reveal: bool) -> Viewport {
    let c = within(cursor, 0, if count > 0 { count - 1 } else { 0 });
    var offset = within(top, 0, if count > height { count - height } else { 0 });
    if reveal && offset > c { offset = c; }
    if reveal && c >= offset + height { offset = c - height + 1; }
    Viewport { c, offset }
}
struct SortChoice { descending: bool, regroup: bool }
export fn sort_choice(page: i32, prev: i32, desc: bool, col: i32) -> SortChoice {
    let descending = if col == prev { !desc } else { col > 0 && page != 9 };
    SortChoice { descending, page == 0 && ((prev == 0) != (col == 0)) }
}
struct Preferences {
    style: i32, seconds: i32, font: i32, heat: bool, freeze: bool, highlights: bool, adaptive: bool
}
export fn preferences(p: Preferences, option: i32) -> Preferences {
    var next = p;
    next.font = within(p.font, 12, 22);
    next.style = within(p.style, 0, 2);
    next.seconds = within(p.seconds, 10, 600);
    if option == 1 { next.style = (next.style + 1) % 3; }
    if option == 2 {
        next.seconds = match p.seconds { 30 => 60, 60 => 120, 120 => 300, 300 => 600, _ => 30 };
    }
    if option == 3 { next.font = if next.font >= 22 { 12 } else { next.font + 1 }; }
    if option == 4 { next.heat = !p.heat; }
    if option == 6 { return Preferences { 0, 60, 14, true, true, true, true }; }
    if option == 10 { next.freeze = !p.freeze; }
    if option == 11 { next.highlights = !p.highlights; }
    if option == 12 { next.adaptive = !p.adaptive; }
    next
}
export fn zoom(size: i32, step: i32) -> i32 {
    if step == 0 { 14 } else { within(size + step, 12, 22) }
}
