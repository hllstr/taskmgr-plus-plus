// SPDX-License-Identifier: GPL-3.0-only
import pages;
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
    let descending = if col == prev { !desc } else { col > 0 && page_at(page) != Page.Events };
    SortChoice { descending, page_at(page) == Page.Processes && ((prev == 0) != (col == 0)) }
}
struct Preferences {
    style: i32, seconds: i32, font: i32, heat: bool, freeze: bool, highlights: bool, adaptive: bool
}
fn normalized(p: Preferences) -> Preferences {
    var next = p;
    next.font = within(p.font, 12, 22);
    next.style = within(p.style, 0, 2);
    next.seconds = within(p.seconds, 10, 600);
    next
}
export fn zoom(size: i32, step: i32) -> i32 {
    if step == 0 { 14 } else { within(size + step, 12, 22) }
}

enum SettingEffect {
    None, Theme, Release, Pulses, Font, Resize, Save, Reset, Folder, StartTrace, StopTrace
}
struct SettingChange { state: Preferences, effect: SettingEffect }
// The setting and its effect change together. The host only applies the
// resulting preferences and executes the requested native operation.
export fn change_setting(p: Preferences, id: i32, tracing: bool) -> SettingChange {
    var next = normalized(p);
    let effect = match id {
        0 => SettingEffect.Theme,
        1 => { next.style = (next.style + 1) % 3; SettingEffect.None },
        2 => {
            next.seconds = match p.seconds { 30 => 60, 60 => 120, 120 => 300, 300 => 600, _ => 30 };
            SettingEffect.None
        },
        3 => { next.font = if next.font >= 22 { 12 } else { next.font + 1 }; SettingEffect.Resize },
        4 => { next.heat = !p.heat; SettingEffect.None },
        5 => SettingEffect.Save,
        6 => { next = Preferences { 0, 60, 14, true, true, true, true }; SettingEffect.Reset },
        7 => SettingEffect.Folder,
        8 => if tracing { SettingEffect.StopTrace } else { SettingEffect.StartTrace },
        9 => SettingEffect.Font,
        10 => { next.freeze = !p.freeze; SettingEffect.Release },
        11 => { next.highlights = !p.highlights; SettingEffect.Pulses },
        12 => { next.adaptive = !p.adaptive; SettingEffect.None },
        _ => SettingEffect.None
    };
    SettingChange { next, effect }
}

// Preserve the profile key names and Windows integer parsing behavior.
extern fn profile_number(section: const u8[:], key: const u8[:], fallback: i32) -> i32;
extern fn save_number(path: const u16[:], section: const u8[:], key: const u8[:], value: i32) -> bool;
export fn load_settings() -> Preferences {
    let raw = Preferences {
        profile_number("Graphs", "Style", 0), profile_number("Graphs", "Seconds", 60),
        profile_number("Appearance", "Font", 14), profile_number("Appearance", "Heatmap", 1) != 0,
        profile_number("Monitoring", "AutoFreeze", 1) != 0, profile_number("Monitoring", "Highlights", 1) != 0,
        profile_number("Monitoring", "Adaptive", 1) != 0
    };
    normalized(raw)
}
fn flag_number(on: bool) -> i32 { if on { 1 } else { 0 } }
export fn save_settings(path: const u16[:], p: Preferences) -> bool {
    save_number(path, "Appearance", "Font", p.font) &&
    save_number(path, "Appearance", "Heatmap", flag_number(p.heat)) &&
    save_number(path, "Graphs", "Style", p.style) &&
    save_number(path, "Graphs", "Seconds", p.seconds) &&
    save_number(path, "Monitoring", "AutoFreeze", flag_number(p.freeze)) &&
    save_number(path, "Monitoring", "Highlights", flag_number(p.highlights)) &&
    save_number(path, "Monitoring", "Adaptive", flag_number(p.adaptive))
}
