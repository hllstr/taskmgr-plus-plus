// SPDX-License-Identifier: GPL-3.0-only
// Only the host interface and hit map use numeric tab IDs. Unknown values
// must never fall through to a page with process or service actions.
enum Page {
    Processes, Performance, History, Startup, Users, Details, Services, Network,
    SystemInfo, Events, Settings, Statistics, About, Unknown
}
fn page_at(id: i64) -> Page {
    match id {
        0 => Page.Processes, 1 => Page.Performance, 2 => Page.History, 3 => Page.Startup,
        4 => Page.Users, 5 => Page.Details, 6 => Page.Services, 7 => Page.Network,
        8 => Page.SystemInfo, 9 => Page.Events, 10 => Page.Settings,
        11 => Page.Statistics, 12 => Page.About, _ => Page.Unknown
    }
}
fn page_index(p: Page) -> i32 {
    match p {
        Processes => 0, Performance => 1, History => 2, Startup => 3, Users => 4, Details => 5,
        Services => 6, Network => 7, SystemInfo => 8, Events => 9, Settings => 10,
        Statistics => 11, About => 12, Unknown => -1
    }
}
export fn process_table(id: i64) -> bool {
    match page_at(id) { Processes, Details => true, _ => false }
}
export fn is_report(id: i64) -> bool {
    match page_at(id) { Statistics, About => true, _ => false }
}
fn page_name(id: i64) -> u8[:] {
    match page_at(id) {
        Processes => "Processes", Performance => "Performance", History => "App history",
        Startup => "Startup", Users => "Users", Details => "Details", Services => "Services",
        Network => "Network", SystemInfo => "System info", Events => "Event log", Settings => "Settings",
        Statistics => "Statistics", About => "About", Unknown => ""
    }
}
