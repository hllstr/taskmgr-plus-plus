// SPDX-License-Identifier: GPL-3.0-only
// Frozen routing oracle from 67077ac:src/session.goose. Keep it independent
// of future route changes. Only the entry points and types were renamed to
// coexist with the candidate. Both use the same navigation helpers.
import session;
import navigation;
import commands;
import interaction;
fn report_page(p: i32) -> bool { p == 11 || p == 12 }

enum LegacyRoute {
    Ignore, Pick, Dismiss, Minimize, Maximize, Close, Command, Licenses, Map, Other, SortMap,
    Refresh, CopyReport, RejectFreeze, Capture, Frozen, Live, Mini, Palette, SelectTile,
    Search, HardwareThumb, HardwareScroll, Help, Page, Tile, Sort, Regroup, Row, Open,
    Theme, Zoom, StopWaiting, Release, ClearSearch, Menu, ReportScroll, Panel, Reveal, End, Mark, Remember
}
struct LegacyDispatch { state: Screen, route: LegacyRoute, value: i32 }
fn old_route_hit(screen: Screen, id: i32, c: HitContext) -> LegacyDispatch {
    old_hit_event(screen, id, c)
}
fn old_hit_event(screen: Screen, id: i32, c: HitContext) -> LegacyDispatch {
    var s = screen;
    let p = s.page;
    let report = report_page(p);
    if c.popup {
        if id >= 30000 { return LegacyDispatch { s, LegacyRoute.Pick, id - 30000 }; }
        return LegacyDispatch { s, if id == 991 { LegacyRoute.Ignore } else { LegacyRoute.Dismiss }, 0 };
    }
    if id == 4 { s.sidebar = !s.sidebar; }
    if id == 60 && p == 1 && s.detail == 1 { return LegacyDispatch { s, LegacyRoute.Command, A_REDUCE }; }
    if id == 19 && p == 12 { return LegacyDispatch { s, LegacyRoute.Licenses, 0 }; }
    if id == 14 {
        s.refresh = true;
        return LegacyDispatch { s, LegacyRoute.Refresh, if p == 1 || p == 8 { 1 } else if report { 2 } else { 0 } };
    }
    if id == 15 && report { return LegacyDispatch { s, LegacyRoute.CopyReport, 0 }; }
    if id == 5 {
        if p == 1 || p == 10 || report { return LegacyDispatch { s, LegacyRoute.RejectFreeze, 0 }; }
        let capture = !s.frozen && s.hold == 0;
        s.frozen = !s.frozen;
        s.hold = 0;
        if !s.frozen { s.refresh = true; return LegacyDispatch { s, LegacyRoute.Live, 0 }; }
        return LegacyDispatch { s, if capture { LegacyRoute.Capture } else { LegacyRoute.Frozen }, 0 };
    }
    if id == 7 {
        let kind = if report { LegacyRoute.Palette } else if p == 1 { LegacyRoute.SelectTile } else { LegacyRoute.Search };
        return LegacyDispatch { s, kind, 0 };
    }
    if id == 8 || id == 9 {
        let limit = if c.columns > 1 { c.columns - 1 } else { 1 };
        s.first = within(s.first + (if id == 9 { 1 } else { -1 }), 1, limit);
    }
    if id == 10 {
        if p == 1 && s.detail >= 0 { return LegacyDispatch { s, LegacyRoute.HardwareThumb, c.pointer_y }; }
        s.top = scroll_thumb(c.pointer_y, c.visible, c.count);
    }
    if p == 1 && (id == 58 || id == 59) {
        return LegacyDispatch { s, LegacyRoute.HardwareScroll, if id == 58 { -c.panel_height } else { c.panel_height } };
    }
    if id >= 20 && id < 20 + c.pages { return LegacyDispatch { s, LegacyRoute.Page, id - 20 }; }
    if id >= 49 && id <= 57 {
        s.detail = id - 50;
        if s.detail >= 0 { s.panel = s.detail; }
        return LegacyDispatch { s, LegacyRoute.Tile, s.detail };
    }
    if id >= 70 && id < 86 {
        let column = id - 70;
        let sort = sort_choice(p, s.column, s.descending, column);
        reset_view(s);
        s.column = column;
        s.descending = sort.descending;
        s.reorder = true;
        return LegacyDispatch { s, if sort.regroup { LegacyRoute.Regroup } else { LegacyRoute.Sort }, 0 };
    }
    if id >= 1000 && id < 1000 + c.count {
        s.cursor = id - 1000;
        return LegacyDispatch { s, LegacyRoute.Row, screen.cursor };
    }
    let route = match id {
        1 => LegacyRoute.Minimize, 2 => LegacyRoute.Maximize, 3 => LegacyRoute.Close, 6 => LegacyRoute.Mini,
        11 => LegacyRoute.Open, 12 => LegacyRoute.Palette, 13 => LegacyRoute.Help, 16 => LegacyRoute.Map,
        17 => LegacyRoute.SortMap, 18 => LegacyRoute.Other, _ => LegacyRoute.Ignore
    };
    LegacyDispatch { s, route, 0 }
}

fn old_route_key(screen: Screen, k: i32, ctrl: bool, shift: bool, n: Navigation, c: HitContext) -> LegacyDispatch {
    var s = screen;
    if k == f8_key || (k == escape_key && n.mini) { return LegacyDispatch { s, LegacyRoute.Mini, 0 }; }
    if k == f10_key && !shift { return LegacyDispatch { s, LegacyRoute.Close, 0 }; }
    if n.mini { return LegacyDispatch { s, LegacyRoute.Ignore, 0 }; }
    if ctrl {
        if k == 'T' { return LegacyDispatch { s, LegacyRoute.Theme, 0 }; }
        if k == 187 || k == 107 { return LegacyDispatch { s, LegacyRoute.Zoom, 1 }; }
        if k == 189 || k == 109 { return LegacyDispatch { s, LegacyRoute.Zoom, -1 }; }
        if k == '0' || k == 96 { return LegacyDispatch { s, LegacyRoute.Zoom, 0 }; }
    }
    if k == escape_key {
        if n.waiting { return LegacyDispatch { s, LegacyRoute.StopWaiting, 0 }; }
        if n.page == 11 && n.other { return LegacyDispatch { s, LegacyRoute.Other, 0 }; }
        if n.page == 11 && n.map { return LegacyDispatch { s, LegacyRoute.Map, 0 }; }
        if n.holding { return LegacyDispatch { s, LegacyRoute.Release, 0 }; }
        if n.searching { s.selected = 0; s.frozen = false; s.hold = 0; s.top = 0; s.refresh = true;
            return LegacyDispatch { s, LegacyRoute.ClearSearch, 0 }; }
        if n.page == 1 && n.detail { s.detail = -1; return LegacyDispatch { s, LegacyRoute.Ignore, 0 }; }
        return LegacyDispatch { s, LegacyRoute.Ignore, 0 };
    }
    if k == f1_key { return LegacyDispatch { s, LegacyRoute.Help, 0 }; }
    if k == tab_key {
        let step: i32 = if shift { n.pages - 1 } else { 1 };
        return LegacyDispatch { s, LegacyRoute.Page, (n.page + step) % n.pages };
    }
    if k == f3_key || k == 191 { return old_hit_event(s, 7, c); }
    if k == f5_key { return old_hit_event(s, 14, c); }
    if k == f6_key { return old_hit_event(s, 5, c); }
    if k == f10_key || k == menu_key { return LegacyDispatch { s, LegacyRoute.Menu, 0 }; }
    if ctrl {
        if !shift && k == 'R' { return LegacyDispatch { s, LegacyRoute.Command, A_REDUCE }; }
        if k == 'K' { return old_hit_event(s, 12, c); }
        if k == 'N' { return LegacyDispatch { s, LegacyRoute.Command, A_RUN }; }
        if k == 'B' { return old_hit_event(s, 4, c); }
    }
    if n.page == 11 || n.page == 12 {
        if !ctrl && k == 'L' && n.page == 12 { return old_hit_event(s, 19, c); }
        if !ctrl && k == 'O' { return LegacyDispatch { s, LegacyRoute.Other, 0 }; }
        if !ctrl && k == 'M' { return LegacyDispatch { s, LegacyRoute.Map, 0 }; }
        if !ctrl && k == 'S' { return LegacyDispatch { s, LegacyRoute.SortMap, 0 }; }
        if ctrl && k == 'C' { return LegacyDispatch { s, LegacyRoute.CopyReport, 0 }; }
        if k == enter_key { return LegacyDispatch { s, LegacyRoute.Page, if n.page == 12 { 11 } else { 12 } }; }
        let delta = movement(k, n.height, n.count);
        if delta != 0 { return LegacyDispatch { s, LegacyRoute.ReportScroll, delta }; }
        return LegacyDispatch { s, LegacyRoute.Ignore, 0 };
    }
    if k == enter_key { return LegacyDispatch { s, LegacyRoute.Open, 0 }; }
    if n.page == 9 && (k == 219 || k == 221) { return LegacyDispatch { s, LegacyRoute.Command, if k == 221 { A_NEXT } else { A_PREV } }; }
    let horizontal = k == left_key || k == right_key;
    let delta = movement(k, n.height, n.count);
    if n.page == 1 {
        if n.detail && movement(k, 1, 1) != 0 { return LegacyDispatch { s, LegacyRoute.HardwareScroll, delta }; }
        let step: i32 = if k == left_key { -1 } else if k == right_key { 1 }
                        else if k == up_key { -2 } else if k == down_key { 2 } else { 0 };
        s.panel = (n.panel + step + 8) % 8;
        if n.detail { s.detail = s.panel; }
        return LegacyDispatch { s, LegacyRoute.Panel, if n.detail && horizontal { 1 } else { 0 } };
    }
    if horizontal { return old_hit_event(s, if k == left_key { 8 } else { 9 }, c); }
    if k == home_key { s.cursor = 0; return LegacyDispatch { s, LegacyRoute.Reveal, 0 }; }
    if k == end_key { s.cursor = n.count - 1; return LegacyDispatch { s, LegacyRoute.Reveal, 0 }; }
    if delta != 0 { s.cursor = n.cursor + delta; return LegacyDispatch { s, LegacyRoute.Reveal, 0 }; }
    if n.page == 0 || n.page == 5 {
        if k == f9_key || k == delete_key { return LegacyDispatch { s, LegacyRoute.End, if shift { 1 } else { 0 } }; }
        if k == space_key { return LegacyDispatch { s, LegacyRoute.Mark, 0 }; }
        return LegacyDispatch { s, LegacyRoute.Remember, 0 };
    }
    LegacyDispatch { s, LegacyRoute.Reveal, 0 }
}
