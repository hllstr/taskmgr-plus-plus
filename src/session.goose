// SPDX-License-Identifier: GPL-3.0-only
import pages;
import model;
import view;
import navigation;
import commands;
import text;
import interaction;

// The UI passes its current state by value. Finish the transition before
// invoking Windows, since even resizing a window can deliver nested messages.
struct Screen {
    page: i32, panel: i32, detail: i32, column: i32, first: i32,
    top: i32, cursor: i32, selected: u64, hold: u64,
    descending: bool, frozen: bool, sidebar: bool, refresh: bool, reorder: bool
}
export fn notice_deadline(now: u64) -> u64 { now + 3600 }
export fn clear_departures(items: Departed[:]) -> i32 {
    for i in items.len { items[i] = default<Departed>(); }
    return 0;
}
export fn view_height(height: i32) -> i32 { if height <= 6 { 1 } else { height - 6 } }
export fn view_index(xs: const i32[:], i: i32) -> i32 { row_for(xs, i) }
fn row_for(indexes: const i32[:], index: i32) -> i32 {
    if index < 0 || index >= indexes.len { return -100; }
    indexes[index]
}
export fn position_screen(s: Screen&, rows: const Record[:], indexes: const i32[:], height: i32, show: bool) {
    let v = viewport(s.cursor, s.top, indexes.len as i32, view_height(height), show);
    s.cursor = v.cursor;
    s.top = v.top;
    if show {
        let i = row_for(indexes, v.cursor);
        s.selected = if i >= 0 && i < rows.len { rows[i].key } else { 0 };
    }
}
export fn order_locked(s: Screen) -> bool { s.frozen || s.hold != 0 }
export fn unlock_order(s: Screen&) {
    s.frozen = false;
    s.hold = 0;
}
export fn release_hold(s: Screen&) -> bool {
    if s.hold == 0 { return false; }
    s.hold = 0;
    s.reorder = true;
    true
}
export fn expire_hold(s: Screen&, tick: u64, busy: bool) -> bool {
    hold_expired(s.hold, tick, busy) && release_hold(s)
}
export fn update_hold(s: Screen&, tick: u64, enabled: bool, hidden: bool, rows: const Record[:],
                      order: const i32[:], dead: const Departed[:], keys: u64[:], count: i32&) -> bool {
    let next = hold_order(s, tick, enabled, hidden, order.len as i32);
    if next.capture {
        if order.len > keys.len { return false; }
        snapshot_order(rows, order, dead, keys[..order.len]);
        count = order.len as i32;
    }
    let changed = s.hold != next.until;
    s.hold = next.until;
    changed
}
// Page changes discard tab-local selection and filters. Sorting only
// resets the viewport, preserving the selection set and query.
struct TabLocal { marked: i32, event_offset: i32, notice_until: u64 }
export fn clear_tab(query: u16[:]) -> TabLocal {
    if query.len != 0 { query[0] = 0; }
    default<TabLocal>()
}
fn reset_view(s: Screen&) {
    s.top = 0;
    s.cursor = 0;
    s.selected = 0;
    s.frozen = false;
    s.hold = 0;
}
enum OnEnter { Table, Performance, Report }
enum PageChange { Invalid, Open { state: Screen, prepare: OnEnter } }
export fn switch_page(screen: Screen, page: i32, count: i32) -> PageChange {
    var s = screen;
    if page_at(page) == Page.Unknown || page >= count { return PageChange.Invalid; }
    reset_view(s);
    s.page = page;
    s.panel = 0;
    s.detail = -1;
    s.first = 1;
    s.column = 0;
    s.descending = page_at(page) == Page.Events;
    let prepare = match page_at(page) {
        Performance => OnEnter.Performance, Statistics, About => OnEnter.Report, _ => OnEnter.Table
    };
    PageChange.Open { s, prepare }
}
export fn initial_cursor(page: i32, rows: i32) -> i32 {
    if page_at(page) == Page.Processes && rows > 1 { 1 } else { 0 }
}
struct HitContext {
    popup: bool, count: i32, columns: i32, pages: i32,
    visible: i32, pointer_y: i32, panel_height: i32
}
// A route carries only the fields its handler can consume.
enum RefreshScope { Visible, Hardware, Report }
enum EndMode { RequestClose, RequestForce }
enum Route {
    Ignore, Pick { index: i32 }, Dismiss, Minimize, Maximize, Close,
    Command { id: i32 }, Licenses, Map, Other, SortMap,
    Refresh { scope: RefreshScope }, CopyReport, RejectFreeze, Capture,
    Frozen, Live, Mini, Palette, SelectTile, Search,
    HardwareThumb { pointer_y: i32 }, HardwareScroll { delta: i32 }, Help,
    Page { index: i32 }, Overview, Tile { panel: i32 }, Sort, Regroup,
    Row { previous: i32 }, Open, Theme, Zoom { step: i32 }, StopWaiting,
    Release, ClearSearch, Menu, ReportScroll { delta: i32 },
    Panel { reset_scroll: bool }, Reveal, End { mode: EndMode }, Mark, Remember,
}
struct Dispatch { state: Screen, route: Route }

export fn route_hit(screen: Screen, id: i32, c: HitContext) -> Dispatch {
    hit_event(screen, id, c)
}
fn hit_event(screen: Screen, id: i32, c: HitContext) -> Dispatch {
    var s = screen;
    let p = page_at(s.page);
    let report = is_report(s.page);
    if c.popup {
        if id >= 30000 { return Dispatch { s, Route.Pick { id - 30000 } }; }
        return Dispatch { s, if id == 991 { Route.Ignore } else { Route.Dismiss } };
    }
    if id == 4 { s.sidebar = !s.sidebar; }
    if id == 60 && p == Page.Performance && s.detail == 1 { return Dispatch { s, Route.Command { A_REDUCE } }; }
    if id == 19 && p == Page.About { return Dispatch { s, Route.Licenses }; }
    if id == 14 {
        s.refresh = true;
        let scope = if p == Page.Performance || p == Page.SystemInfo { RefreshScope.Hardware }
                    else if report { RefreshScope.Report } else { RefreshScope.Visible };
        return Dispatch { s, Route.Refresh { scope } };
    }
    if id == 15 && report { return Dispatch { s, Route.CopyReport }; }
    if id == 5 {
        if p == Page.Performance || p == Page.Settings || report { return Dispatch { s, Route.RejectFreeze }; }
        let capture = !s.frozen && s.hold == 0;
        s.frozen = !s.frozen;
        s.hold = 0;
        if !s.frozen { s.refresh = true; return Dispatch { s, Route.Live }; }
        return Dispatch { s, if capture { Route.Capture } else { Route.Frozen } };
    }
    if id == 7 {
        let kind = if report { Route.Palette } else if p == Page.Performance { Route.SelectTile } else { Route.Search };
        return Dispatch { s, kind };
    }
    if id == 8 || id == 9 {
        let limit = if c.columns > 1 { c.columns - 1 } else { 1 };
        s.first = within(s.first + (if id == 9 { 1 } else { -1 }), 1, limit);
    }
    if id == 10 {
        if p == Page.Performance && s.detail >= 0 { return Dispatch { s, Route.HardwareThumb { c.pointer_y } }; }
        s.top = scroll_thumb(c.pointer_y, c.visible, c.count);
    }
    if p == Page.Performance && (id == 58 || id == 59) {
        return Dispatch { s, Route.HardwareScroll { if id == 58 { -c.panel_height } else { c.panel_height } } };
    }
    if id >= 20 && id < 20 + c.pages { return Dispatch { s, Route.Page { id - 20 } }; }
    if id >= 49 && id <= 57 {
        s.detail = id - 50;
        if s.detail >= 0 { s.panel = s.detail; }
        return Dispatch { s, if s.detail < 0 { Route.Overview } else { Route.Tile { s.detail } } };
    }
    if id >= 70 && id < 86 {
        let column = id - 70;
        let sort = sort_choice(s.page, s.column, s.descending, column);
        reset_view(s);
        s.column = column;
        s.descending = sort.descending;
        s.reorder = true;
        return Dispatch { s, if sort.regroup { Route.Regroup } else { Route.Sort } };
    }
    if id >= 1000 && id < 1000 + c.count {
        s.cursor = id - 1000;
        return Dispatch { s, Route.Row { screen.cursor } };
    }
    let route = match id {
        1 => Route.Minimize, 2 => Route.Maximize, 3 => Route.Close, 6 => Route.Mini,
        11 => Route.Open, 12 => Route.Palette, 13 => Route.Help, 16 => Route.Map,
        17 => Route.SortMap, 18 => Route.Other, _ => Route.Ignore,
    };
    Dispatch { s, route }
}

struct Hold { until: u64, capture: bool }
export fn hold_order(s: Screen, tick: u64, enabled: bool, hidden: bool, rows: i32) -> Hold {
    let ordered = process_table(s.page);
    if !enabled || s.frozen || !ordered || hidden || rows == 0 { return Hold { s.hold, false }; }
    Hold { tick + 1500, s.hold == 0 }
}
export fn hold_expired(deadline: u64, tick: u64, busy: bool) -> bool {
    deadline != 0 && tick >= deadline && !busy
}
enum Dialog {
    Closed, Menu, Palette, Search, Run, Confirm, Properties, Help,
    TrimReview, TrimRunning, TrimResult, TaskReview, TaskResult
}
fn dialog_from(id: i32) -> Dialog {
    match id {
        D_MENU => Dialog.Menu, D_PALETTE => Dialog.Palette, D_SEARCH => Dialog.Search,
        D_RUN => Dialog.Run, D_CONFIRM => Dialog.Confirm, D_PROPERTIES => Dialog.Properties,
        D_HELP => Dialog.Help, D_REDUCE_REVIEW => Dialog.TrimReview,
        D_REDUCE_RUNNING => Dialog.TrimRunning, D_REDUCE_RESULT => Dialog.TrimResult,
        D_TASK_REVIEW => Dialog.TaskReview, D_TASK_RESULT => Dialog.TaskResult, _ => Dialog.Closed
    }
}
enum DialogExit { Dismiss, StopReduction, ReleaseReduction }
export fn dialog_exit(mode: i32) -> DialogExit {
    match dialog_from(mode) {
        TrimRunning => DialogExit.StopReduction, TrimReview => DialogExit.ReleaseReduction,
        _ => DialogExit.Dismiss
    }
}
enum PopupChoice {
    Ignore, Search, Run, Dismiss, Reduction { index: i32 }, Task { id: i32 },
    Group { id: i32 }, Command { id: i32 }, Confirmed { id: i32, expected: i32 }
}
export fn popup_choice(mode: i32, index: i32, cmd: i32, pending: i32) -> PopupChoice {
    let dialog = dialog_from(mode);
    if dialog == Dialog.Search { return PopupChoice.Search; }
    if dialog == Dialog.Run { return PopupChoice.Run; }
    if index < 0 { return PopupChoice.Ignore; }
    match dialog {
        Closed, Search, Run => PopupChoice.Ignore,
        TrimReview => PopupChoice.Reduction { index },
        TaskReview, TaskResult => PopupChoice.Task { cmd },
        Confirm => if pending > 0 && cmd >= 800 && cmd - 800 == pending {
            PopupChoice.Confirmed { cmd, pending }
        } else { PopupChoice.Dismiss },
        Menu, Palette, Properties, Help, TrimRunning, TrimResult => {
            if cmd >= A_GROUP_END && cmd <= A_GROUP_MARK { return PopupChoice.Group { cmd }; }
            if cmd >= 800 || cmd == A_DISMISS { PopupChoice.Dismiss } else { PopupChoice.Command { cmd } }
        }
    }
}

// Keyboard and pointer input share a single dispatch contract. Apply the
// state once, before effects which may synchronously send window messages.
export fn route_key(screen: Screen, k: i32, ctrl: bool, shift: bool, n: Navigation, c: HitContext) -> Dispatch {
    var s = screen;
    if k == f8_key || (k == escape_key && n.mini) { return Dispatch { s, Route.Mini }; }
    if k == f10_key && !shift { return Dispatch { s, Route.Close }; }
    if n.mini { return Dispatch { s, Route.Ignore }; }
    if ctrl {
        if k == 'T' { return Dispatch { s, Route.Theme }; }
        if k == 187 || k == 107 { return Dispatch { s, Route.Zoom { 1 } }; }
        if k == 189 || k == 109 { return Dispatch { s, Route.Zoom { -1 } }; }
        if k == '0' || k == 96 { return Dispatch { s, Route.Zoom { 0 } }; }
    }
    if k == escape_key {
        if n.waiting { return Dispatch { s, Route.StopWaiting }; }
        if page_at(n.page) == Page.Statistics && n.other { return Dispatch { s, Route.Other }; }
        if page_at(n.page) == Page.Statistics && n.map { return Dispatch { s, Route.Map }; }
        if n.holding { return Dispatch { s, Route.Release }; }
        if n.searching { s.selected = 0; s.frozen = false; s.hold = 0; s.top = 0; s.refresh = true;
            return Dispatch { s, Route.ClearSearch }; }
        if page_at(n.page) == Page.Performance && n.detail { s.detail = -1; return Dispatch { s, Route.Ignore }; }
        return Dispatch { s, Route.Ignore };
    }
    if k == f1_key { return Dispatch { s, Route.Help }; }
    if k == tab_key {
        let step: i32 = if shift { n.pages - 1 } else { 1 };
        return Dispatch { s, Route.Page { (n.page + step) % n.pages } };
    }
    if k == f3_key || k == 191 { return hit_event(s, 7, c); }
    if k == f5_key { return hit_event(s, 14, c); }
    if k == f6_key { return hit_event(s, 5, c); }
    if k == f10_key || k == menu_key { return Dispatch { s, Route.Menu }; }
    if ctrl {
        if !shift && k == 'R' { return Dispatch { s, Route.Command { A_REDUCE } }; }
        if k == 'K' { return hit_event(s, 12, c); }
        if k == 'N' { return Dispatch { s, Route.Command { A_RUN } }; }
        if k == 'B' { return hit_event(s, 4, c); }
    }
    if is_report(n.page) {
        if !ctrl && k == 'L' && page_at(n.page) == Page.About { return hit_event(s, 19, c); }
        if !ctrl && k == 'O' { return Dispatch { s, Route.Other }; }
        if !ctrl && k == 'M' { return Dispatch { s, Route.Map }; }
        if !ctrl && k == 'S' { return Dispatch { s, Route.SortMap }; }
        if ctrl && k == 'C' { return Dispatch { s, Route.CopyReport }; }
        if k == enter_key { return Dispatch { s, Route.Page { page_index(if page_at(n.page) == Page.About { Page.Statistics } else { Page.About }) } }; }
        let delta = movement(k, n.height, n.count);
        if delta != 0 { return Dispatch { s, Route.ReportScroll { delta } }; }
        return Dispatch { s, Route.Ignore };
    }
    if k == enter_key { return Dispatch { s, Route.Open }; }
    if page_at(n.page) == Page.Events && (k == 219 || k == 221) { return Dispatch { s, Route.Command { if k == 221 { A_NEXT } else { A_PREV } } }; }
    let horizontal = k == left_key || k == right_key;
    let delta = movement(k, n.height, n.count);
    if page_at(n.page) == Page.Performance {
        if n.detail && movement(k, 1, 1) != 0 { return Dispatch { s, Route.HardwareScroll { delta } }; }
        let step: i32 = if k == left_key { -1 } else if k == right_key { 1 }
                        else if k == up_key { -2 } else if k == down_key { 2 } else { 0 };
        s.panel = (n.panel + step + 8) % 8;
        if n.detail { s.detail = s.panel; }
        return Dispatch { s, Route.Panel { n.detail && horizontal } };
    }
    if horizontal { return hit_event(s, if k == left_key { 8 } else { 9 }, c); }
    if k == home_key { s.cursor = 0; return Dispatch { s, Route.Reveal }; }
    if k == end_key { s.cursor = n.count - 1; return Dispatch { s, Route.Reveal }; }
    if delta != 0 { s.cursor = n.cursor + delta; return Dispatch { s, Route.Reveal }; }
    if process_table(n.page) {
        if k == f9_key || k == delete_key { return Dispatch { s, Route.End { if shift { EndMode.RequestForce } else { EndMode.RequestClose } } }; }
        if k == space_key { return Dispatch { s, Route.Mark }; }
        return Dispatch { s, Route.Remember };
    }
    Dispatch { s, Route.Reveal }
}
export fn search_changed(screen: Screen, query: u16[:], entry: const u16[:]) -> Screen {
    if query.len > 0 {
        var n = if entry.len < query.len { entry.len } else { query.len - 1 };
        if n > 0 && high_surrogate(entry[n - 1]) { n--; }
        query[..n].move_from(entry[..n]);
        query[n] = 0;
    }
    var s = screen;
    reset_view(s);
    s.refresh = true;
    s
}
export fn panel_scroll(offset: i32, count: i32, visible: i32, plot: i32, value: i32, thumb: bool) -> i32 {
    let last = if count > visible { count - visible } else { 0 };
    if !thumb { return within(offset + value, 0, last); }
    let track = if visible > 1 { visible - 1 } else { 1 };
    last * within(value - plot - 7, 0, track) / track
}
