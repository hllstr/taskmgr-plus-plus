// SPDX-License-Identifier: GPL-3.0-only
// Process view data and the remaining Windows data sources.
static int eventOffset = 0, eventKind;
static const W *logNames[] = {L"System", L"Application"};
static W *graphNames[] = {L"Block", L"Braille", L"ASCII"};
static W iniName[128] = L"Carbon";

static int pageRows(void) {
    return max(1, Ht - 6);
}
static void positionView(bool showSelection) {
    Viewport_g v = viewport(cur, top, nv, pageRows(), showSelection);
    cur = v.cursor_g;
    top = v.top_g;
}
static void clampView(void) {
    positionView(false);
}
static void reveal(void) {
    positionView(true);
    Row *r = selected();
    keySel = r ? r->key : 0;
}
uint8_t same_image(gs_i32 a, gs_i32 b) {
    return !_wcsicmp(processName(pr + a), processName(pr + b));
}
gs_i32 compare_text(gs_i32 a, gs_i32 b) {
    return _wcsicmp(arena + a, arena + b);
}
uint8_t contains_text(gs_i32 offset) {
    return FindStringOrdinal(FIND_FROMSTART, arena + offset, -1, query, -1, TRUE) >= 0;
}
uint8_t contains_pid(gs_u32 id) {
    W pid[30];
    fmt(pid, L"%u", id);
    return wcsstr(pid, query) != NULL;
}
#ifdef QA
static int pulseOf(Process *p) {
    return pulse(highlights, now, p->arrivedUntil, p->burstUntil);
}
#endif
// UTF-16 storage and formatting primitives. Returned offsets remain valid
// across arena growth and are discarded when the next page is built.
static void decodeText(W *buffer, int size, sl_u8 input) {
    int n = MultiByteToWideChar(CP_UTF8, 0, (LPCCH)input.data, (int)input.len, buffer, size - 1);
    buffer[n] = 0;
}
gs_i32 store_utf8(sl_u8 input) {
    W buf[128];
    decodeText(buf, N(buf), input);
    return put(buf);
}
gs_i32 format_number(gs_u32 value) {
    W buf[30];
    fmt(buf, L"%u", value);
    return put(buf);
}
gs_i32 format_percent(gs_f64 value) {
    W buf[48];
    fmt(buf, L"%.1f%%", value);
    return put(buf);
}
gs_i32 format_bytes(gs_f64 value, uint8_t rate) {
    W buf[48];
    human(buf, N(buf), value, rate);
    return put(buf);
}
gs_i32 format_time(gs_i64 age) {
    W buf[42];
    lifetime(buf, N(buf), age);
    return put(buf);
}
gs_i32 process_name(gs_i32 index, gs_i32 members) {
    if (!members)
        return put(processName(pr + index));
    W buf[300];
    fmt(buf, L"%ls (%d)", processName(pr + index), members);
    return put(buf);
}
gs_i32 engine_name(gs_i32 index) {
    return put(pr[index].engine);
}
gs_f64 working_set(gs_i32 index, gs_f64 fallback) {
    HANDLE h = pr[index].handle;
    PROCESS_MEMORY_COUNTERS stats = {sizeof(stats)};
    return h && GetProcessMemoryInfo(h, &stats, sizeof(stats)) ? stats.WorkingSetSize : fallback;
}
gs_i32 priority_name(gs_i32 index) {
    HANDLE h = pr[index].handle;
    DWORD c = h ? GetPriorityClass(h) : 0;
    return put(c == NORMAL_PRIORITY_CLASS         ? L"Normal"
               : c == IDLE_PRIORITY_CLASS         ? L"Low"
               : c == ABOVE_NORMAL_PRIORITY_CLASS ? L"Above normal"
               : c == BELOW_NORMAL_PRIORITY_CLASS ? L"Below normal"
               : c == HIGH_PRIORITY_CLASS         ? L"High"
               : c == REALTIME_PRIORITY_CLASS     ? L"Realtime"
                                                  : NA);
}
gs_i32 process_path(gs_i32 index) {
    HANDLE h = pr[index].handle;
    W path[1024];
    DWORD size = N(path);
    return put(h && QueryFullProcessImageNameW(h, 0, path, &size) ? path : NA);
}
static void processData(void) {
    bool grouped = !page && !sortcol;
    // Each header needs at least two members. Commit address space lazily.
    int bound = grouped ? min(MAXR, count + count / 2) : count;
    while (rowsHigh < bound) {
        growTable(rows, rowsHigh, sizeof(*rows));
        rowsHigh += 128;
    }
    process_rows(SAMPLES, SLICE(Record, rows, count), SLICE(Traffic, rates, ownedSession ? count : 0),
                 page == 5, wallClock);
    nrows = assemble(SAMPLES, SLICE(Record, rows, bound), KEYS(pins, np), KEYS(collapsed, ncollapsed),
                     INTS(ngroup, N(ngroup)), now, highlights, grouped, *query != 0, ncol);
}
// Read only known Win10 startup status records. Do not create/replace Run
// commands. An unknown format is delegated to the Windows Settings UI.
static HKEY startupHive(int type) {
    return type == 0 || type == 3 ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
}
static const W *approvalKey(int type) {
    if (type == 2)
        return L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run32";
    if (type >= 3)
        return L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\StartupFolder";
    return L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
}
static int readStatus(int type, const W *name) {
    DWORD record[3], size = sizeof(record);
    LONG res =
        RegGetValueW(startupHive(type), approvalKey(type), name, RRF_RT_REG_BINARY, NULL, record, &size);
    if (res || size != 12 || (record[0] != 2 && record[0] != 3))
        return 0;
    return record[0] == 2 ? 1 : -1;
}
static void startupData(void) {
    const W *path = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    each (k, 3) {
        HKEY h, base = k ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
        if (RegOpenKeyExW(base, path, 0, KEY_READ | (k == 2 ? KEY_WOW64_32KEY : KEY_WOW64_64KEY), &h))
            continue;
        for (DWORD i = 0;; i++) {
            W name[512], cmd[4096];
            DWORD x = N(name), b = sizeof(cmd) - 2, ty;
            LONG res = RegEnumValueW(h, i, name, &x, NULL, &ty, (BYTE *)cmd, &b);
            if (res == ERROR_NO_MORE_ITEMS)
                break;
            if (res != ERROR_SUCCESS || !x || (ty != REG_SZ && ty != REG_EXPAND_SZ))
                continue;
            cmd[b / 2] = 0;
            Row *r = appendRow(uid(name, 3 + k), name);
            startup_row((Record_g *)r, k, readStatus(k, name));
            cell(r, 3, cmd);
        }
        RegCloseKey(h);
    }
    if (shellApi()) {
        each (k, 2) {
            W path2[MAX_PATH], pat[400];
            if (FAILED(api_SHGetFolderPathW(NULL, k ? CSIDL_COMMON_STARTUP : CSIDL_STARTUP, NULL,
                                        SHGFP_TYPE_CURRENT, path2)))
                continue;
            fmt(pat, L"%ls\\*", path2);
            WIN32_FIND_DATAW data;
            HANDLE h = FindFirstFileW(pat, &data);
            if (h == INVALID_HANDLE_VALUE)
                continue;
            do {
                if ((data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN)) ||
                    !_wcsicmp(data.cFileName, L"desktop.ini"))
                    continue;
                Row *r = appendRow(uid(data.cFileName, 20 + k), data.cFileName);
                startup_row((Record_g *)r, 3 + k, readStatus(3 + k, data.cFileName));
                printcol(r, 3, 0, L"%ls\\%ls", path2, data.cFileName);
            } while (FindNextFileW(h, &data));
            FindClose(h);
        }
    }
    copy(emptymessage, L"No startup apps found.");
}
static void connections(void) {
    each (t, 4) {
        bool tcp = t < 2, v6 = t % 2;
        int af = v6 ? AF_INET6 : AF_INET;
        DWORD n = 0;
        void *buf = NULL;
        DWORD e = 0;
        each (attempt, 3) {
            e = tcp ? GetExtendedTcpTable(buf, &n, TRUE, af, TCP_TABLE_OWNER_PID_ALL, 0)
                    : GetExtendedUdpTable(buf, &n, TRUE, af, UDP_TABLE_OWNER_PID, 0);
            if (e != ERROR_INSUFFICIENT_BUFFER)
                break;
            free(buf);
            buf = malloc(n);
            if (!buf)
                break;
        }
        if (e || !buf) {
            free(buf);
            continue;
        }
        each (i, *(DWORD *)buf) {
            DWORD pid, state = 0, lp, rp = 0;
            void *l, *r = NULL;
            if (t == 0) {
                MIB_TCPROW_OWNER_PID *a = &((MIB_TCPTABLE_OWNER_PID *)buf)->table[i];
                pid = a->dwOwningPid;
                lp = a->dwLocalPort;
                rp = a->dwRemotePort;
                state = a->dwState;
                l = &a->dwLocalAddr;
                r = &a->dwRemoteAddr;
            } else if (t == 1) {
                MIB_TCP6ROW_OWNER_PID *a = &((MIB_TCP6TABLE_OWNER_PID *)buf)->table[i];
                pid = a->dwOwningPid;
                lp = a->dwLocalPort;
                rp = a->dwRemotePort;
                state = a->dwState;
                l = a->ucLocalAddr;
                r = a->ucRemoteAddr;
            } else if (t == 2) {
                MIB_UDPROW_OWNER_PID *a = &((MIB_UDPTABLE_OWNER_PID *)buf)->table[i];
                pid = a->dwOwningPid;
                lp = a->dwLocalPort;
                l = &a->dwLocalAddr;
            } else {
                MIB_UDP6ROW_OWNER_PID *a = &((MIB_UDP6TABLE_OWNER_PID *)buf)->table[i];
                pid = a->dwOwningPid;
                lp = a->dwLocalPort;
                l = a->ucLocalAddr;
            }
            int a = findProc(pid);
            W local[96] = {0}, remote[96] = {0}, addr[64] = {0};
            InetNtopW(af, l, addr, N(addr));
            fmt(local, v6 ? L"[%ls]:%u" : L"%ls:%u", addr, ntohs((USHORT)lp));
            if (tcp && state != 2) {
                InetNtopW(af, r, addr, N(addr));
                fmt(remote, v6 ? L"[%ls]:%u" : L"%ls:%u", addr, ntohs((USHORT)rp));
            }
            Row *row = appendRow(uid(remote, uid(local, pid * 4 + t)), a >= 0 ? processName(pr + a) : L"System");
            connection_row((Record_g *)row, pid, t, state);
            cell(row, 3, local);
            cell(row, 4, remote);
        }
        free(buf);
    }
}
static void services(void) {
    SC_HANDLE sc = OpenSCManagerW(NULL, NULL, SC_MANAGER_ENUMERATE_SERVICE);
    if (!sc) {
        copy(emptymessage, L"Access denied. Services unavailable.");
        return;
    }
    DWORD size = 256 * 1024, n = 0, resume = 0, more = 0;
    ENUM_SERVICE_STATUS_PROCESSW *data = malloc(size);
    if (data)
        do {
            BOOL ok = EnumServicesStatusExW(sc, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL,
                                            (BYTE *)data, size, &more, &n, &resume, NULL);
            if (!ok && GetLastError() != ERROR_MORE_DATA)
                break;
            each (i, n) {
                ENUM_SERVICE_STATUS_PROCESSW *z = data + i;
                Row *r = appendRow(uid(z->lpServiceName, 9), z->lpServiceName);
                service_row((Record_g *)r, z->ServiceStatusProcess.dwCurrentState,
                            z->ServiceStatusProcess.dwProcessId);
                cell(r, 3, z->lpDisplayName);
            }
            if (ok || !n)
                break;
        } while (resume);
    free(data);
    CloseServiceHandle(sc);
}
gs_i64 process_session(gs_u32 pid) {
    DWORD id;
    return ProcessIdToSessionId(pid, &id) ? (gs_i64)id : -1;
}
static void users(void) {
    WTS_SESSION_INFOW *sessions = NULL;
    DWORD n = 0;
    if (!sessionsApi() || !api_WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &sessions, &n))
        return;
    each (i, n) {
        W *name = NULL;
        DWORD b = 0, s = sessions[i].SessionId;
        api_WTSQuerySessionInformationW(NULL, s, WTSUserName, &name, &b);
        Row *r = appendRow((U)s + 1, name && *name ? name : L"System");
        if (name)
            api_WTSFreeMemory(name);
        session_row((Record_g *)r, s, sessions[i].State == WTSActive, sessions[i].State == WTSDisconnected);
        cell(r, 6, sessions[i].pWinStationName);
    }
    api_WTSFreeMemory(sessions);
    session_totals(RECORDS, SAMPLES);
}
static int eventLevel, eventHours;
static void events(void) {
    W filter[200];
    fmt(filter, L"*[System[%ls%ls%ls]]",
        eventLevel == 1   ? L"Level<=2"
        : eventLevel == 2 ? L"Level=3"
                          : L"Level>=0",
        eventHours ? L" and TimeCreated[timediff(@SystemTime) <= " : L"",
        eventHours == 1 ? L"3600000]"
        : eventHours    ? L"86400000]"
                        : L"");
    EVT_HANDLE result = eventApi() ? api_EvtQuery(NULL, logNames[eventKind], filter,
                                                   EvtQueryChannelPath | EvtQueryReverseDirection) : NULL;
    if (!result) {
        copy(emptymessage, L"Event log unavailable.");
        return;
    }
    if (eventOffset)
        api_EvtSeek(result, eventOffset, NULL, 0, EvtSeekRelativeToFirst);
    EVT_HANDLE context = api_EvtCreateRenderContext(0, NULL, EvtRenderContextSystem), ev[50];
    DWORD n = 0;
    if (context && api_EvtNext(result, 50, ev, 200, 0, &n)) {
        each (i, n) {
            DWORD bytes = 0, props = 0;
            EVT_VARIANT data[256];
            if (api_EvtRender(context, ev[i], EvtRenderEventValues, sizeof(data), data, &bytes, &props)) {
                FILETIME ft, loc;
                SYSTEMTIME ts = {0};
                memcpy(&ft, &data[EvtSystemTimeCreated].FileTimeVal, 8);
                FileTimeToLocalFileTime(&ft, &loc);
                FileTimeToSystemTime(&loc, &ts);
                W date[48];
                fmt(date, L"%04d-%02d-%02d  %02d:%02d:%02d", ts.wYear, ts.wMonth, ts.wDay, ts.wHour,
                    ts.wMinute, ts.wSecond);
                Row *r = appendRow(data[EvtSystemEventRecordId].UInt64Val, date);
                event_row((Record_g *)r, data[EvtSystemLevel].ByteVal, data[EvtSystemEventID].UInt16Val);
                cell(r, 3, data[EvtSystemProviderName].StringVal);
                cell(r, 4, logNames[eventKind]);
            }
            api_EvtClose(ev[i]);
        }
    }
    if (context)
        api_EvtClose(context);
    api_EvtClose(result);
}
void table_schema(sl_u8 labels, sl_i32 sizes) {
    W names[600];
    decodeText(names, N(names), labels);
    if (sizes.len > 0 && sizes.len <= N(((Row *)0)->text))
        schema(names, sizes.data, (int)sizes.len);
}
gs_i32 format_seconds(gs_f64 seconds) {
    W value[48];
    fmt(value, L"%.2f s", seconds);
    return put(value);
}
static Preferences_g currentPreferences(void) {
    return (Preferences_g){graphmode, span, fontSize, heat, autoFreeze, highlights, adaptive};
}
void setting_row(gs_i32 option, sl_u8 name, sl_u8 data, sl_u8 hint) {
    W label[64], value[64], shortcut[96];
    decodeText(label, N(label), name);
    decodeText(shortcut, N(shortcut), hint);
    const W *text = value;
    switch (option) {
    case 0: text = iniName; break;
    case 9: text = resolvedFace; break;
    case 1: text = graphNames[graphmode]; break;
    case 2: fmt(value, L"%d seconds", span); break;
    case 3: fmt(value, L"%d px", fontSize); break;
    default: decodeText(value, N(value), data); break;
    }
    Row *r = info(label, text);
    r->ref = option;
    cell(r, 2, shortcut);
}
static void tabdata(void) {
    nrows = 0;
    used = 1;
    copy(emptymessage, L"No matches");
    table_layout(page);
    switch (page) {
    case 0:
    case 5:
        processData();
        MEMSTEP("processData");
        break;
    case 1:
        break;
    case 2:
        each (i, nu)
            appendRow(i + 1, historyName(usage + i));
        history_rows(RECORDS, SLICE(Totals, usage, nu));
        break;
    case 3:
        startupData();
        break;
    case 4:
        users();
        break;
    case 6:
        services();
        break;
    case 7:
        connections();
        break;
    case 8: {
        W s[256];
        fmt(s, L"Windows x64   /   Build %ls", osBuild);
        info(L"Operating system", s);
        info(L"CPU", cpuName);
        fmt(s, L"%lu", sys.dwNumberOfProcessors);
        info(L"Logical processors", s);
        HR(s, ramTotal);
        info(L"Usable physical memory", s);
        info(L"Graphics adapter", display);
        info(L"Uptime", metricval[7]);
        if (cpuZone >= 0) {
            fmt(s, L"%ls    /    ACPI %ls", cpuEstimate(), zonesACPI[cpuZone].name);
            info(L"CPU temp (estimate)", s)->valueTone = temperatureTone(zonesACPI[cpuZone].current);
        } else
            info(L"ACPI thermal zone", metricval[6]);
        info(L"GPU temperature", gpuTemperature());
        each (i, nb) {
            fmt(s, L"Battery pack %d", i + 1);
            info(s, batteryText[i]);
        }
        for (W c = L'A'; c <= L'Z'; c++) {
            W root[] = {c, L':', L'\\', 0};
            if (GetDriveTypeW(root) != DRIVE_FIXED)
                continue;
            ULARGE_INTEGER total, avail;
            if (GetDiskFreeSpaceExW(root, &avail, &total, NULL)) {
                W a[40], b[40];
                HR(a, avail.QuadPart);
                HR(b, total.QuadPart);
                fmt(s, L"%ls available of %ls", a, b);
                info(root, s);
            }
        }
        break;
    }
    case 9:
        events();
        break;
    case STATISTICS:
    case ABOUT:
        break;
    case 10:
        settings_rows(currentPreferences(), faceIndex == 0, ownedSession);
        break;
    }
    if (page != 0 && page != 5 && query[0])
        filter_rows(RECORDS, ncol);
}
gs_i64 prop(gs_i64 i, gs_i64 c) {
    if (i < 0)
        return widths[c];
    if (c >= 10) {
        Row *r = at(i);
        if (!r)
            return viewRow(i) <= -100 ? 4 : 1;
        if (c == 10)
            return has(marks, nm, r->key) >= 0 ? 2 : 0;
        if (!heat || page != 0)
            return 0;
        return (I)(r->val[c - 20] * 1000.);
    }
    return 0;
}
// Negative IDs -1..-3 describe headers, -100 is a frozen placeholder,
// lower values are temporary, inert exits. None can resolve to a live Row.
static int exitIndex(int id) {
    return id <= -101 && id >= -100 - N(exits) ? -101 - id : -1;
}
static void captureOrder(void) {
    frozenN = nv;
    snapshot_order(RECORDS, INTS(views, nv), DEPARTED, KEYS(frozenKeys, nv));
}
static Screen_g screenState(void);
static void interact(U t) {
    Hold_g plan = hold_order(screenState(), t, autoFreeze, hidden || mini, nv);
    if (plan.capture_g)
        captureOrder();
    changed |= holdUntil != plan.until_g;
    holdUntil = plan.until_g;
}
static void releaseHold(void) {
    if (holdUntil) {
        holdUntil = 0;
        needView = true;
        changed = true;
    }
}
static void expireHold(U t, bool busy) {
    if (hold_expired(holdUntil, t, busy))
        releaseHold();
}
static void retireOldRows(void) {
    if (expire_rows(DEPARTED, now))
        needView = changed = true;
}
static void rebuildView(void) {
    TableState_g state = {keySel, now, page, sortcol, *query ? 0 : folds, cur, top,
                          pageRows(), desc != 0, orderLocked(), highlights};
    TableView_g result = make_view(RECORDS, INTS(views, N(views)), DEPARTED,
                                   KEYS(frozenKeys, frozenN), SAMPLES, state);
    nv = result.count_g;
    cur = result.cursor_g;
    top = result.top_g;
    needView = false;
    changed = true;
}
static void buildRows(void) {
    tabdata();
#ifdef HEAP_DIAG
    static const char *const mark[PAGE_COUNT] = {
        "Processes",   "Performance", "App history", "startupData", "users",      "Details", "services",
        "connections", "System info", "events",      "settings",    "Statistics", "About"};
    MEMSTEP(mark[page]);
#endif
    rebuildView();
    MEMSTEP("make_view");
}
// Between discovery ticks, refresh only the CPU column. Leave cached names,
// memory strings, GPU engine labels and the name-sorted index untouched.
static void refreshProcessTimes(void) {
    refresh_cpu(SAMPLES, RECORDS, now, highlights);
    if (sortcol == 2 || needView)
        rebuildView();
}
static Screen_g screenState(void) {
    return (Screen_g){page, panel, detail, sortcol, first, top, cur, keySel, holdUntil,
                      desc != 0, freeze, collapse, refresh, needView};
}
static void applyScreen(Screen_g s) {
    page = s.page_g;
    panel = s.panel_g;
    detail = s.detail_g;
    sortcol = s.column_g;
    first = s.first_g;
    top = s.top_g;
    cur = s.cursor_g;
    keySel = s.selected_g;
    holdUntil = s.hold_g;
    desc = s.descending_g;
    freeze = s.frozen_g;
    collapse = s.sidebar_g;
    refresh = s.refresh_g;
    needView = s.reorder_g;
}
static void pageTo(int p) {
    PageChange_g change = switch_page(screenState(), p, PAGE_COUNT);
    if (!change.valid_g)
        return;
    applyScreen(change.state_g);
    if (change.performance_g)
        havePerformance = GetPerformanceInfo(&perfinfo, sizeof(perfinfo)) != 0;
    if (change.report_g)
        enterReport();
    clearExits();
    nm = 0;
    query[0] = 0;
    eventOffset = 0;
    noticeEnd = 0;
    buildRows();
    cur = initial_cursor(page, nv);
    reveal();
}
