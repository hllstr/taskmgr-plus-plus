// SPDX-License-Identifier: GPL-3.0-only
import pages;
import commands;
import actions;
import details;
import reports;
import monitor;

enum Operation {
    Ignore, Notice { id: i32 }, Hit { id: i32 }, Setting { index: i32 }, ConfirmAdmin, Admin,
    Startup, StartupReview, StartSettings, StartupFolder, EventViewer, Events { id: i32 },
    ServiceReview { command: i32 }, Service { command: i32 }, RestartReview, Restart,
    Reduce { scope: i32 }, Run, End { command: i32 }, Jump { pid: u32 }, Expand, NeedSelection,
    CopyPid, CopyPath, CopyCommand, Mark, Pin, Properties, Folder, Switch, Suspend, Resume,
    Priority, Affinity, SetClass { index: i32 }, SetMask { command: i32 }, Reject
}
struct CommandContext {
    page: i32, confirmed: i32, row_pid: u32, row_matches: bool, process: bool, restarting: bool,
    process_pid: u32
}
struct Request { kind: Operation, verify: bool }

fn confirmed_action(id: i32, c: CommandContext) -> Operation {
    if id != c.confirmed { return Operation.Reject; }
    match id {
        A_CHANGE_STARTUP => Operation.Startup,
        A_ADMIN => Operation.Admin,
        A_SERVICE_START, A_SERVICE_STOP, A_SERVICE_RESTART => Operation.Service { id },
        A_RESTART => if c.process && !c.restarting { Operation.Restart } else { Operation.Reject },
        _ => Operation.Reject
    }
}
fn selected_action(cmd: i32, c: CommandContext) -> Operation {
    if !c.process { return Operation.NeedSelection; }
    if cmd >= 300 && cmd <= 304 { return Operation.SetClass { cmd - 300 }; }
    if cmd >= 399 && cmd <= 463 { return Operation.SetMask { cmd }; }
    match cmd {
        A_PID => Operation.CopyPid, A_MARK => Operation.Mark, A_PIN => Operation.Pin,
        A_PROPS => Operation.Properties, A_DETAILS => Operation.Jump { c.process_pid },
        A_CMDLINE => Operation.CopyCommand, A_PATH => Operation.CopyPath,
        A_FOLDER => Operation.Folder, A_SWITCH => Operation.Switch, A_RESTART => Operation.RestartReview,
        A_SUSPEND => Operation.Suspend, A_RESUME => Operation.Resume, A_PRIORITY => Operation.Priority,
        A_AFFINITY => Operation.Affinity, _ => Operation.Ignore
    }
}
fn decode_command(cmd: i32, c: CommandContext) -> Operation {
    if cmd < 0 || cmd == A_DISMISS { return Operation.Ignore; }
    if cmd < 200 { return Operation.Hit { cmd }; }
    if cmd >= A_LICENSE_TASKMGR && cmd <= A_LICENSE_MINGW { return Operation.Notice { cmd }; }
    if cmd >= 800 { return confirmed_action(cmd - 800, c); }
    if cmd >= 500 && cmd < 513 { return Operation.Setting { cmd - 500 }; }
    if cmd >= A_PREV && cmd <= A_TIME { return Operation.Events { cmd }; }
    if cmd == A_DETAILS && c.row_pid != 0 && !process_table(c.page) { return Operation.Jump { c.row_pid }; }
    match cmd {
        A_RELOAD => Operation.Hit { 14 },
        A_SERVICE_START, A_SERVICE_STOP, A_SERVICE_RESTART => Operation.ServiceReview { cmd },
        A_CHANGE_STARTUP => if c.row_matches && page_at(c.page) == Page.Startup {
            Operation.StartupReview
        } else { Operation.Reject },
        A_ADMIN => Operation.ConfirmAdmin, A_RUN => Operation.Run, A_STARTUP => Operation.StartSettings,
        A_SHOWDIR => Operation.StartupFolder, A_OPENLOG => Operation.EventViewer,
        A_EXPAND => Operation.Expand, A_REDUCE, A_REDUCE_ONE, A_REDUCE_MARKED => Operation.Reduce { cmd },
        A_BULK, A_CLOSE, A_FORCE, A_TREE => Operation.End { cmd },
        _ => selected_action(cmd, c)
    }
}
// Every new operation must declare its preflight policy. The native executor
// also verifies the actual handle and creation time immediately before use.
export fn command_request(cmd: i32, c: CommandContext) -> Request {
    let kind = decode_command(cmd, c);
    let verify = match kind {
        CopyPath, Folder, Switch, RestartReview, Restart, Suspend, Resume, Priority,
        Affinity, SetClass, SetMask => true,
        Ignore, Notice, Hit, Setting, ConfirmAdmin, Admin, Startup, StartupReview,
        StartSettings, StartupFolder, EventViewer, Events, ServiceReview, Service, Reduce,
        Run, End, Jump, Expand, NeedSelection, CopyPid, CopyCommand, Mark, Pin, Properties, Reject => false
    };
    Request { kind, verify }
}
struct EventFilter { offset: i32, source: i32, level: i32, hours: i32 }
export fn update_filter(current: EventFilter, cmd: i32) -> EventFilter {
    var f = current;
    if cmd == A_NEXT { if f.offset <= 2147483597 { f.offset += 50; } }
    else if cmd == A_PREV { f.offset = if f.offset > 50 { f.offset - 50 } else { 0 }; }
    else {
        f.offset = 0;
        if cmd == A_LOG { f.source = 1 - f.source; }
        if cmd == A_SEV { f.level = (f.level + 1) % 3; }
        if cmd == A_TIME { f.hours = (f.hours + 1) % 3; }
    }
    f
}
export fn priority_menu() {
    menu(300, "Low");
    menu(301, "Below normal");
    menu(302, "Normal");
    menu(303, "Above normal");
    menu(304, "High");
}
export fn affinity_menu(mask: u64, all: u64) {
    menu(399, "Enable all");
    for i in 64 {
        let bit = (1 as u64) << i;
        if (all & bit) != 0 {
            menu(400 + i as i32, str(if (mask & bit) != 0 { "[x] CPU " } else { "[ ] CPU " }, i));
        }
    }
}
export fn affinity_change(cmd: i32, current: u64, allowed: u64) -> u64 {
    if cmd == 399 { return allowed; }
    if cmd < 400 || cmd > 463 { return 0; }
    let bit = (1 as u64) << (cmd - 400);
    if (allowed & bit) == 0 { return 0; }
    (current ^ bit) & allowed
}
struct ServicePlan { start: bool, stop: bool, wait: bool, action: Words }
export fn service_plan(cmd: i32) -> ServicePlan {
    let restart = cmd == A_SERVICE_RESTART;
    let verb = if cmd == A_SERVICE_START { "Start" } else if cmd == A_SERVICE_STOP { "Stop" } else { "Restart" };
    ServicePlan { cmd == A_SERVICE_START || restart, cmd == A_SERVICE_STOP || restart, restart, literal_text(verb) }
}
// Long Unicode paths and command lines remain in the native dialog storage.
extern fn property_text(value: Words);
extern fn property_source(field: i32);
struct LocalStart { year: u16, month: u16, day: u16, hour: u16, minute: u16, second: u16 }
export fn property_lines(threads: u32, ticks: u64, start: LocalStart, path: bool, command: bool) {
    let count = suffix(digits(threads), " threads    CPU time ");
    property_text(join_text(count, decimal_text(ticks / 10000000.0, 2, false, " seconds")));
    property_source(0);
    if start.year != 0 {
        let year = suffix(integer_text(start.year, 4), "-");
        let month = suffix(integer_text(start.month, 2), "-");
        let date = join_text(join_text(year, month), integer_text(start.day, 2));
        let time = stamp(start.hour as u32 * 3600 + start.minute as u32 * 60 + start.second);
        property_text(join_text(suffix(join_text(literal_text("Started   "), date), "   "), time));
    }
    help_line("Path");
    if path { property_source(1); } else { help_line("Access denied"); }
    help_line("Command line");
    if command { property_source(2); } else { help_line("N/A"); }
    menu(A_DISMISS, "Close");
    menu(A_PID, "Copy PID");
    menu(A_PATH, "Copy path");
    if command { menu(A_CMDLINE, "Copy command line"); }
}

enum Restart { Wait, Launch, Cancel }
export fn restart_state(exited: bool, tick: u64, deadline: u64) -> Restart {
    if exited { Restart.Launch } else if tick > deadline { Restart.Cancel } else { Restart.Wait }
}

// A restart retains the original service handle between observations. A
// deadline can end the wait but can never authorize starting a pending service.
enum ServiceAction { Wait, Start, Timeout }
struct ServicePoll { action: ServiceAction, next: u64 }
export fn poll_service(tick: u64, deadline: u64, stopped: bool, pending: bool) -> ServicePoll {
    if stopped { return ServicePoll { ServiceAction.Start, 0 }; }
    if !pending || tick >= deadline { return ServicePoll { ServiceAction.Timeout, 0 }; }
    let delay = if deadline - tick < 100 { deadline - tick } else { 100 };
    ServicePoll { ServiceAction.Wait, tick + delay }
}
export fn service_wakeup(tick: u64, wait: u32, active: bool, next: u64) -> u32 {
    earlier(tick, wait, active, next) as u32
}
