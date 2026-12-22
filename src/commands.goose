// SPDX-License-Identifier: GPL-3.0-only
import pages;
import grid;

// A dialog owns its short strings. Long properties refer to a named host
// buffer, never to a pointer captured during a previous call.
enum NoteSource { Inline, Path, Command }
struct Note { units: u16[600], source: NoteSource }
struct MenuItem { id: i32, text: u16[140], muted: bool, pad_bytes: u8[3] }
struct DialogBook {
    title: u16[140], pending: i32, notes: Note[16], lines: i32, count: i32, age: i32,
    offsets: i32[768], sizes: i32[768]
}
fn write_utf8(dst: u16[:], text: const u8[:]) {
    if dst.len == 0 { return; }
    let written = utf16_into(dst[..dst.len - 1], text);
    dst[if written >= 0 && written < dst.len { written } else { 0 }] = 0;
}
fn write_label(dst: u16[:], src: const u16[:]) {
    if dst.len == 0 { return; }
    var n = 0;
    while n < src.len && n + 1 < dst.len && src[n] != 0 { dst[n] = src[n]; n++; }
    if n != 0 && dst[n-1] >= 0xd800 && dst[n-1] <= 0xdbff { n--; }
    dst[n] = 0;
}
export fn start_dialog(book: DialogBook&, title: const u16[:], mode: i32) -> bool {
    book.lines = 0;
    book.count = 0;
    book.age = -1;
    book.pending = 0;
    write_label(book.title, title);
    mode != D_TASK_REVIEW && mode != D_TASK_RESULT
}
fn dialog_title(book: DialogBook&, title: const u8[:]) { write_utf8(book.title, title); }
fn menu(book: DialogBook&, options: MenuItem[:], id: i32, label: const u8[:]) {
    let i = book.count;
    if i < 0 || i >= options.len { return; }
    options[i].id = id;
    options[i].muted = false;
    write_utf8(options[i].text, label);
    book.count++;
}
export fn add_option(book: DialogBook&, options: MenuItem[:], id: i32, label: const u16[:]) -> bool {
    let i = book.count;
    if i < 0 || i >= options.len { return false; }
    options[i].id = id;
    options[i].muted = false;
    write_label(options[i].text, label);
    book.count++;
    true
}
fn help_line(book: DialogBook&, label: const u8[:]) {
    let i = book.lines;
    if i < 0 || i >= book.notes.len { return; }
    book.notes[i].source = NoteSource.Inline;
    write_utf8(book.notes[i].units, label);
    book.lines++;
}
export fn add_note(book: DialogBook&, line: const u16[:], source: i32) { record_note(book, line, source); }
fn record_note(book: DialogBook&, line: const u16[:], source: i32) {
    let i = book.lines;
    if i < 0 || i >= book.notes.len || line.len == 0 || line[0] == 0 { return; }
    book.notes[i].source = match source { 1 => NoteSource.Path, 2 => NoteSource.Command, _ => NoteSource.Inline };
    if book.notes[i].source == NoteSource.Inline { write_label(book.notes[i].units, line); }
    book.lines++;
}
export fn license_lines(book: DialogBook&, text: u16[:]) -> bool {
    var pos = 0;
    book.lines = 0;
    while pos < text.len && text[pos] != 0 {
        let i = book.lines;
        if i >= book.offsets.len { return false; }
        let start = pos;
        while pos < text.len && text[pos] != 0 && text[pos] != 10 { pos++; }
        var end = pos;
        if pos < text.len && text[pos] == 10 {
            text[pos] = 0;
            pos++;
            if end > start && text[end - 1] == 13 { end--; text[end] = 0; }
        }
        book.offsets[i] = start as i32;
        book.sizes[i] = (end - start) as i32;
        book.lines++;
    }
    true
}

// Action IDs are shared with the Windows adapter. Existing IDs are stable.
let D_MENU: i32 = 1;
let D_PALETTE: i32 = 2;
let D_SEARCH: i32 = 3;
let D_RUN: i32 = 4;
let D_CONFIRM: i32 = 5;
let D_PROPERTIES: i32 = 6;
let D_HELP: i32 = 7;
let D_REDUCE_REVIEW: i32 = 8;
let D_REDUCE_RUNNING: i32 = 9;
let D_REDUCE_RESULT: i32 = 10;
let D_TASK_REVIEW: i32 = 11;
let D_TASK_RESULT: i32 = 12;

let A_SWITCH: i32 = 200;
let A_CLOSE: i32 = 201;
let A_FORCE: i32 = 202;
let A_TREE: i32 = 203;
let A_RESTART: i32 = 204;
let A_SUSPEND: i32 = 205;
let A_RESUME: i32 = 206;
let A_PRIORITY: i32 = 207;
let A_AFFINITY: i32 = 208;
let A_FOLDER: i32 = 209;
let A_PROPS: i32 = 210;
let A_DETAILS: i32 = 211;
let A_PID: i32 = 212;
let A_PATH: i32 = 213;
let A_PIN: i32 = 214;
let A_MARK: i32 = 215;
let A_BULK: i32 = 216;
let A_RUN: i32 = 217;
let A_ADMIN: i32 = 218;
let A_SELECT: i32 = 219;
let A_NAMES: i32 = 220;
let A_SYS: i32 = 221;
let A_SERVICE_START: i32 = 222;
let A_SERVICE_STOP: i32 = 223;
let A_SERVICE_RESTART: i32 = 224;
let A_PREV: i32 = 225;
let A_NEXT: i32 = 226;
let A_LOG: i32 = 227;
let A_SEV: i32 = 228;
let A_TIME: i32 = 229;
let A_OPENLOG: i32 = 230;
let A_STARTUP: i32 = 231;
let A_SHOWDIR: i32 = 232;
let A_RELOAD: i32 = 233;
let A_DISMISS: i32 = 234;
let A_CMDLINE: i32 = 235;
let A_EXPAND: i32 = 236;
let A_HELP: i32 = 237;
let A_SHOWTHEMES: i32 = 238;
let A_CHANGE_STARTUP: i32 = 239;
let A_REDUCE: i32 = 240;
let A_REDUCE_ONE: i32 = 241;
let A_REDUCE_MARKED: i32 = 242;
let A_REDUCE_APPLY: i32 = 243;
let A_REDUCE_TOGGLE: i32 = 244;
let A_LICENSE_TASKMGR: i32 = 245;
let A_LICENSE_GOOSE: i32 = 246;
let A_LICENSE_LLVM: i32 = 247;
let A_LICENSE_MINGW: i32 = 248;
let A_GROUP_END: i32 = 249;
let A_GROUP_FORCE: i32 = 250;
let A_GROUP_TREE: i32 = 251;
let A_GROUP_REDUCE: i32 = 252;
let A_GROUP_MARK: i32 = 253;
let A_MARKED_END: i32 = 254;
let A_TASK_WAIT: i32 = 255;
let A_TASK_END: i32 = 256;
let A_TASK_KILL: i32 = 257;
let A_TASK_ADMIN: i32 = 258;

fn process_options(book: DialogBook&, options: MenuItem[:], marked: bool) {
    menu(book, options, A_SWITCH, "Switch to");
    menu(book, options, A_CLOSE, "End task                 F9");
    menu(book, options, A_FORCE, "Force kill         Shift+F9");
    menu(book, options, A_TREE, "End process tree");
    menu(book, options, A_RESTART, "Restart application");
    menu(book, options, A_SUSPEND, "Suspend");
    menu(book, options, A_RESUME, "Resume");
    menu(book, options, A_REDUCE_ONE, "Reduce memory for this process");
    if marked { menu(book, options, A_REDUCE_MARKED, "Reduce memory for marked"); }
    menu(book, options, A_PRIORITY, "Set priority               ›");
    menu(book, options, A_AFFINITY, "Set affinity               ›");
    menu(book, options, A_FOLDER, "Open file location");
    menu(book, options, A_PROPS, "Properties");
    menu(book, options, A_DETAILS, "Go to details");
    menu(book, options, A_PID, "Copy PID");
    menu(book, options, A_PATH, "Copy path");
    menu(book, options, A_PIN, "Pin / unpin");
    menu(book, options, A_MARK, "Mark / unmark          Space");
    menu(book, options, A_BULK, "Bulk kill marked");
}
export fn build_menu(book: DialogBook&, options: MenuItem[:], page: i32, palette: bool, selected: bool, header: bool, captured: bool,
                     marked: bool, has_pid: bool, startup: i32, setting: i32) {
    let report = is_report(page);
    if palette {
        for i in 13 { menu(book, options, 20 + (i as i32), page_name(i)); }
        menu(book, options, A_RUN, "Run new task");
        menu(book, options, A_REDUCE, "Reduce memory for my apps     Ctrl+R");
        menu(book, options, 4, "Toggle sidebar");
        if !report { menu(book, options, 5, "Freeze / resume order"); }
        menu(book, options, 6, "Mini mode");
        if !report { menu(book, options, 7, "Search"); }
        menu(book, options, 500, "Next theme              Ctrl+T");
        menu(book, options, A_ADMIN, "Open as administrator");
        menu(book, options, 13, "Keyboard help");
    }
    if selected && (process_table(page)) {
        if header {
            menu(book, options, A_EXPAND, "Expand / collapse group");
            if captured {
                menu(book, options, A_GROUP_END, "End task                 F9");
                menu(book, options, A_GROUP_FORCE, "Force kill group   Shift+F9");
                menu(book, options, A_GROUP_TREE, "End process tree");
                menu(book, options, A_GROUP_REDUCE, "Reduce memory for group");
                menu(book, options, A_GROUP_MARK, "Mark all processes");
            }
        } else { process_options(book, options, marked); }
        if !palette { menu(book, options, A_RUN, "Run new task"); }
    } else if page_at(page) == Page.Services && selected {
        menu(book, options, A_SERVICE_START, "Start service");
        menu(book, options, A_SERVICE_STOP, "Stop service");
        menu(book, options, A_SERVICE_RESTART, "Restart service");
        if has_pid { menu(book, options, A_DETAILS, "Go to details"); }
    } else if page_at(page) == Page.Events {
        menu(book, options, A_OPENLOG, "Open Event Viewer");
        menu(book, options, A_LOG, "Change log");
        menu(book, options, A_SEV, "Filter level");
        menu(book, options, A_TIME, "Filter time");
        menu(book, options, A_NEXT, "Older events");
        menu(book, options, A_PREV, "Newer events");
    } else if page_at(page) == Page.Startup {
        if selected && startup != 0 {
            menu(book, options, A_CHANGE_STARTUP, if startup == 1 { "Disable startup item" } else { "Enable startup item" });
        }
        menu(book, options, A_STARTUP, "Windows Startup Apps");
        menu(book, options, A_SHOWDIR, "Open user Startup folder");
    } else if page_at(page) == Page.Network && selected && has_pid { menu(book, options, A_DETAILS, "Go to details"); }
    else if page_at(page) == Page.Settings && selected { menu(book, options, 500 + setting, "Change / activate"); }
    if page_at(page) == Page.Statistics {
        menu(book, options, 16, "Toggle memory map         M");
        menu(book, options, 18, "Inspect Other private     O");
    }
    if page_at(page) == Page.About { menu(book, options, 19, "Licenses                  L"); }
    if report { menu(book, options, 15, "Copy summary          Ctrl+C"); }
    menu(book, options, A_RELOAD, "Refresh                  F5");
    if !palette {
        if page_at(page) == Page.Performance { menu(book, options, A_REDUCE, "Reduce memory          Ctrl+R"); }
        menu(book, options, 12, "All commands         Ctrl+K");
    }
}
export fn shortcut_help(book: DialogBook&, options: MenuItem[:]) {
    help_line(book, "Ctrl+K     Commands          Tab / Shift+Tab  Switch tabs");
    help_line(book, "F3 or /    Search            Esc       Clear filter or return");
    help_line(book, "Ctrl+T     Next theme        Ctrl+B    Toggle sidebar");
    help_line(book, "Ctrl +/-   Zoom              Ctrl+0    Reset zoom");
    help_line(book, "F5         Refresh           F6        Freeze or resume order");
    help_line(book, "F8         Mini mode         F10       Quit");
    help_line(book, "F9         End task          Shift+F9  Force kill");
    help_line(book, "Space      Mark process      Shift+F10 Context menu");
    help_line(book, "Ctrl+N     New task          Ctrl+R    Reduce memory");
    help_line(book, "Enter      Open or expand    Left/Right  Columns");
    help_line(book, "Processes     + New   - Exited   ! Spike   Esc  Release hold");
    help_line(book, "Performance   Left/Right  Switch panels   Up/Down  Scroll");
    help_line(book, "Event log     [ ]  Switch pages    Right-click for filters");
    help_line(book, "Statistics    M  Map   O  Other   Ctrl+C  Copy   About  L Licenses");
    help_line(book, "Private RAM samples update only while Statistics is open.");
    help_line(book, "Session history stays in memory and clears on exit.");
    menu(book, options, A_DISMISS, "Close");
}

// IDs accepted by a confirmation belong to this instance only.
export fn confirm_dialog(book: DialogBook&, options: MenuItem[:], cmd: i32, prompt: const u16[:]) {
    record_note(book, prompt, 0);
    menu(book, options, A_DISMISS, "Cancel   [Esc]");
    if cmd > 0 && cmd < 800 && book.count < options.len {
        book.pending = cmd;
        menu(book, options, 800 + cmd, "Confirm");
    }
}
export fn license_menu(book: DialogBook&, options: MenuItem[:], credit: const u16[:]) {
    record_note(book, credit, 0);
    help_line(book, "Redistribution under GPL v3 only.");
    help_line(book, "No warranty.");
    menu(book, options, A_LICENSE_TASKMGR, "Taskmgr++   /   GPL v3 only");
    menu(book, options, A_LICENSE_GOOSE, "Goose       /   Apache 2.0");
    menu(book, options, A_LICENSE_LLVM, "LLVM        /   License & terms");
    menu(book, options, A_LICENSE_MINGW, "MinGW-w64   /   Runtime notices");
    menu(book, options, A_DISMISS, "Close");
}
