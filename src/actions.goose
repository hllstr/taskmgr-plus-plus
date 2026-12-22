// SPDX-License-Identifier: GPL-3.0-only
import std;
import model;
import inventory;
import commands;
import pages;

// The host maps Windows observations to these states, then checks identity
// again immediately before every native action. No time limit implies consent.
struct Target {
    pid: u32, spare: u32, birth: u64,
    state: i32, name: u16[64], reserved: u32
}
// The Win32 adapter carries stable integer codes. Decode once before
// applying lifecycle rules. An unknown native value never grants access.
enum TaskState {
    Ready, Closing, Prompt, Hung, Windowless, Closed, Reopened, Stopping,
    Exited, Denied, Protected, Missing, Failed
}
fn task_state(id: i32) -> TaskState {
    match id {
        0 => TaskState.Ready, 1 => TaskState.Closing, 2 => TaskState.Prompt, 3 => TaskState.Hung,
        4 => TaskState.Windowless, 5 => TaskState.Closed, 6 => TaskState.Reopened, 7 => TaskState.Stopping,
        8 => TaskState.Exited, 9 => TaskState.Denied, 10 => TaskState.Protected,
        11 => TaskState.Missing, _ => TaskState.Failed
    }
}
fn state_id(state: TaskState) -> i32 {
    match state {
        Ready => 0, Closing => 1, Prompt => 2, Hung => 3, Windowless => 4, Closed => 5,
        Reopened => 6, Stopping => 7, Exited => 8, Denied => 9, Protected => 10, Missing => 11, Failed => 12
    }
}
export fn may_act(state: i32) -> bool {
    match task_state(state) { Ready, Hung, Windowless => true, _ => false }
}
export fn is_pending(state: i32) -> bool {
    match task_state(state) {
        Closing, Prompt, Hung, Windowless, Closed, Reopened, Stopping => true,
        Ready, Exited, Denied, Protected, Missing, Failed => false
    }
}
struct TaskCounts {
    ready: i32, closing: i32, prompt: i32, hung: i32, windowless: i32,
    closed: i32, reopened: i32, stopping: i32, exited: i32, denied: i32,
    protected_count: i32, missing: i32, failed: i32
}
export fn task_counts(items: const Target[:]) -> TaskCounts {
    var counts = default<TaskCounts>();
    for i in items.len {
        match task_state(items[i].state) {
            Ready => { counts.ready++; },
            Closing => { counts.closing++; },
            Prompt => { counts.prompt++; },
            Hung => { counts.hung++; },
            Windowless => { counts.windowless++; },
            Closed => { counts.closed++; },
            Reopened => { counts.reopened++; },
            Stopping => { counts.stopping++; },
            Exited => { counts.exited++; },
            Denied => { counts.denied++; },
            Protected => { counts.protected_count++; },
            Missing => { counts.missing++; },
            Failed => { counts.failed++; },
        }
    }
    counts
}
export fn reviewable(c: TaskCounts) -> i32 { c.ready + c.windowless + c.hung }
fn after_window(prev: TaskState, alive: bool, valid: bool, enabled: bool, stalled: bool) -> TaskState {
    if !alive { return TaskState.Exited; }
    match prev {
        Stopping, Closed, Reopened, Exited, Denied, Protected, Missing, Failed => prev,
        Ready, Closing, Prompt, Hung, Windowless => {
            if !valid { return TaskState.Closed; }
            if !enabled { return TaskState.Prompt; }
            if prev == TaskState.Prompt { return TaskState.Reopened; }
            if stalled { TaskState.Hung } else { TaskState.Closing }
        }
    }
}
export fn window_state(previous: i32, alive: bool, valid: bool, enabled: bool, stalled: bool) -> i32 {
    state_id(after_window(task_state(previous), alive, valid, enabled, stalled))
}
export fn follow_window(id: i32) -> bool {
    match task_state(id) { Closing, Prompt, Hung, Windowless => true, _ => false }
}
enum Progress { Done, OfferReview, UserPrompt, AwaitExit, Quiet, Closing }
enum Outcome { Summary, WindowClosed, AllExited }

export fn task_progress(c: TaskCounts, had_window: bool, quiet: bool) -> Progress {
    let no_window = c.windowless != 0 && !had_window;
    let trouble = c.hung != 0 || no_window;
    if c.prompt != 0 { return Progress.UserPrompt; }
    if !quiet && c.closing == 0 && trouble { return Progress.OfferReview; }
    if c.stopping != 0 { return Progress.AwaitExit; }
    if trouble { return Progress.Quiet; }
    if c.closing != 0 { Progress.Closing } else { Progress.Done }
}
export fn task_result(c: TaskCounts, count: i32, force: bool) -> Outcome {
    let remaining = c.closed != 0 || c.reopened != 0 || c.windowless != 0;
    if !force && remaining && c.denied == 0 && c.failed == 0 &&
       c.protected_count == 0 && c.missing == 0 { return Outcome.WindowClosed; }
    if count > 0 && c.exited == count { Outcome.AllExited } else { Outcome.Summary }
}

// A child cannot predate its parent. The bound also stops corrupt cycles.
export fn in_tree(samples: const Sample[:], index: i32, root: i32) -> bool {
    descends_from(samples, index, root)
}
fn descends_from(samples: const Sample[:], index: i32, root: i32) -> bool {
    var i = index;
    for depth in samples.len {
        if i == root { return true; }
        let parent = lookup_pid(samples, samples[i].ppid);
        if parent < 0 || samples[parent].start == 0 || samples[parent].start > samples[i].start ||
           samples[i].ppid == samples[i].pid { return false; }
        i = parent;
    }
    false
}
struct Trim {
    pid: u32, spare: u32, birth: u64, working: u64,
    selected: bool, after: bool, tail: u8[6]
}
export fn rank_trim(items: Trim[:]) {
    sort(items) { a, b =>
        if a.working != b.working { a.working > b.working } else { a.pid < b.pid }
    };
}
fn choose_trim(items: Trim[:], option: i32, previous: i32) -> i32 {
    var n: i32 = 0;
    for i in items.len {
        if option == 2 { items[i].selected = previous != items.len; }
        else if option == i + 3 { items[i].selected = !items[i].selected; }
        if items[i].selected { n++; }
    }
    n
}

export fn end_command(selected: bool, header: bool, marked: bool, force: bool) -> i32 {
    if selected && header { return if force { A_GROUP_FORCE } else { A_GROUP_END }; }
    if marked { return if force { A_BULK } else { A_MARKED_END }; }
    if selected { return if force { A_FORCE } else { A_CLOSE }; }
    0
}
export fn force_command(kind: i32) -> bool {
    kind != A_CLOSE && kind != A_GROUP_END && kind != A_MARKED_END
}
export fn requires_review(kind: i32, force: bool) -> bool { force || kind == A_MARKED_END }

struct Identity { pid: u32, spare: u32, birth: u64 }
struct Marked { count: i32, matched: i32, skipped: i32 }
export fn mark_members(samples: const Sample[:], members: const Identity[:], keys: u64[:], count: i32) -> Marked { return do_mark_members(samples, members, keys, count); }
fn do_mark_members(samples: const Sample[:], members: const Identity[:], keys: u64[:], count: i32) -> Marked {
    var n = count;
    var matched: i32 = 0;
    for id in members {
        let i = lookup_pid(samples, id.pid);
        if i < 0 || id.birth == 0 || samples[i].start != id.birth { continue; }
        let key = samples[i].key;
        if find_key(keys[..n], key) < 0 {
            if n >= keys.len { continue; }
            keys[n] = key;
            n++;
        }
        matched++;
    }
    Marked { n, matched, (members.len as i32) - matched }
}
export fn locate_process(rows: const Record[:], order: const i32[:], pid: u32) -> i32 {
    for index, i in order {
        if index >= 0 && index < rows.len && rows[index].pid == pid { return i as i32; }
    }
    -1
}
export fn group_size(rows: const Record[:], header: i32) -> i32 { count_members(rows, header) }
fn count_members(rows: const Record[:], header: i32) -> i32 {
    var count: i32 = 0;
    for i in rows.len {
        if rows[i].child > 0 && rows[i].family == header { count++; }
    }
    count
}
// A group action is all-or-nothing at capture time. Do not substitute a new
// instance that happens to have the same PID as a previously displayed child.
export fn capture_members(samples: const Sample[:], rows: const Record[:], header: i32,
                          out: Identity[:]) -> bool { return do_capture_members(samples, rows, header, out); }
fn do_capture_members(samples: const Sample[:], rows: const Record[:], header: i32,
                          out: Identity[:]) -> bool {
    var n = 0;
    for i in rows.len {
        if rows[i].child <= 0 || rows[i].family != header { continue; }
        let j = lookup_pid(samples, rows[i].pid);
        if j < 0 || samples[j].key != rows[i].key || n >= out.len { return false; }
        out[n] = Identity { samples[j].pid, 0, samples[j].start };
        n++;
    }
    n == out.len
}
export fn group_includes(members: const Identity[:], pid: u32, start: u64) -> bool {
    includes_identity(members, pid, start)
}
fn includes_identity(members: const Identity[:], pid: u32, start: u64) -> bool {
    if start == 0 { return false; }
    for member in members { if member.pid == pid && member.birth == start { return true; } }
    false
}

// All mutations still require a fresh native check on the handle in use.
// These decisions describe a review or a request, never an authorization.
enum TargetSet { None, Single, Group, Marked, Tree }
export fn target_set(command: i32, has_single: bool) -> TargetSet {
    if command == A_BULK || command == A_MARKED_END { return TargetSet.Marked; }
    if command == A_GROUP_END || command == A_GROUP_FORCE { return TargetSet.Group; }
    if !has_single { return TargetSet.None; }
    if command == A_TREE { return TargetSet.Tree; }
    if command == A_CLOSE || command == A_FORCE { TargetSet.Single } else { TargetSet.None }
}
enum ReviewChoice { Dismiss, Wait, Recheck, Apply, Elevate }
export fn review_choice(command: i32, reviewing: bool, results: bool, retry: bool,
                        force: bool, admin_review: bool, elevated: bool) -> ReviewChoice {
    if reviewing {
        if command == A_TASK_WAIT && retry { return ReviewChoice.Wait; }
        if command == A_TASK_KILL && retry { return ReviewChoice.Recheck; }
        if !retry && command == (if force { A_TASK_KILL } else { A_TASK_END }) {
            return ReviewChoice.Apply;
        }
    }
    if results && command == A_TASK_ADMIN && !admin_review && !elevated { return ReviewChoice.Elevate; }
    ReviewChoice.Dismiss
}

fn review_question(book: DialogBook&, options: MenuItem[:], force: bool, ready: i32, total: i32) {
    let verb = if force { "Force kill" } else { "Request close for" };
    help_line(book, str(verb, " ", ready, " of ", total, " processes?"));
}
export fn review_dialog(book: DialogBook&, options: MenuItem[:], kind: i32, retry: bool, force: bool, admin: bool, stalled: bool,
                        ready: i32, total: i32) {
    let destructive = force || retry;
    dialog_title(book, if retry { "End task    /    Still running" }
                 else if admin { "Administrator    /    Review processes" }
                 else if kind == A_TREE { "End process tree" }
                 else if kind == A_GROUP_FORCE { "Force kill group" }
                 else if kind == A_BULK { "Bulk kill" }
                 else if force { "Force kill" } else { "End task" });
    if retry {
        help_line(book, if stalled { "Windows reports an unresponsive window." }
                  else { "No window to close for the remaining processes." });
    }
    if kind == A_TREE { help_line(book, "Includes descendants, even those with different names."); }
    if admin { help_line(book, "Check each name and PID before continuing."); }
    if total == 1 {
        help_line(book, if destructive { "Force kill this process?" } else { "Ask this application to close?" });
    } else { review_question(book, options, destructive, ready, total); }
    if destructive { help_line(book, "Unsaved changes may be lost."); }
    menu(book, options, A_DISMISS, "Cancel            Esc");
    if retry { menu(book, options, A_TASK_WAIT, "Wait"); }
    if destructive { menu(book, options, A_TASK_KILL, "Force kill"); } else { menu(book, options, A_TASK_END, "End task"); }
}
export fn result_actions(book: DialogBook&, options: MenuItem[:], items: const Target[:], offer: bool, refused: bool) {
    if offer { help_line(book, "Review denied processes in a new administrator window."); }
    else if refused { help_line(book, "Windows denied access. No further action taken."); }
    if refused {
        for i in items.len {
            if task_state(items[i].state) == TaskState.Denied && items[i].birth == 0 {
                help_line(book, "Unknown creation time. Select unverified processes manually.");
                break;
            }
        }
    }
    menu(book, options, A_DISMISS, "Done              Esc");
    if offer { menu(book, options, A_TASK_ADMIN, "Run as administrator..."); }
}

enum TrimChoice { Ignore, Dismiss, Toggle, Start }
export fn trim_choice(index: i32, options: i32, selected: i32) -> TrimChoice {
    if index < 0 || index >= options { return TrimChoice.Ignore; }
    if index == 0 { return TrimChoice.Dismiss; }
    if index >= 2 { return TrimChoice.Toggle; }
    if selected > 0 { TrimChoice.Start } else { TrimChoice.Ignore }
}
export fn trim_dialog(book: DialogBook&, options: MenuItem[:], cmd: i32) {
    dialog_title(book, if cmd == A_GROUP_REDUCE { "Reduce memory    /    Selected group" }
                 else if cmd == A_REDUCE_ONE { "Reduce memory    /    Selected process" }
                 else if cmd == A_REDUCE_MARKED { "Reduce memory    /    Marked processes" }
                 else { "Reduce memory    /    My apps" });
    help_line(book, "Trim selected working sets once. Apps stay open.");
    help_line(book, "RAM use may rise again. Switching back may be slower.");
    help_line(book, "Your session only. Windows and protected processes excluded.");
    help_line(book, "Working set    /    Largest first");
    help_line(book, "Space or click  Toggle    /    Home  Actions");
    menu(book, options, A_DISMISS, "Cancel            Esc");
    menu(book, options, A_REDUCE_APPLY, "");
    menu(book, options, A_REDUCE_TOGGLE, "");
}
enum TrimStep { Apply { index: i32, next: i32 }, Pause, Complete }
export fn trim_step(items: const Trim[:], cursor: i32, attempted: i32, elapsed: u64) -> TrimStep { plan_trim_step(items, cursor, attempted, elapsed) }
fn plan_trim_step(items: const Trim[:], cursor: i32, attempted: i32, elapsed: u64) -> TrimStep {
    if cursor < 0 || cursor >= items.len { return TrimStep.Complete; }
    if attempted >= 3 || (attempted > 0 && elapsed >= 8) { return TrimStep.Pause; }
    for i in cursor..items.len {
        if items[i].selected { return TrimStep.Apply { i as i32, (i + 1) as i32 }; }
    }
    TrimStep.Complete
}
enum TrimPhase { Wait, Work, Finish }
export fn trim_phase(active: bool, tick: u64, next: u64, cursor: i32, count: i32) -> TrimPhase {
    if !active || tick < next { return TrimPhase.Wait; }
    if cursor < 0 || cursor >= count { TrimPhase.Finish } else { TrimPhase.Work }
}
struct TrimWait { next: u64, redraw: u64, update: bool }
export fn trim_wait(done: bool, tick: u64, finished: u64, redraw: u64) -> TrimWait { plan_trim_wait(done, tick, finished, redraw) }
fn plan_trim_wait(done: bool, tick: u64, finished: u64, redraw: u64) -> TrimWait {
    let update = done || tick >= redraw;
    TrimWait { finished + (if done { 500 } else { 10 }), if update { tick + 75 } else { redraw }, update }
}

export fn target_capacity(source: TargetSet, samples: i32, marks: i32, members: i32) -> i32 {
    match source { Marked => marks, Group => members, Tree => samples, Single => 1, None => 0 }
}
// Fill only identity fields in the zeroed review allocation. No second list,
// no borrowed handles. The native owner opens and verifies each target.
fn set_identity(t: Target&, id: Identity) { t.pid = id.pid; t.birth = id.birth; }
fn snapshot_id(p: const Sample&) -> Identity { Identity { p.pid, 0, p.start } }
export fn prepare_targets(source: TargetSet, samples: const Sample[:], marks: const u64[:],
                          single: i32, out: Target[:]) -> i32 {
    let group = captured[..];
    if out.len == 0 { return 0; }
    var count: i32 = 0;
    match source {
        Marked => {
            if marks.len > out.len { return 0; }
            for key in marks {
                for i in samples.len {
                    if samples[i].key != key { continue; }
                    set_identity(out[count], snapshot_id(samples[i]));
                    count++;
                    break;
                }
            }
        },
        Group => {
            if group.len > out.len { return 0; }
            for id in group { set_identity(out[count], id); count++; }
        },
        Single, Tree => {
            if single >= 0 && single < samples.len {
                set_identity(out[0], snapshot_id(samples[single]));
                count = 1;
            }
        },
        None => {}
    }
    count
}
export fn expand_targets(samples: const Sample[:], root: i32, out: Target[:]) -> i32 {
    if root < 0 || root >= samples.len || out.len < samples.len { return 0; }
    if task_state(out[0].state) != TaskState.Ready || out[0].birth == 0 || out[0].birth != samples[root].start ||
       out[0].pid != samples[root].pid { return 0; }
    var count: i32 = 1;
    for i in samples.len {
        if i == root || !descends_from(samples, i as i32, root) { continue; }
        set_identity(out[count], snapshot_id(samples[i]));
        count++;
    }
    count
}
export fn trim_scope(cmd: i32, sample: const Sample&, single: bool, marks: const u64[:],
                     group: const Identity[:]) -> bool { return do_trim_scope(cmd, sample, single, marks, group); }
fn do_trim_scope(cmd: i32, sample: const Sample&, single: bool, marks: const u64[:],
                     group: const Identity[:]) -> bool {
    match cmd {
        A_GROUP_REDUCE => includes_identity(group, sample.pid, sample.start),
        A_REDUCE_ONE => single,
        A_REDUCE_MARKED => find_key(marks, sample.key) >= 0,
        A_REDUCE => true,
        _ => false
    }
}

// The dialog keeps identities, never process handles. This list survives
// refresh and is dropped on dismissal or after a single group operation.
var captured: Identity[>..] = [];
var group_key: u64 = 0;
var group_root: Identity = default<Identity>();
fn forget_group() {
    captured.clear();
    group_key = 0;
    group_root = default<Identity>();
}
export fn release_group() { forget_group(); }
export fn group_count() -> i32 { captured.len as i32 }
export fn group_has(pid: u32, birth: u64) -> bool { includes_identity(captured[..], pid, birth) }
export fn resolve_identity(samples: const Sample[:], pid: u32, birth: u64) -> i32 {
    let i = lookup_pid(samples, pid);
    if i < 0 || birth == 0 || samples[i].start != birth { return -1; }
    i
}
export fn capture_group(page: i32, samples: const Sample[:], rows: const Record[:], header: i32) -> bool {
    forget_group();
    if page_at(page) != Page.Processes || header < 0 || header >= rows.len || rows[header].child >= 0 { return false; }
    let key = rows[header].key;
    let i = lookup_pid(samples, rows[header].pid);
    if i < 0 || (key ^ 0x8000000000000000) != samples[i].key { return false; }
    let n = count_members(rows, header);
    if n <= 0 || n > samples.len { return false; }
    for j in n { captured.push(default<Identity>()); }
    if !do_capture_members(samples, rows, header, captured[..]) {
        forget_group();
        return false;
    }
    group_key = key;
    group_root = snapshot_id(samples[i]);
    true
}
enum GroupAction { Stale, Mark, Reduce, Tree { root: Identity }, Task { command: i32 } }
export fn group_action(key: u64, cmd: i32) -> GroupAction {
    if captured.len == 0 || key != group_key { return GroupAction.Stale; }
    match cmd {
        A_GROUP_MARK => GroupAction.Mark, A_GROUP_REDUCE => GroupAction.Reduce,
        A_GROUP_TREE => GroupAction.Tree { group_root },
        A_GROUP_END, A_GROUP_FORCE => GroupAction.Task { cmd },
        _ => GroupAction.Stale
    }
}
export fn mark_group(samples: const Sample[:], keys: u64[:], count: i32) -> Marked {
    do_mark_members(samples, captured[..], keys, count)
}
export fn reduction_target(cmd: i32, sample: const Sample&, single: bool, marks: const u64[:], own_pid: u32) -> bool {
    sample.pid > 4 && sample.pid != own_pid && sample.start != 0 && sample.group != 2 &&
    do_trim_scope(cmd, sample, single, marks, captured[..])
}
