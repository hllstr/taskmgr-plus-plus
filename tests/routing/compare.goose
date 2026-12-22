// SPDX-License-Identifier: GPL-3.0-only
// Differential routing test. Pure Goose, no Windows dependencies or side effects.
import session;
import navigation;
import legacy;

fn project(d: Dispatch) -> LegacyDispatch {
    let s = d.state;
    match d.route {
        Overview => LegacyDispatch { s, LegacyRoute.Tile, -1 },
        Ignore => LegacyDispatch { s, LegacyRoute.Ignore, 0 },
        Pick data => LegacyDispatch { s, LegacyRoute.Pick, data.index },
        Dismiss => LegacyDispatch { s, LegacyRoute.Dismiss, 0 },
        Minimize => LegacyDispatch { s, LegacyRoute.Minimize, 0 },
        Maximize => LegacyDispatch { s, LegacyRoute.Maximize, 0 },
        Close => LegacyDispatch { s, LegacyRoute.Close, 0 },
        Command data => LegacyDispatch { s, LegacyRoute.Command, data.id },
        Licenses => LegacyDispatch { s, LegacyRoute.Licenses, 0 },
        Map => LegacyDispatch { s, LegacyRoute.Map, 0 },
        Other => LegacyDispatch { s, LegacyRoute.Other, 0 },
        SortMap => LegacyDispatch { s, LegacyRoute.SortMap, 0 },
        Refresh data => LegacyDispatch { s, LegacyRoute.Refresh, match data.scope { Visible => 0, Hardware => 1, Report => 2 } },
        CopyReport => LegacyDispatch { s, LegacyRoute.CopyReport, 0 },
        RejectFreeze => LegacyDispatch { s, LegacyRoute.RejectFreeze, 0 },
        Capture => LegacyDispatch { s, LegacyRoute.Capture, 0 },
        Frozen => LegacyDispatch { s, LegacyRoute.Frozen, 0 },
        Live => LegacyDispatch { s, LegacyRoute.Live, 0 },
        Mini => LegacyDispatch { s, LegacyRoute.Mini, 0 },
        Palette => LegacyDispatch { s, LegacyRoute.Palette, 0 },
        SelectTile => LegacyDispatch { s, LegacyRoute.SelectTile, 0 },
        Search => LegacyDispatch { s, LegacyRoute.Search, 0 },
        HardwareThumb data => LegacyDispatch { s, LegacyRoute.HardwareThumb, data.pointer_y },
        HardwareScroll data => LegacyDispatch { s, LegacyRoute.HardwareScroll, data.delta },
        Help => LegacyDispatch { s, LegacyRoute.Help, 0 },
        Page data => LegacyDispatch { s, LegacyRoute.Page, data.index },
        Tile data => LegacyDispatch { s, LegacyRoute.Tile, data.panel },
        Sort => LegacyDispatch { s, LegacyRoute.Sort, 0 },
        Regroup => LegacyDispatch { s, LegacyRoute.Regroup, 0 },
        Row data => LegacyDispatch { s, LegacyRoute.Row, data.previous },
        Open => LegacyDispatch { s, LegacyRoute.Open, 0 },
        Theme => LegacyDispatch { s, LegacyRoute.Theme, 0 },
        Zoom data => LegacyDispatch { s, LegacyRoute.Zoom, data.step },
        StopWaiting => LegacyDispatch { s, LegacyRoute.StopWaiting, 0 },
        Release => LegacyDispatch { s, LegacyRoute.Release, 0 },
        ClearSearch => LegacyDispatch { s, LegacyRoute.ClearSearch, 0 },
        Menu => LegacyDispatch { s, LegacyRoute.Menu, 0 },
        ReportScroll data => LegacyDispatch { s, LegacyRoute.ReportScroll, data.delta },
        Panel data => LegacyDispatch { s, LegacyRoute.Panel, if data.reset_scroll { 1 } else { 0 } },
        Reveal => LegacyDispatch { s, LegacyRoute.Reveal, 0 },
        End data => LegacyDispatch { s, LegacyRoute.End, match data.mode { RequestClose => 0, RequestForce => 1 } },
        Mark => LegacyDispatch { s, LegacyRoute.Mark, 0 },
        Remember => LegacyDispatch { s, LegacyRoute.Remember, 0 },
    }
}
fn route_index(route: LegacyRoute) -> i32 {
    match route {
        Ignore => 0,
        Pick => 1,
        Dismiss => 2,
        Minimize => 3,
        Maximize => 4,
        Close => 5,
        Command => 6,
        Licenses => 7,
        Map => 8,
        Other => 9,
        SortMap => 10,
        Refresh => 11,
        CopyReport => 12,
        RejectFreeze => 13,
        Capture => 14,
        Frozen => 15,
        Live => 16,
        Mini => 17,
        Palette => 18,
        SelectTile => 19,
        Search => 20,
        HardwareThumb => 21,
        HardwareScroll => 22,
        Help => 23,
        Page => 24,
        Tile => 25,
        Sort => 26,
        Regroup => 27,
        Row => 28,
        Open => 29,
        Theme => 30,
        Zoom => 31,
        StopWaiting => 32,
        Release => 33,
        ClearSearch => 34,
        Menu => 35,
        ReportScroll => 36,
        Panel => 37,
        Reveal => 38,
        End => 39,
        Mark => 40,
        Remember => 41,
    }
}
var covered: bool[42] = [false; 42];
fn compare(old: LegacyDispatch, candidate: Dispatch) {
    let next = project(candidate);
    covered[route_index(old.route)] = true;
    assert(old.route == next.route && old.value == next.value);
    let a = old.state;
    let b = next.state;
    assert(a.page == b.page && a.panel == b.panel && a.detail == b.detail);
    assert(a.column == b.column && a.first == b.first && a.top == b.top);
    assert(a.cursor == b.cursor && a.selected == b.selected && a.hold == b.hold);
    assert(a.descending == b.descending && a.frozen == b.frozen && a.sidebar == b.sidebar);
    assert(a.refresh == b.refresh && a.reorder == b.reorder);
}

fn main() {
    var keys = 0;
    var clicks = 0;
    let edges: i32[10] = [-1, 990, 991, 999, 1000, 1008, 1029, 1030, 30000, 30002];
    for page in 13 {
        let p = page as i32;
        for test in 16 {
            let detail = p == 1 && test % 2 == 1;
            let hold = test == 4 || test == 9;
            let n = Navigation { p, 13, 15, 4, 30, 1, detail, test == 2, test == 3,
                                 test == 5, test == 6, hold, test == 7 };
            let s = Screen { p, 1, if detail { 1 } else { -1 }, if test == 8 { 3 } else { 0 },
                             1, 2, 4, 43, if hold { 77 } else { 0 }, test == 8, test == 10,
                             test != 11, false, false };
            var c = HitContext { false, 30, 10, 13, 15, test as i32, 10 };
            for k in 256 {
                for modifiers in 4 {
                    let ctrl = modifiers & 1 != 0;
                    let shift = modifiers & 2 != 0;
                    let key = k as i32;
                    compare(old_route_key(s, key, ctrl, shift, n, c), route_key(s, key, ctrl, shift, n, c));
                    keys++;
                }
            }
            for overlay in 2 {
                c.popup = overlay == 1;
                for id in 100 {
                    compare(old_route_hit(s, id as i32, c), route_hit(s, id as i32, c));
                    clicks++;
                }
                for id in edges {
                    compare(old_route_hit(s, id, c), route_hit(s, id, c));
                    clicks++;
                }
            }
        }
    }
    var hits = 0;
    for found, i in covered {
        if found { hits++; } else { print("Missing route ", i); }
    }
    print("keys=", keys, " clicks=", clicks, " total=", keys + clicks,
          " routes=", hits, "/", covered.len);
    assert(hits == covered.len);
}
