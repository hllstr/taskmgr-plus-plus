// SPDX-License-Identifier: GPL-3.0-only
import std;
import model;
import inventory;
import commands;

// The host maps Windows observations to these states, then checks identity
// again immediately before every native action. No time limit implies consent.
struct Target {
    pid: u32, spare: u32, birth: u64, handle: u64, window: u64,
    visible: bool, gap: u8[3], state: i32, name: u16[64]
}
let ready_state: i32 = 0;
let closing: i32 = 1;
let prompt: i32 = 2;
let hung: i32 = 3;
let windowless: i32 = 4;
let closed: i32 = 5;
let reopened: i32 = 6;
let stopping: i32 = 7;
let exited: i32 = 8;
let denied: i32 = 9;
let protected_state: i32 = 10;
let missing: i32 = 11;
let failed: i32 = 12;

export fn may_act(state: i32) -> bool {
    state == ready_state || state == hung || state == windowless
}
export fn is_pending(state: i32) -> bool { state >= closing && state <= stopping }
export fn task_counts(items: const Target[:], counts: i32[:]) -> i32 {
    for i in counts.len { counts[i] = 0; }
    for i in items.len { counts[items[i].state]++; }
    counts[ready_state] + counts[windowless] + counts[hung]
}
export fn window_state(previous: i32, alive: bool, valid: bool, enabled: bool, stalled: bool) -> i32 {
    if !alive { return exited; }
    if previous == stopping || previous == closed || previous == reopened { return previous; }
    if !valid { return closed; }
    if !enabled { return prompt; }
    if previous == prompt { return reopened; }
    if stalled { hung } else { closing }
}
enum Progress { Done, OfferReview, UserPrompt, AwaitExit, Quiet, Closing }
enum Outcome { Summary, WindowClosed, AllExited }

export fn task_progress(c: const i32[:], had_window: bool, quiet: bool) -> Progress {
    let no_window = c[windowless] != 0 && !had_window;
    let trouble = c[hung] != 0 || no_window;
    if c[prompt] != 0 { return Progress.UserPrompt; }
    if !quiet && c[closing] == 0 && trouble { return Progress.OfferReview; }
    if c[stopping] != 0 { return Progress.AwaitExit; }
    if trouble { return Progress.Quiet; }
    if c[closing] != 0 { Progress.Closing } else { Progress.Done }
}
export fn task_result(c: const i32[:], count: i32, force: bool) -> Outcome {
    let remaining = c[closed] != 0 || c[reopened] != 0 || c[windowless] != 0;
    if !force && remaining && c[denied] == 0 && c[failed] == 0 &&
       c[protected_state] == 0 && c[missing] == 0 { return Outcome.WindowClosed; }
    if count > 0 && c[exited] == count { Outcome.AllExited } else { Outcome.Summary }
}

// A child cannot predate its parent. The bound also stops corrupt cycles.
export fn in_tree(samples: const Sample[:], index: i32, root: i32) -> bool {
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
export fn choose_trim(items: Trim[:], option: i32, previous: i32) -> i32 {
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
export fn group_size(rows: const Record[:], header: i32) -> i32 {
    var count: i32 = 0;
    for i in rows.len {
        if rows[i].child > 0 && rows[i].family == header { count++; }
    }
    count
}
// A group action is all-or-nothing at capture time. Do not substitute a new
// instance that happens to have the same PID as a previously displayed child.
export fn capture_members(samples: const Sample[:], rows: const Record[:], header: i32,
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
    if start == 0 { return false; }
    for member in members { if member.pid == pid && member.birth == start { return true; } }
    false
}
