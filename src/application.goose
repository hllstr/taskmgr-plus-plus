// SPDX-License-Identifier: GPL-3.0-only
import pages;
import monitor;
import view;
import session;
import navigation;
import model;
import commands;

// Compute the work for one turn, then return to the host. The host may
// receive nested window messages while acquiring or displaying Windows data.
struct Activity {
    tick: u64, last_input: u64, started: u64, page: i32,
    adaptive: bool, hidden: bool, background: bool, providers: bool,
    refresh: bool, searching: bool, complete: bool, reorder: bool
}
struct Frame { interval: i32, initialize: bool, work: Refresh }
export fn frame_plan(a: Activity) -> Frame {
    let mode = update_mode(a.tick, a.last_input, a.adaptive, a.hidden, a.background);
    let events = schedule(a.tick, mode);
    let init = !a.providers && a.tick > a.started + 350;
    let work = plan_refresh(a.tick, events as i32, init, a.page, a.refresh, a.searching, a.complete, a.reorder);
    Frame { pace(mode) as i32, init, work }
}

// Keep selection and position tied to a process key, including while a
// view is frozen. An expired key must not select the process now at its row.
struct TableState {
    key: u64, tick: u64, page: i32, column: i32, folds: i32,
    cursor: i32, top: i32, height: i32, descending: bool, locked: bool, highlights: bool
}
struct TableView { count: i32, cursor: i32, top: i32 }
fn make_view(rows: const Record[:], out: i32[:], dead: const Departed[:], frozen: const u64[:],
                    samples: const Sample[:], state: TableState) -> TableView {
    var count: i32 = 0;
    if state.locked {
        count = frozen_view(rows, out, dead, frozen, state.tick);
    } else {
        count = ordered_view(rows, out, state.page, state.column, state.descending, state.folds);
        if (process_table(state.page)) && state.highlights {
            count = insert_exits(out, count, dead, samples, state.tick);
        }
    }
    let cursor = if state.key != 0 { selected_index(rows, out[..count], state.key) } else { state.cursor };
    let pos = viewport(cursor, state.top, count, state.height, false);
    TableView { count, if state.key != 0 && cursor < 0 { -1 } else { pos.cursor }, pos.top }
}

export fn refresh_table(s: Screen&, rows: const Record[:], out: i32[:], dead: const Departed[:],
                        frozen: const u64[:], samples: const Sample[:], tick: u64, height: i32,
                        folds: i32, searching: bool, highlights: bool) -> i32 {
    let state = TableState { s.selected, tick, s.page, s.column, if searching { 0 } else { folds },
                             s.cursor, s.top, view_height(height), s.descending, order_locked(s), highlights };
    let next = make_view(rows, out, dead, frozen, samples, state);
    s.cursor = next.cursor;
    s.top = next.top;
    s.reorder = false;
    next.count
}
export fn startup_state(code: u32) -> i32 {
    match code { 2 => 1, 3 => -1, _ => 0 }
}

enum OpenRow { None, End, Panel, Header, Expand, Properties, Setting, Startup, Menu, Details }
export fn open_row(page: i32, twice: bool, selected: bool, group: bool, header: bool) -> OpenRow {
    let processes = process_table(page);
    if !twice && processes { return OpenRow.End; }
    if page_at(page) == Page.Performance { return OpenRow.Panel; }
    if !selected { return if header { OpenRow.Header } else { OpenRow.None }; }
    if group { return OpenRow.Expand; }
    if processes { return OpenRow.Properties; }
    match page_at(page) {
        Settings => OpenRow.Setting, Startup => OpenRow.Startup,
        Services, Network, Events => OpenRow.Menu, Unknown => OpenRow.None, _ => OpenRow.Details
    }
}
enum RowClick { Ignore, Fold { bit: i32 }, Command { id: i32 }, Extend, Open }
export fn click_row(page: i32, row: i32, group: bool, ctrl: bool, shift: bool, frozen: bool,
                    searching: bool, twice: bool) -> RowClick {
    if row < 0 {
        if row >= -3 && !frozen && !searching { return RowClick.Fold { 1 << (-row - 1) }; }
        return RowClick.Ignore;
    }
    if group { return RowClick.Command { A_EXPAND }; }
    if process_table(page) {
        if ctrl { return RowClick.Command { A_MARK }; }
        if shift { return RowClick.Extend; }
    }
    if page_at(page) == Page.Settings || twice { RowClick.Open } else { RowClick.Ignore }
}
export fn extend_marks(rows: const Record[:], order: const i32[:], marks: u64[:],
                       count: i32, anchor: i32, cursor: i32) -> i32 {
    var n = count;
    let lo = if cursor < anchor { cursor } else { anchor };
    let hi = if cursor > anchor { cursor } else { anchor };
    for j in order.len {
        if j < lo || j > hi { continue; }
        let i = order[j];
        if i < 0 || i >= rows.len || rows[i].child < 0 || n >= marks.len { continue; }
        let key = rows[i].key;
        if find_key(marks[..n], key) < 0 { marks[n] = key; n++; }
    }
    n
}
