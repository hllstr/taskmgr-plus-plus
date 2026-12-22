// SPDX-License-Identifier: GPL-3.0-only
import pages;
import navigation;
import commands;
import details;
import monitor;
import model;

let BG: i64 = 0;
let SIDE: i64 = 1;
let PANEL: i64 = 2;
let TEXT: i64 = 3;
let MUTED: i64 = 4;
let BRIGHT: i64 = 5;
let SELECTED: i64 = 6;
let ONTOP: i64 = 7;
let HOVER: i64 = 8;
let ACCENT: i64 = 9;
let SUBTLE: i64 = 10;
let GOOD: i64 = 11;
let WARN: i64 = 12;
let CRIT: i64 = 13;
let LOW: i64 = 14;
let MID: i64 = 15;
let HIGH: i64 = 16;
fn blend(a: u32, b: u32, percent: i64) -> u32 {
    var result: u32 = 0;
    for i in 3 {
        let bit = i * 8;
        let x = ((a >> bit) & 255) as i64;
        let y = ((b >> bit) & 255) as i64;
        result |= (((x * percent + y * (100 - percent)) / 100) as u32) << bit;
    }
    result
}
fn put_style(ink: u32[:], paper: u32[:], slot: i64, fg: u32, bg: u32) {
    ink[slot] = fg;
    paper[slot] = bg;
}
// Themes are file names relative to the themes directory.
export fn usable_theme(name: const u16[:]) -> bool {
    if name.len == 0 { return false; }
    for c in name {
        if c == 92 || c == 47 || c == 58 || c == 42 || c == 63 { return false; }
    }
    true
}

// FindFirstFile can match short names. Require a non-empty stem that
// fits the preference buffer, including the terminating zero.
export fn theme_stem(file: const u16[:], capacity: i32) -> i32 {
    var end: i64 = 0;
    for c, i in file { if c == 46 { end = i; } }
    if end == 0 || end >= capacity { return 0; }
    end as i32
}
struct ThemeSource { preset: i32, reset: bool }
export fn theme_source(index: i32, exists: bool) -> ThemeSource {
    if index >= 0 { return ThemeSource { index, false }; }
    // Custom palettes inherit missing fields from the second built-in.
    if exists { ThemeSource { 1, false } } else { ThemeSource { 0, true } }
}

// The preset format is RRGGBB. GDI expects 00BBGGRR. Missing optional
// colors keep their sentinel until build_palette resolves the defaults.
fn theme_rgb(input: const u16[:], fallback: u32) -> u32 {
    if input.len != 6 { return fallback; }
    var color: u32 = 0;
    for c in input {
        let digit = if c >= 48 && c <= 57 { c - 48 }
                    else if c >= 65 && c <= 70 { c - 55 }
                    else if c >= 97 && c <= 102 { c - 87 }
                    else { return fallback; };
        color = (color << 4) | digit;
    }
    color
}
export fn theme_color(input: const u16[:], fallback: u32) -> u32 {
    let rgb = theme_rgb(input, fallback);
    if rgb == 0xffffffff { return rgb; }
    ((rgb & 255) << 16) | (rgb & 0xff00) | ((rgb >> 16) & 255)
}

export fn build_palette(c: u32[:], ink: u32[:], paper: u32[:]) -> bool {
    let classic = c[GOOD] == 0xffffffff;
    let thermal = !classic && c[WARN] != 0xffffffff && c[CRIT] != 0xffffffff;
    let defaults = [BRIGHT, MUTED, BRIGHT, BRIGHT, BRIGHT, SIDE, PANEL, HOVER];
    for fallback, i in defaults {
        if c[ACCENT + i] == 0xffffffff { c[ACCENT + i] = c[fallback]; }
    }
    for index in ink.len { put_style(ink, paper, index, c[TEXT], c[BG]); }
    put_style(ink, paper, 1, c[MUTED], c[BG]);
    put_style(ink, paper, 2, c[MUTED], c[SIDE]);
    put_style(ink, paper, 3, c[BRIGHT], c[SIDE]);
    put_style(ink, paper, 4, c[ONTOP], c[SELECTED]);
    for i in 3 { put_style(ink, paper, 5 + i, if classic { c[TEXT] } else { c[GOOD + i] }, c[LOW + i]); }
    put_style(ink, paper, 8, c[MUTED], c[PANEL]);
    put_style(ink, paper, 9, c[BRIGHT], c[PANEL]);
    put_style(ink, paper, 10, c[TEXT], c[PANEL]);
    put_style(ink, paper, 11, c[SUBTLE], c[BG]);
    put_style(ink, paper, 12, c[BRIGHT], c[HOVER]);
    put_style(ink, paper, 13, c[ACCENT], c[PANEL]);
    put_style(ink, paper, 14, c[ONTOP], c[SELECTED]);
    put_style(ink, paper, 15, c[BRIGHT], if classic { c[SELECTED] } else { c[ACCENT] });
    put_style(ink, paper, 16, 0xffffff, 0x362aa2);
    put_style(ink, paper, 17, c[ACCENT], c[SIDE]);
    put_style(ink, paper, 18, c[ACCENT], c[SELECTED]);
    put_style(ink, paper, 19, blend(c[MUTED], c[PANEL], 46), c[PANEL]);
    put_style(ink, paper, 20, c[MUTED], c[HOVER]);
    put_style(ink, paper, 21, c[SUBTLE], c[PANEL]);
    put_style(ink, paper, 22, c[ACCENT], c[BG]);
    put_style(ink, paper, 23, c[TEXT], c[PANEL]);
    // In each set of four, index zero means neutral or unknown.
    for i in 4 {
        let v = if i != 0 { c[GOOD + i - 1] } else { c[BRIGHT] };
        put_style(ink, paper, 24 + i, if i != 0 { v } else { c[MUTED] }, c[BG]);
        put_style(ink, paper, 28 + i, if classic { c[ONTOP] } else { v }, c[SELECTED]);
        put_style(ink, paper, 32 + i, v, c[PANEL]);
        put_style(ink, paper, 36 + i, v, c[HOVER]);
        put_style(ink, paper, 40 + i, if classic { v } else { blend(v, c[PANEL], 66) }, c[PANEL]);
        put_style(ink, paper, 44 + i, if classic { v } else { blend(v, c[HOVER], 71) }, c[HOVER]);
        put_style(ink, paper, 48 + i, v, c[HOVER]);
        put_style(ink, paper, 52 + i, c[TEXT], blend(c[HOVER], c[BG], 32 * i));
        put_style(ink, paper, 56 + i, v, c[SIDE]);
    }
    // Classic retains its neutral accents, with signs for state changes.
    for i in 3 {
        put_style(ink, paper, 60 + i, if classic { c[BRIGHT] } else { c[GOOD + i] }, c[BG]);
    }
    thermal
}

fn equals_ascii(s: const u16[:], literal: const u8[:]) -> bool {
    if s.len != literal.len { return false; }
    for b, i in literal { if s[i] != b { return false; } }
    true
}
export fn status_level(p: i32, col: i32, s: const u16[:]) -> i32 {
    status_level_impl(p, col, s)
}
fn status_level_impl(p: i32, col: i32, s: const u16[:]) -> i32 {
    if s.len == 0 { return -1; }
    if equals_ascii(s, "N/A") || (s.len == 1 && s[0] == 0x2026) { return 0; }
    if p == 4 && col == 2 { return if equals_ascii(s, "Active") { 1 } else { 0 }; }
    if p == 7 && col == 5 { return if equals_ascii(s, "Established") { 1 } else { 0 }; }
    if col != 1 { return -1; }
    match p {
        0 => if equals_ascii(s, "Not responding") { 3 } else { 0 },
        3 => if equals_ascii(s, "Enabled") { 1 } else { 0 },
        6 => if equals_ascii(s, "Running") { 1 }
             else if equals_ascii(s, "Stopped") || equals_ascii(s, "Unknown") { 0 } else { 2 },
        9 => if equals_ascii(s, "Warning") { 2 }
             else if equals_ascii(s, "Critical") || equals_ascii(s, "Error") { 3 } else { 0 },
        10 => if equals_ascii(s, "On") || equals_ascii(s, "ETW active") { 1 } else { -1 },
        _ => -1
    }
}
export fn cell_tint(style: i32, level: i32, flash: bool) -> i32 {
    if level < 0 { return style; }
    if style == 4 { return 28 + level; }
    if style == 12 { return 48 + level; }
    if style != 0 { return style; }
    if flash { 59 + level } else if level != 0 { 24 + level } else { 11 }
}
export fn row_prefix(marked: bool, child: i32, expanded: bool, flash: i32) -> Words {
    if marked { return literal_text("▪ "); }
    if flash > 0 {
        if child < 0 { return literal_text(if flash == 1 { "+› " } else { "!› " }); }
        return literal_text(if flash == 1 { "+ " } else { "! " });
    }
    if child < 0 { return literal_text(if expanded { "⌄ " } else { "› " }); }
    literal_text(if child != 0 { "   └ " } else { "  " })
}

struct Decorated { label: Words, style: i32 }
fn process_prefix(row: const Record&, marked: const u64[:], opened: const u64[:],
                         query: bool, pulses: bool, style: i32) -> Decorated {
    let selected = find_key(marked, row.key) >= 0;
    let expanded = row.child < 0 && (query || find_key(opened, row.key) >= 0);
    let flash: i32 = if pulses && !selected { row.flash } else { 0 };
    let ink = if flash != 0 { cell_tint(style, flash, true) } else { style };
    let prefix = row_prefix(selected, row.child, expanded, flash);
    Decorated { if row.pin { suffix(prefix, "* ") } else { prefix }, ink }
}
export fn special_row(view: i32, column: i32, page: i32, style: i32, tick: u64,
                      dead: const Departed[:], counts: const i32[:], folds: i32, query: bool) -> Decorated {
    special_row_impl(view, column, page, style, tick, dead, counts, folds, query)
}
fn special_row_impl(view: i32, column: i32, page: i32, style: i32, tick: u64,
                      dead: const Departed[:], counts: const i32[:], folds: i32, query: bool) -> Decorated {
    let blank = Decorated { Words { [0; 144] }, style };
    if view <= -100 {
        let i = -101 - view;
        let valid = i >= 0 && i < dead.len;
        if column == 0 {
            if !valid || dead[i].until <= tick { return Decorated { literal_text("  Exited"), style }; }
            var name = literal_text("- ");
            name.units[2..98].move_from(dead[i].name[..]);
            return Decorated { name, 62 };
        }
        if column == 1 && valid {
            return Decorated { if page_at(page) == Page.Processes { literal_text("Exited") } else { digits(dead[i].pid) }, 62 };
        }
        return blank;
    }
    let g = -1 - view;
    if g < 0 || g >= counts.len || g >= 3 { return blank; }
    let folded = (folds & (1 << g)) != 0 && !query;
    let title = match g { 0 => "Apps", 1 => "Background processes", _ => "Windows processes" };
    let prefix = if folded { "› " } else { "⌄ " };
    Decorated { literal_text(str(prefix, title, " (", counts[g], ")")), style }
}

struct FacePlan { preference: i32, resolved: i32 }
export fn choose_face(installed: const u8[:], preference: i32, current: i32, cycle: bool) -> FacePlan {
    var selected = preference;
    if cycle {
        let start = if preference > 0 { preference } else { current };
        selected = 0;
        for i in installed.len {
            if i > 0 && i > start && installed[i] != 0 { selected = i as i32; break; }
        }
    }
    if selected > 0 && selected < installed.len && installed[selected] != 0 {
        return FacePlan { selected, selected };
    }
    for i in installed.len {
        if i > 0 && installed[i] != 0 { return FacePlan { 0, i as i32 }; }
    }
    FacePlan { 0, 0 }
}
struct TypeMetrics { width: i32, height: i32 }
export fn type_metrics(width: i32, height: i32, padding: i32, minimum: i32) -> TypeMetrics {
    TypeMetrics { if width < 6 { 6 } else { width },
                  if height + padding > minimum { height + padding } else { minimum } }
}
export fn next_preset(current: i32, count: i32) -> i32 {
    if current >= 0 && current < count - 1 { current + 1 } else { -1 }
}
// Windows supplies case-insensitive comparisons of UTF-16 file names.
export fn theme_candidate(current: i32, builtin: bool, relative: i32, have_best: bool, best: i32) -> bool {
    !builtin && (current >= 0 || relative > 0) && (!have_best || best < 0)
}
