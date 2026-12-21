// SPDX-License-Identifier: GPL-3.0-only
import navigation;
import commands;
import interaction;

// The UI passes its current state by value. Finish the transition before
// invoking Windows, since even resizing a window can deliver nested messages.
struct Screen {
    page: i32, panel: i32, detail: i32, column: i32, first: i32,
    top: i32, cursor: i32, selected: u64, hold: u64,
    descending: bool, frozen: bool, sidebar: bool, refresh: bool, reorder: bool
}
fn report_page(p: i32) -> bool { p == 11 || p == 12 }
fn reset_view(s: Screen&) {
    s.top = 0;
    s.cursor = 0;
    s.selected = 0;
    s.frozen = false;
    s.hold = 0;
}
struct PageChange { state: Screen, valid: bool, performance: bool, report: bool }
export fn switch_page(screen: Screen, page: i32, count: i32) -> PageChange {
    var s = screen;
    if page < 0 || page >= count { return PageChange { s, false, false, false }; }
    reset_view(s);
    s.page = page;
    s.panel = 0;
    s.detail = -1;
    s.first = 1;
    s.column = 0;
    s.descending = page == 9;
    PageChange { s, true, page == 1, report_page(page) }
}
export fn initial_cursor(page: i32, rows: i32) -> i32 {
    if page == 0 && rows > 1 { 1 } else { 0 }
}
struct HitContext {
    popup: bool, count: i32, columns: i32, pages: i32,
    visible: i32, pointer_y: i32, panel_height: i32
}
enum Route {
    Ignore, Pick, Dismiss, Minimize, Maximize, Close, Command, Licenses, Map, Other, SortMap,
    Refresh, CopyReport, RejectFreeze, Capture, Frozen, Live, Mini, Palette, SelectTile,
    Search, HardwareThumb, HardwareScroll, Help, Page, Tile, Sort, Regroup, Row, Open
}
struct Dispatch { state: Screen, route: Route, value: i32 }
export fn route_hit(screen: Screen, id: i32, c: HitContext) -> Dispatch {
    var s = screen;
    let p = s.page;
    let report = report_page(p);
    if c.popup {
        if id >= 30000 { return Dispatch { s, Route.Pick, id - 30000 }; }
        return Dispatch { s, if id == 991 { Route.Ignore } else { Route.Dismiss }, 0 };
    }
    if id == 4 { s.sidebar = !s.sidebar; }
    if id == 60 && p == 1 && s.detail == 1 { return Dispatch { s, Route.Command, A_REDUCE }; }
    if id == 19 && p == 12 { return Dispatch { s, Route.Licenses, 0 }; }
    if id == 14 {
        s.refresh = true;
        return Dispatch { s, Route.Refresh, if p == 1 || p == 8 { 1 } else if report { 2 } else { 0 } };
    }
    if id == 15 && report { return Dispatch { s, Route.CopyReport, 0 }; }
    if id == 5 {
        if p == 1 || p == 10 || report { return Dispatch { s, Route.RejectFreeze, 0 }; }
        let capture = !s.frozen && s.hold == 0;
        s.frozen = !s.frozen;
        s.hold = 0;
        if !s.frozen { s.refresh = true; return Dispatch { s, Route.Live, 0 }; }
        return Dispatch { s, if capture { Route.Capture } else { Route.Frozen }, 0 };
    }
    if id == 7 {
        let kind = if report { Route.Palette } else if p == 1 { Route.SelectTile } else { Route.Search };
        return Dispatch { s, kind, 0 };
    }
    if id == 8 || id == 9 {
        let limit = if c.columns > 1 { c.columns - 1 } else { 1 };
        s.first = within(s.first + (if id == 9 { 1 } else { -1 }), 1, limit);
    }
    if id == 10 {
        if p == 1 && s.detail >= 0 { return Dispatch { s, Route.HardwareThumb, c.pointer_y }; }
        s.top = scroll_thumb(c.pointer_y, c.visible, c.count);
    }
    if p == 1 && (id == 58 || id == 59) {
        return Dispatch { s, Route.HardwareScroll, if id == 58 { -c.panel_height } else { c.panel_height } };
    }
    if id >= 20 && id < 20 + c.pages { return Dispatch { s, Route.Page, id - 20 }; }
    if id >= 49 && id <= 57 {
        s.detail = id - 50;
        if s.detail >= 0 { s.panel = s.detail; }
        return Dispatch { s, Route.Tile, s.detail };
    }
    if id >= 70 && id < 86 {
        let column = id - 70;
        let sort = sort_choice(p, s.column, s.descending, column);
        reset_view(s);
        s.column = column;
        s.descending = sort.descending;
        s.reorder = true;
        return Dispatch { s, if sort.regroup { Route.Regroup } else { Route.Sort }, 0 };
    }
    if id >= 1000 && id < 1000 + c.count {
        s.cursor = id - 1000;
        return Dispatch { s, Route.Row, screen.cursor };
    }
    let route = match id {
        1 => Route.Minimize, 2 => Route.Maximize, 3 => Route.Close, 6 => Route.Mini,
        11 => Route.Open, 12 => Route.Palette, 13 => Route.Help, 16 => Route.Map,
        17 => Route.SortMap, 18 => Route.Other, _ => Route.Ignore
    };
    Dispatch { s, route, 0 }
}
struct Hold { until: u64, capture: bool }
export fn hold_order(s: Screen, tick: u64, enabled: bool, hidden: bool, rows: i32) -> Hold {
    let ordered = s.page == 0 || s.page == 5;
    if !enabled || s.frozen || !ordered || hidden || rows == 0 { return Hold { s.hold, false }; }
    Hold { tick + 1500, s.hold == 0 }
}
export fn hold_expired(deadline: u64, tick: u64, busy: bool) -> bool {
    deadline != 0 && tick >= deadline && !busy
}
enum PopupChoice { Ignore, Search, Run, Reduction, Task, Group, Command }
export fn popup_choice(mode: i32, options: i32, group: bool) -> PopupChoice {
    if mode == D_SEARCH { return PopupChoice.Search; }
    if mode == D_RUN { return PopupChoice.Run; }
    if options == 0 { return PopupChoice.Ignore; }
    if mode == D_REDUCE_REVIEW { return PopupChoice.Reduction; }
    if mode == D_TASK_REVIEW || mode == D_TASK_RESULT { return PopupChoice.Task; }
    if group { PopupChoice.Group } else { PopupChoice.Command }
}
