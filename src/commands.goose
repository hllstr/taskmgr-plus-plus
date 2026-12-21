// SPDX-License-Identifier: GPL-3.0-only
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
extern fn menu(id: i32, caption: const u8[:]);
extern fn help_line(caption: const u8[:]);

fn page_name(p: i64) -> u8[:] {
    match p { 0 => "Processes", 1 => "Performance", 2 => "App history", 3 => "Startup", 4 => "Users", 5 => "Details", 6 => "Services", 7 => "Network", 8 => "System info", 9 => "Event log", 10 => "Settings", 11 => "Statistics", _ => "About" }
}
fn process_options(marked: bool) {
    menu(A_SWITCH, "Switch to");
    menu(A_CLOSE, "End task                 F9");
    menu(A_FORCE, "Force kill         Shift+F9");
    menu(A_TREE, "End process tree");
    menu(A_RESTART, "Restart application");
    menu(A_SUSPEND, "Suspend");
    menu(A_RESUME, "Resume");
    menu(A_REDUCE_ONE, "Reduce memory for this process");
    if marked { menu(A_REDUCE_MARKED, "Reduce memory for marked"); }
    menu(A_PRIORITY, "Set priority               ›");
    menu(A_AFFINITY, "Set affinity               ›");
    menu(A_FOLDER, "Open file location");
    menu(A_PROPS, "Properties");
    menu(A_DETAILS, "Go to details");
    menu(A_PID, "Copy PID");
    menu(A_PATH, "Copy path");
    menu(A_PIN, "Pin / unpin");
    menu(A_MARK, "Mark / unmark          Space");
    menu(A_BULK, "Bulk kill marked");
}
export fn build_menu(page: i32, palette: bool, selected: bool, header: bool, captured: bool,
                     marked: bool, has_pid: bool, startup: i32, setting: i32) {
    let report = page == 11 || page == 12;
    if palette {
        for i in 13 { menu(20 + (i as i32), page_name(i)); }
        menu(A_RUN, "Run new task");
        menu(A_REDUCE, "Reduce memory for my apps     Ctrl+R");
        menu(4, "Toggle sidebar");
        if !report { menu(5, "Freeze / resume order"); }
        menu(6, "Mini mode");
        if !report { menu(7, "Search"); }
        menu(500, "Next theme              Ctrl+T");
        menu(A_ADMIN, "Open as administrator");
        menu(13, "Keyboard help");
    }
    if selected && (page == 0 || page == 5) {
        if header {
            menu(A_EXPAND, "Expand / collapse group");
            if captured {
                menu(A_GROUP_END, "End task                 F9");
                menu(A_GROUP_FORCE, "Force kill group   Shift+F9");
                menu(A_GROUP_TREE, "End process tree");
                menu(A_GROUP_REDUCE, "Reduce memory for group");
                menu(A_GROUP_MARK, "Mark all processes");
            }
        } else { process_options(marked); }
        if !palette { menu(A_RUN, "Run new task"); }
    } else if page == 6 && selected {
        menu(A_SERVICE_START, "Start service");
        menu(A_SERVICE_STOP, "Stop service");
        menu(A_SERVICE_RESTART, "Restart service");
        if has_pid { menu(A_DETAILS, "Go to details"); }
    } else if page == 9 {
        menu(A_OPENLOG, "Open Event Viewer");
        menu(A_LOG, "Change log");
        menu(A_SEV, "Filter level");
        menu(A_TIME, "Filter time");
        menu(A_NEXT, "Older events");
        menu(A_PREV, "Newer events");
    } else if page == 3 {
        if selected && startup != 0 {
            menu(A_CHANGE_STARTUP, if startup == 1 { "Disable startup item" } else { "Enable startup item" });
        }
        menu(A_STARTUP, "Windows Startup Apps");
        menu(A_SHOWDIR, "Open user Startup folder");
    } else if page == 7 && selected && has_pid { menu(A_DETAILS, "Go to details"); }
    else if page == 10 && selected { menu(500 + setting, "Change / activate"); }
    if page == 11 {
        menu(16, "Toggle memory map         M");
        menu(18, "Inspect Other private     O");
    }
    if page == 12 { menu(19, "Licenses                  L"); }
    if report { menu(15, "Copy summary          Ctrl+C"); }
    menu(A_RELOAD, "Refresh                  F5");
    if !palette {
        if page == 1 { menu(A_REDUCE, "Reduce memory          Ctrl+R"); }
        menu(12, "All commands         Ctrl+K");
    }
}
export fn shortcut_help() {
    help_line("Ctrl+K     Commands          Tab / Shift+Tab  Switch tabs");
    help_line("F3 or /    Search            Esc       Clear filter or return");
    help_line("Ctrl+T     Next theme        Ctrl+B    Toggle sidebar");
    help_line("Ctrl +/-   Zoom              Ctrl+0    Reset zoom");
    help_line("F5         Refresh           F6        Freeze or resume order");
    help_line("F8         Mini mode         F10       Quit");
    help_line("F9         End task          Shift+F9  Force kill");
    help_line("Space      Mark process      Shift+F10 Context menu");
    help_line("Ctrl+N     New task          Ctrl+R    Reduce memory");
    help_line("Enter      Open or expand    Left/Right  Columns");
    help_line("Processes     + New   - Exited   ! Spike   Esc  Release hold");
    help_line("Performance   Left/Right  Switch panels   Up/Down  Scroll");
    help_line("Event log     [ ]  Switch pages    Right-click for filters");
    help_line("Statistics    M  Map   O  Other   Ctrl+C  Copy   About  L Licenses");
    help_line("Private RAM samples update only while Statistics is open.");
    help_line("Session history stays in memory and clears on exit.");
    menu(A_DISMISS, "Close");
}
