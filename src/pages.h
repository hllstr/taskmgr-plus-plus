// SPDX-License-Identifier: GPL-3.0-only
// Process view data and the remaining Windows data sources.
static int eventOffset = 0, eventKind;
static const W *logNames[] = {L"System", L"Application"};
static W iniName[128] = L"Carbon";

static Words_g nativeText(const W *s) {
    Words_g out = {0};
    if (s)
        lstrcpynW((W *)out.units_g.e, s, N(out.units_g.e));
    return out;
}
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
gs_i32 read_image(gs_i32 index, sl_u16 out) {
    if ((unsigned)index >= (unsigned)count || out.len <= 0)
        return 0;
    lstrcpynW((W *)out.data, processName(pr + index), (int)out.len);
    return (int)wcslen((W *)out.data);
}
gs_f64 working_set(gs_i32 index, gs_f64 fallback) {
    HANDLE h = pr[index].handle;
    PROCESS_MEMORY_COUNTERS stats = {sizeof(stats)};
    return h && GetProcessMemoryInfo(h, &stats, sizeof(stats)) ? stats.WorkingSetSize : fallback;
}
gs_u32 priority_class(gs_i32 index) {
    HANDLE h = pr[index].handle;
    return h ? GetPriorityClass(h) : 0;
}
gs_i32 read_path(gs_i32 index, sl_u16 out) {
    if ((unsigned)index >= (unsigned)count || out.len <= 0)
        return 0;
    HANDLE h = pr[index].handle;
    DWORD size = (DWORD)out.len;
    return h && QueryFullProcessImageNameW(h, 0, (W *)out.data, &size) ? (int)size : 0;
}
static void processData(PagePlan_g plan) {
    int bound = plan.capacity_g;
    while (rowsHigh < bound) {
        growTable(rows, rowsHigh, sizeof(*rows));
        rowsHigh += 128;
    }
    process_rows(SAMPLES, SLICE(Record, rows, count), SLICE(Traffic, rates, ownedSession ? count : 0),
                 plan.details_g, wallClock);
    nrows = assemble(SAMPLES, SLICE(Record, rows, bound), KEYS(pins, np), KEYS(collapsed, ncollapsed),
                     INTS(ngroup, N(ngroup)), now, highlights, plan.grouped_g, *query != 0, ncol);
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
            startup_entry(k, readStatus(k, name), wideSpan(name), wideSpan(cmd));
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
                W command[MAX_PATH * 2 + 2];
                fmt(command, L"%ls\\%ls", path2, data.cFileName);
                startup_entry(3 + k, readStatus(3 + k, data.cFileName), wideSpan(data.cFileName), wideSpan(command));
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
            W local[64] = {0}, remote[64] = {0};
            InetNtopW(af, l, local, N(local));
            if (r)
                InetNtopW(af, r, remote, N(remote));
            network_entry(SAMPLES, pid, t, state, nativeText(local), nativeText(remote),
                          ntohs((USHORT)lp), ntohs((USHORT)rp));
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
                service_entry(wideSpan(z->lpServiceName), wideSpan(z->lpDisplayName),
                              z->ServiceStatusProcess.dwCurrentState, z->ServiceStatusProcess.dwProcessId);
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
        session_entry(wideSpan(name), wideSpan(sessions[i].pWinStationName), s,
                      sessions[i].State == WTSActive, sessions[i].State == WTSDisconnected);
        if (name)
            api_WTSFreeMemory(name);
    }
    api_WTSFreeMemory(sessions);
    session_totals(RECORDS, SAMPLES);
}
static int eventLevel, eventHours;
static void events(void) {
    Words_g filter = log_query(eventLevel, eventHours);
    EVT_HANDLE result = eventApi() ? api_EvtQuery(NULL, logNames[eventKind], (W *)filter.units_g.e,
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
                log_entry(data[EvtSystemEventRecordId].UInt64Val, wideSpan(date), data[EvtSystemLevel].ByteVal,
                          data[EvtSystemEventID].UInt16Val, wideSpan(data[EvtSystemProviderName].StringVal),
                          wideSpan(logNames[eventKind]));
            }
            api_EvtClose(ev[i]);
        }
    }
    if (context)
        api_EvtClose(context);
    api_EvtClose(result);
}
gs_i32 system_name_units(gs_i32 index, sl_u16 out) {
    const W *name = index == -2 ? cpuName : display;
    int n = min((int)out.len, (int)wcslen(name));
    if (n > 0)
        memcpy(out.data, name, n * sizeof(W));
    return n;
}
void table_column(gs_i32 i, sl_u8 title, gs_i32 size) {
    static W labels[MAX_FIELDS][48];
    if ((unsigned)i >= MAX_FIELDS)
        return;
    decodeText(labels[i], N(labels[i]), title);
    cols[i] = labels[i];
    widths[i] = size;
    ncol = i + 1;
}

static Preferences_g currentPreferences(void) {
    return (Preferences_g){graphmode, span, fontSize, heat, autoFreeze, highlights, adaptive};
}

Words_g system_value(gs_i32 index) {
    switch (index) {
    case -4: return nativeText(iniName);
    case -3: return nativeText(resolvedFace);
    case 0: return nativeText(osBuild);
    case 3: return nativeText(metricval[7]);
    case 4: return nativeText(cpuEstimate());
    case 5: return nativeText(cpuZone >= 0 ? zonesACPI[cpuZone].name : NULL);
    case 6: return nativeText(metricval[6]);
    case 7: return nativeText(gpuValue);
    default: return nativeText(NULL);
    }
}


DiskSpace_g system_space(gs_i32 letter) {
    W root[] = {(W)letter, L':', L'\\', 0};
    ULARGE_INTEGER total, avail;
    if (GetDriveTypeW(root) == DRIVE_FIXED && GetDiskFreeSpaceExW(root, &avail, &total, NULL))
        return (DiskSpace_g){total.QuadPart, avail.QuadPart, true};
    return (DiskSpace_g){0};
}
static void tabdata(void) {
    nrows = 0;
    used = 1;
    copy(emptymessage, L"No matches");
    table_layout(page);
    PagePlan_g plan = table_plan(page, sortcol, count, MAXR, *query != 0);
    switch (plan.source_g.tag) {
    case Source_g_Processes_g_k:
        processData(plan);
        MEMSTEP("processData");
        break;
    case Source_g_History_g_k:
        each (i, nu)
            history_entry(i, wideSpan(historyName(usage + i)));
        history_rows(RECORDS, SLICE(Totals, usage, nu));
        break;
    case Source_g_Startup_g_k: startupData(); break;
    case Source_g_Sessions_g_k: users(); break;
    case Source_g_Services_g_k: services(); break;
    case Source_g_Network_g_k: connections(); break;
    case Source_g_System_g_k:
        gpuTemperature();
        system_rows(sys.dwNumberOfProcessors, ramTotal, nb, cpuZone >= 0,
                    cpuZone >= 0 ? zonesACPI[cpuZone].current : -1);
        break;
    case Source_g_Events_g_k: events(); break;
    case Source_g_Settings_g_k: settings_rows(currentPreferences(), faceIndex == 0, ownedSession); break;
    default: break;
    }
    if (plan.filter_g)
        filter_rows(RECORDS, ncol);
}

// Negative IDs -1..-3 describe headers, -100 is a frozen placeholder,
// lower values are temporary, inert exits. None can resolve to a live Row.
#ifdef QA
static int exitIndex(int id) {
    return id <= -101 && id >= -100 - N(exits) ? -101 - id : -1;
}
#endif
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
    trimText();
    int retained = retained_rows(nrows, count, rowsHigh);
    if (retained < rowsHigh && sys.dwPageSize) {
        // VirtualFree rounds its start down. Align upward past any live record.
        size_t pageBytes = sys.dwPageSize;
        size_t begin = ((size_t)retained * sizeof(Row) + pageBytes - 1) / pageBytes * pageBytes;
        size_t end = (size_t)rowsHigh * sizeof(Row);
        if (begin < end && VirtualFree((BYTE *)rows + begin, end - begin, MEM_DECOMMIT))
            rowsHigh = retained;
    }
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
    if (change.tag != PageChange_g_Open_g_k)
        return;
    applyScreen(change.u.v_Open_g.state_g);
    switch (change.u.v_Open_g.prepare_g.tag) {
    case OnEnter_g_Performance_g_k:
        havePerformance = GetPerformanceInfo(&perfinfo, sizeof(perfinfo)) != 0;
        break;
    case OnEnter_g_Report_g_k: enterReport(); break;
    case OnEnter_g_Table_g_k: break;
    }
    clearExits();
    TabLocal_g local = clear_tab((sl_u16){(gs_u16 *)query, N(query)});
    nm = local.marked_g;
    eventOffset = local.event_offset_g;
    noticeEnd = local.notice_until_g;
    buildRows();
    cur = initial_cursor(page, nv);
    reveal();
}
