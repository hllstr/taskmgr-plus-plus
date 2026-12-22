// SPDX-License-Identifier: GPL-3.0-only
import actions;
import commands;
import details;
import reports;
import paint;

// The elevated instance can receive only a list for review. The native host
// checks the token, opens fresh handles and presents a new cancel-first dialog.
struct ReviewList { kind: i32, count: i32 }
fn unsigned_field(s: const u16[:], pos: i64&, separator: u16, limit: u64) -> u64 {
    if pos >= s.len || s[pos] != separator { return 0; }
    pos++;
    var value: u64 = 0;
    while pos < s.len && s[pos] >= 48 && s[pos] <= 57 {
        let d = (s[pos] - 48) as u64;
        if value > (limit - d) / 10 { return 0; }
        value = value * 10 + d;
        pos++;
    }
    value
}
export fn parse_review(s: const u16[:], out: Identity[:]) -> ReviewList {
    let invalid = ReviewList { 0, 0 };
    let prefix = "--review-close";
    if s.len <= prefix.len { return invalid; }
    let name = s[..prefix.len];
    let force = equals_ascii(name, "--review-force");
    if !force && !equals_ascii(name, prefix) { return invalid; }
    var pos = prefix.len;
    var n: i32 = 0;
    while pos < s.len {
        if n >= out.len { return invalid; }
        let pid = unsigned_field(s, pos, 32, 0xffffffff);
        let born = unsigned_field(s, pos, 58, 0xffffffffffffffff);
        if pid == 0 || born == 0 { return invalid; }
        for i in n { if out[i].pid == pid { return invalid; } }
        out[n] = Identity { pid as u32, 0, born };
        n++;
    }
    ReviewList { if force { A_FORCE } else { A_CLOSE }, n }
}
export fn review_args(kind: i32, items: const Target[:], dst: u16[:]) -> bool {
    if dst.len == 0 { return false; }
    // Keep denied close requests gentle even after a mixed retry.
    let close = kind == A_CLOSE || kind == A_GROUP_END || kind == A_MARKED_END;
    var text: u8[>..] = [];
    for item in items {
        if task_state(item.state) != TaskState.Denied || item.birth == 0 { continue; }
        if text.len == 0 { format(text, if close { "--review-close" } else { "--review-force" }); }
        format(text, " ", item.pid, ":", item.birth);
        if text.len >= dst.len { return false; }
    }
    for byte, i in text { dst[i] = byte; }
    dst[text.len] = 0;
    true
}
export fn same_review(retry: bool, reviewing: bool, old: u64, current: u64) -> bool {
    retry && reviewing && old == current
}

enum WatchEffect { Finish, Review, Stay, Show, Dismiss }
struct Watch { effect: WatchEffect, next: u64, text: Words }
export fn watch_transition(counts: TaskCounts, had_window: bool, quiet: bool, review: bool,
                           changed: bool, tick: u64, name: Words) -> Watch {
    let phase = task_progress(counts, had_window, quiet);
    if phase == Progress.Done { return Watch { WatchEffect.Finish, 0, literal_text("") }; }
    // The timer observes windows. Only handles prove exit. A windowless helper
    // does not request force after the app window has already closed.
    let next = tick + 200;
    if phase == Progress.OfferReview {
        let effect = if !review || changed { WatchEffect.Review } else { WatchEffect.Stay };
        return Watch { effect, next, literal_text("") };
    }
    let message = if phase == Progress.UserPrompt { "Waiting for your response" }
                  else if phase == Progress.AwaitExit { "Checking process exit" }
                  else if phase == Progress.Quiet { "Still running" } else { "Close requested" };
    let text = suffix(truncate(name, 18), str("  /  ", message, "    Esc  Stop waiting"));
    Watch { if review { WatchEffect.Dismiss } else { WatchEffect.Show }, next, text }
}
struct TaskMessage { summary: bool, toast: Words }
export fn task_message(c: TaskCounts, count: i32, force: bool) -> TaskMessage {
    let result = task_result(c, count, force);
    if result == Outcome.WindowClosed {
        if count > 1 {
            return TaskMessage { false, literal_text(str("End task    /    ", c.exited, " exited    ",
                                                       count - c.exited, " still running")) };
        }
        return TaskMessage { false, literal_text(if c.closed != 0 { "End task    /    Window closed" } else { "" }) };
    }
    if result == Outcome.AllExited {
        let label = if force { "Force kill" } else { "End task" };
        return TaskMessage { false, literal_text(str(label, "    /    ", c.exited, " of ", count, " exited")) };
    }
    TaskMessage { true, literal_text("") }
}
export fn result_summary(book: DialogBook&, options: MenuItem[:], c: TaskCounts, force: bool) {
    dialog_title(book, if force { "Force kill    /    Result" } else { "End task    /    Result" });
    help_line(book, str("Exited ", c.exited, "    Protected ", c.protected_count, "    Denied ", c.denied, "    Failed ", c.failed));
    if c.missing != 0 || c.stopping != 0 {
        help_line(book, str("Unavailable ", c.missing, "    Pending ", c.stopping));
    }
}
fn task_state_name(state: i32) -> Words {
    literal_text(match task_state(state) {
        Ready => "Ready", Closing => "Closing", Prompt => "Needs input", Hung => "Not responding",
        Windowless => "No window", Closed => "Window closed", Reopened => "Window still open",
        Stopping => "Pending", Exited => "Exited", Denied => "Access denied",
        Protected => "Protected", Missing => "Unavailable", Failed => "Failed"
    })
}
fn fixed_label(text: const u16[:], width: i32) -> Words {
    var result = default<Words>();
    var end = false;
    for i in width {
        if i >= text.len || text[i] == 0 { end = true; }
        result.units[i] = if end { 32 } else { text[i] };
    }
    result
}
fn task_line(item: const Target&) -> Words {
    let name = suffix(fixed_label(item.name, 30), "  PID ");
    let pid = fixed_label(digits(item.pid).units, 8);
    join_text(suffix(join_text(name, pid), "  "), task_state_name(item.state))
}
export fn trim_line(name: const u16[:], pid: u32, bytes: u64) -> Words {
    let prefix = join_text(literal_text("[x]  "), fixed_label(name, 30));
    let header = join_text(suffix(prefix, "  PID "), fixed_label(digits(pid).units, 7));
    let size = padded(decimal_text(bytes / 1048576.0, 1, false, ""), 8);
    suffix(join_text(suffix(header, "  "), size), " MiB")
}
fn trim_selection(selected: i32, total: i32) -> Words {
    literal_text(str("Reduce memory     ", selected, " of ", total, " selected"))
}
struct TrimResult {
    selected: i32, attempted: i32, ok: i32, skipped: i32, failed: i32, measured: i32,
    wsBefore: u64, wsAfter: u64, ramBefore: u64, ramAfter: u64,
    beforeValid: bool, afterValid: bool, stopped: bool, tail: u8[5]
}
export fn record_trim(result: TrimResult&, item: Trim&, eligible: bool, success: bool, measured: bool, before: u64) {
    result.attempted++;
    if !eligible { result.skipped++; }
    else if !success { result.failed++; }
    else {
        result.ok++;
        item.after = measured;
        item.working = before;
    }
}
export fn measure_trim(result: TrimResult&, before: u64, after: u64) {
    result.wsBefore += before;
    result.wsAfter += after;
    result.measured++;
}
export fn trim_start(book: DialogBook&, options: MenuItem[:]) {
    dialog_title(book, "Reduce memory    /    In progress");
    help_line(book, "Preparing selected processes...");
    help_line(book, "Stop cancels the remaining requests only.");
    menu(book, options, A_DISMISS, "Stop              Esc");
}
fn trim_progress(attempted: i32, selected: i32, done: bool) -> Words {
    let action = if done { "Measuring available RAM..." } else { "Trimming working sets..." };
    literal_text(str("Processed ", attempted, " of ", selected, "    /    ", action))
}
fn review_line(book: DialogBook&, value: Words) { record_note(book, value.units, 0); }
fn compare_memory(book: DialogBook&, options: MenuItem[:], name: const u8[:], before: u64, after: u64, valid: bool) {
    let label = fixed_label(literal_text(name).units, 16);
    if !valid { review_line(book, suffix(label, "       N/A")); return; }
    let a = padded(decimal_text(before / 1048576.0, 1, false, ""), 8);
    let b = padded(decimal_text(after / 1048576.0, 1, false, ""), 8);
    let change = decimal_text(((after as f64) - before) / 1048576.0, 1, true, " MiB");
    let pair = join_text(suffix(join_text(label, a), "  → "), b);
    review_line(book, join_text(suffix(pair, " MiB    "), change));
}
export fn trim_result(book: DialogBook&, options: MenuItem[:], r: const TrimResult&) {
    dialog_title(book, if r.stopped { "Reduce memory    /    Stopped" } else { "Reduce memory    /    Result" });
    help_line(book, str("Trimmed ", r.ok, "    Skipped ", r.skipped, "    Failed ", r.failed,
                  "    Remaining ", r.selected - r.attempted));
    help_line(book, "                   Before       After         Change");
    compare_memory(book, options, "Available RAM", r.ramBefore, r.ramAfter, r.beforeValid && r.afterValid);
    compare_memory(book, options, "Working sets", r.wsBefore, r.wsAfter, r.measured > 0);
    if r.measured == 1 { help_line(book, "Working set for one process."); }
    else if r.measured == 0 { help_line(book, "No matching samples."); }
    else { help_line(book, str("Sum for ", r.measured, " processes. Shared pages can be counted twice.")); }
    help_line(book, "Available RAM reflects all system activity.");
    help_line(book, "Apps may reload memory as needed.");
    menu(book, options, A_DISMISS, "Done              Enter / Esc");
}

// Never present a partial list for confirmation.
export fn task_rows(book: DialogBook&, options: MenuItem[:], targets: const Target[:]) -> bool {
    if book.count < 0 || book.count > options.len || targets.len > options.len - book.count { return false; }
    for i in targets.len {
        let line = task_line(targets[i]);
        let j = book.count;
        options[j].id = A_DISMISS;
        options[j].muted = false;
        write_label(options[j].text, line.units);
        book.count++;
    }
    true
}

export fn select_trim(book: const DialogBook&, options: MenuItem[:], items: Trim[:], index: i32, previous: i32) -> i32 {
    if book.count != items.len + 3 || book.count > options.len { return 0; }
    let selected = choose_trim(items, index, previous);
    for item, i in items {
        options[i + 3].text[1] = if item.selected { 120 } else { 32 };
        options[i + 3].muted = !item.selected;
    }
    write_label(options[1].text, trim_selection(selected, items.len as i32).units);
    if selected == items.len { write_utf8(options[2].text, "Clear selection"); }
    else { write_utf8(options[2].text, "Select all"); }
    selected
}

struct TrimBatch { next: u64, redraw: u64, cursor: i32 }
// Advance before returning a target. Skips, refusals and failed reads cannot
// cause the same working set to be trimmed twice.
export fn take_trim(batch: TrimBatch&, items: const Trim[:], attempted: i32, elapsed: u64) -> i32 {
    match plan_trim_step(items, batch.cursor, attempted, elapsed) {
        Apply step => { batch.cursor = step.next; return step.index; },
        Complete => { batch.cursor = items.len as i32; },
        Pause => {}
    }
    -1
}
export fn schedule_trim(book: DialogBook&, batch: TrimBatch&, r: const TrimResult&, count: i32, tick: u64, finished: u64) -> bool {
    let done = batch.cursor == count;
    let wait = plan_trim_wait(done, tick, finished, batch.redraw);
    batch.next = wait.next;
    batch.redraw = wait.redraw;
    if wait.update { write_label(book.notes[0].units, trim_progress(r.attempted, r.selected, done).units); }
    wait.update
}
export fn stop_trim(r: TrimResult&, requested: bool) { r.stopped = requested && r.attempted < r.selected; }
