// SPDX-License-Identifier: GPL-3.0-only
// Process view data and the remaining Windows data sources.
static int eventOffset = 0, eventKind;
static const W *logNames[] = {L"System", L"Application"};
static const W *stateSvc[] = {L"Unknown", L"Stopped",  L"Starting", L"Stopping",
                              L"Running", L"Resuming", L"Pausing",  L"Paused"};
static W *graphNames[] = {L"Block", L"Braille", L"ASCII"};
static W iniName[128] = L"Carbon";

static int pageRows(void) {
    return max(1, Ht - 6);
}
static void clampView(void) {
    int visible = pageRows();
    cur = CLAMP(cur, 0, max(nv - 1, 0));
    top = CLAMP(top, 0, max(0, nv - visible));
}
static void reveal(void) {
    clampView();
    if (top > cur)
        top = cur;
    if (cur >= top + pageRows())
        top = cur - pageRows() + 1;
    Row *r = selected();
    keySel = r ? r->key : 0;
}
static bool matches(Row *r) {
    if (!query[0])
        return true;
    if (r->pid) {
        W pid[30];
        fmt(pid, L"%lu", r->pid);
        if (wcsstr(pid, query))
            return true;
    }
    each (i, ncol)
        if (FindStringOrdinal(FIND_FROMSTART, value(r, i), -1, query, -1, TRUE) >= 0)
            return true;
    return false;
}
static int pulseOf(Process *p) {
    if (!highlights)
        return 0;
    return p->arrivedUntil > now ? 1 : p->burstUntil > now ? 2 : 0;
}
static void processData(void) {
    if (!page)
        columns("Name|Status|CPU|Memory|Disk|Network|GPU|GPU engine|Power usage|Power usage trend", 31, 16,
                9, 13, 12, 12, 9, 20, 16, 22);
    else
        columns("Name|PID|CPU|Working set|Uptime|Threads|Priority|I/O read|I/O write|Parent PID|GPU|Path",
                32, 10, 9, 15, 17, 11, 15, 15, 15, 14, 10, 85);
    bool grouped = page == 0 && sortcol == 0;
    int root[MAXR] = {0}, members[MAXR] = {0}, family[MAXR];
    each (i, count) {
        Process *p = &pr[i];
        int group = p->window ? 0 : p->group;
        if (grouped) {
            int j = i;
            for (int l = 0; l < 64; l++) {
                int k = findProc(pr[j].ppid);
                if (k < 0 || k == j || pr[k].start > pr[j].start || _wcsicmp(pr[k].name, p->name))
                    break;
                j = k;
            }
            root[i] = j;
            members[j]++;
        }
        family[i] = -1;
        Row *r = appendRow(p->key, p->name);
        r->group = grouped ? group : 0;
        if (page == 0)
            r->val[2] = r->val[4] = r->val[5] = r->val[6] = -1;
        r->ref = i;
        r->flash = pulseOf(p);
        r->pid = p->pid;
        r->pin = has(pins, np, p->key) >= 0;
        if (page == 5)
            printcol(r, 1, p->pid, L"%lu", p->pid);
        else
            cell(r, 1, p->hung ? L"Not responding" : !p->handle || !p->start ? L"Restricted" : L"");
        if (p->cpu >= 0)
            printcol(r, 2, p->cpu, L"%.1f%%", p->cpu);
        else
            cell(r, 2, p->start ? L"…" : NA);
        double bytes = p->mem;
        if (page == 5 && p->handle) {
            PROCESS_MEMORY_COUNTERS info = {sizeof(info)};
            if (GetProcessMemoryInfo(p->handle, &info, sizeof(info)))
                bytes = info.WorkingSetSize;
        }
        bytescol(r, 3, bytes, false);
        if (page == 0) {
            if (ownedSession && rates[i].key == p->key) {
                bytescol(r, 4, rates[i].diskRate, true);
                bytescol(r, 5, rates[i].netRate, true);
            } else {
                cell(r, 4, NA);
                cell(r, 5, NA);
            }
            if (p->gpu >= 0)
                printcol(r, 6, p->gpu, L"%.1f%%", p->gpu);
            else
                cell(r, 6, NA);
            cell(r, 7, p->engine[0] ? p->engine : NA);
            cell(r, 8, NA);
            cell(r, 9, NA);
        } else {
            W life[42];
            I age = age_seconds(p->start, wallClock);
            lifetime(life, N(life), age);
            r->val[4] = (double)age;
            cell(r, 4, life);
            printcol(r, 5, p->threads, L"%lu", p->threads);
            DWORD c = p->handle ? GetPriorityClass(p->handle) : 0;
            cell(r, 6,
                 c == NORMAL_PRIORITY_CLASS         ? L"Normal"
                 : c == IDLE_PRIORITY_CLASS         ? L"Low"
                 : c == ABOVE_NORMAL_PRIORITY_CLASS ? L"Above normal"
                 : c == BELOW_NORMAL_PRIORITY_CLASS ? L"Below normal"
                 : c == HIGH_PRIORITY_CLASS         ? L"High"
                 : c == REALTIME_PRIORITY_CLASS     ? L"Realtime"
                                                    : NA);
            bytescol(r, 7, p->read, true);
            bytescol(r, 8, p->write, true);
            printcol(r, 9, p->ppid, L"%lu", p->ppid);
            if (p->gpu >= 0)
                printcol(r, 10, p->gpu, L"%.1f%%", p->gpu);
            else
                cell(r, 10, NA);
            W path[1024];
            DWORD z = N(path);
            cell(r, 11, p->handle && QueryFullProcessImageNameW(p->handle, 0, path, &z) ? path : NA);
        }
        r->show = matches(r);
    }
    if (!grouped)
        return;
    each (i, count)
        if (members[i] > 1 && nrows < MAXR) {
            Process *p = &pr[i];
            W s[300];
            fmt(s, L"%ls (%d)", p->name, members[i]);
            family[i] = nrows;
            Row *r = appendRow(p->key ^ 0x8000000000000000ULL, s);
            r->group = rows[i].group;
            r->child = -1;
            r->ref = i;
            r->pid = p->pid;
            double cpu = 0, ws = 0, gpu = 0, io = -1, net = -1;
            bool cpuOK = false, memOK = false, gpuOK = false;
            bool open = has(collapsed, ncollapsed, r->key) >= 0 || *query;
            r->show = false;
            each (j, count)
                if (root[j] == i) {
                    Row *c = &rows[j];
                    r->show |= c->show;
                    if (!open)
                        r->flash = max(r->flash, c->flash);
                    r->pin |= c->pin;
                    r->group = min(r->group, c->group);
                    if (pr[j].cpu >= 0) {
                        cpu += pr[j].cpu;
                        cpuOK = true;
                    }
                    if (pr[j].mem >= 0) {
                        ws += pr[j].mem;
                        memOK = true;
                    }
                    if (pr[j].gpu >= 0) {
                        gpu = max(pr[j].gpu, gpu);
                        gpuOK = true;
                    }
                    if (ownedSession && rates[j].key == pr[j].key && rates[j].diskRate >= 0) {
                        io = max(io, 0.) + rates[j].diskRate;
                        net = max(0., net) + rates[j].netRate;
                    }
                    c->child = 1;
                    c->family = family[i];
                    c->show &= open;
                }
            each (j, count)
                if (root[j] == i) {
                    rows[j].group = r->group;
                    rows[j].pin = r->pin;
                }
            for (int c = 2; c <= 9; c++)
                cell(r, c, NA);
            if (io >= 0) {
                bytescol(r, 4, io, true);
                bytescol(r, 5, net, true);
            }
            if (cpuOK)
                printcol(r, 2, cpu, L"%.1f%%", cpu);
            if (memOK)
                bytescol(r, 3, ws, false);
            if (gpuOK)
                printcol(r, 6, gpu, L"%.1f%%", gpu);
        }
    memset(ngroup, 0, sizeof(ngroup));
    each (i, nrows)
        if (rows[i].show && rows[i].child < 1)
            ngroup[rows[i].group]++;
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
static void startupStatus(Row *r) {
    int s = readStatus(r->ref, value(r, 0));
    r->val[1] = s;
    cell(r, 1, s == 1 ? L"Enabled" : s == -1 ? L"Disabled" : L"Registered");
}
static void startupData(void) {
    columns("Startup item|Status|Scope|Command", 32, 14, 20, 110);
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
            r->ref = k;
            startupStatus(r);
            cell(r, 2, k == 2 ? L"Machine (32-bit)" : k ? L"Machine" : L"User");
            cell(r, 3, cmd);
        }
        RegCloseKey(h);
    }
    each (k, 2) {
        W path2[MAX_PATH], pat[400];
        if (FAILED(SHGetFolderPathW(NULL, k ? CSIDL_COMMON_STARTUP : CSIDL_STARTUP, NULL,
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
            r->ref = 3 + k;
            startupStatus(r);
            cell(r, 2, k ? L"All users folder" : L"User folder");
            printcol(r, 3, 0, L"%ls\\%ls", path2, data.cFileName);
        } while (FindNextFileW(h, &data));
        FindClose(h);
    }
    copy(emptymessage, L"No startup apps found.");
}
static void connections(void) {
    columns("Process|PID|Protocol|Local endpoint|Remote endpoint|State", 32, 9, 11, 29, 30, 16);
    const W *states[] = {L"-",           L"Closed",     L"Listening",  L"SYN sent",   L"SYN recv",
                         L"Established", L"FIN wait 1", L"FIN wait 2", L"Close wait", L"Closing",
                         L"Last ACK",    L"Time wait",  L"Delete"};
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
            Row *row = appendRow(uid(remote, uid(local, pid * 4 + t)), a >= 0 ? pr[a].name : L"System");
            row->pid = pid;
            printcol(row, 1, pid, L"%lu", pid);
            cell(row, 2, t == 0 ? L"TCP4" : t == 1 ? L"TCP6" : t == 2 ? L"UDP4" : L"UDP6");
            cell(row, 3, local);
            cell(row, 4, remote);
            cell(row, 5, states[min(12u, state)]);
        }
        free(buf);
    }
}
static void services(void) {
    columns("Service|Status|PID|Display name", 32, 14, 10, 80);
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
                r->ref = (int)z->ServiceStatusProcess.dwCurrentState;
                cell(r, 1, stateSvc[CLAMP(r->ref, 0, 7)]);
                r->pid = z->ServiceStatusProcess.dwProcessId;
                if (r->pid)
                    printcol(r, 2, r->pid, L"%lu", r->pid);
                cell(r, 3, z->lpDisplayName);
            }
            if (ok || !n)
                break;
        } while (resume);
    free(data);
    CloseServiceHandle(sc);
}
static void users(void) {
    columns("User|Session|State|Processes|CPU|Memory|Station", 32, 11, 16, 13, 10, 16, 24);
    WTS_SESSION_INFOW *sessions = NULL;
    DWORD n = 0;
    if (!WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &sessions, &n))
        return;
    each (i, n) {
        W *name = NULL;
        DWORD b = 0, s = sessions[i].SessionId;
        WTSQuerySessionInformationW(NULL, s, WTSUserName, &name, &b);
        Row *r = appendRow((U)s + 1, name && *name ? name : L"System");
        if (name)
            WTSFreeMemory(name);
        printcol(r, 1, s, L"%lu", s);
        cell(r, 2,
             sessions[i].State == WTSActive         ? L"Active"
             : sessions[i].State == WTSDisconnected ? L"Disconnected"
                                                    : L"Other");
        double cpu = 0, m = 0;
        int num = 0;
        each (j, count) {
            DWORD k;
            if (ProcessIdToSessionId(pr[j].pid, &k) && k == s) {
                num++;
                cpu += max(0., pr[j].cpu);
                m += max(0., pr[j].mem);
            }
        }
        printcol(r, 3, num, L"%d", num);
        printcol(r, 4, cpu, L"%.1f%%", cpu);
        bytescol(r, 5, m, false);
        cell(r, 6, sessions[i].pWinStationName);
    }
    WTSFreeMemory(sessions);
}
static int eventLevel, eventHours;
static void events(void) {
    columns("Time (local)|Level|Event ID|Source|Log", 30, 14, 12, 50, 22);
    W filter[200];
    fmt(filter, L"*[System[%ls%ls%ls]]",
        eventLevel == 1   ? L"Level<=2"
        : eventLevel == 2 ? L"Level=3"
                          : L"Level>=0",
        eventHours ? L" and TimeCreated[timediff(@SystemTime) <= " : L"",
        eventHours == 1 ? L"3600000]"
        : eventHours    ? L"86400000]"
                        : L"");
    EVT_HANDLE result =
        EvtQuery(NULL, logNames[eventKind], filter, EvtQueryChannelPath | EvtQueryReverseDirection);
    if (!result) {
        copy(emptymessage, L"Event log unavailable.");
        return;
    }
    if (eventOffset)
        EvtSeek(result, eventOffset, NULL, 0, EvtSeekRelativeToFirst);
    EVT_HANDLE context = EvtCreateRenderContext(0, NULL, EvtRenderContextSystem), ev[50];
    DWORD n = 0;
    if (context && EvtNext(result, 50, ev, 200, 0, &n)) {
        each (i, n) {
            DWORD bytes = 0, props = 0;
            EVT_VARIANT data[256];
            if (EvtRender(context, ev[i], EvtRenderEventValues, sizeof(data), data, &bytes, &props)) {
                FILETIME ft, loc;
                SYSTEMTIME ts = {0};
                memcpy(&ft, &data[EvtSystemTimeCreated].FileTimeVal, 8);
                FileTimeToLocalFileTime(&ft, &loc);
                FileTimeToSystemTime(&loc, &ts);
                W date[48];
                fmt(date, L"%04d-%02d-%02d  %02d:%02d:%02d", ts.wYear, ts.wMonth, ts.wDay, ts.wHour,
                    ts.wMinute, ts.wSecond);
                Row *r = appendRow(data[EvtSystemEventRecordId].UInt64Val, date);
                r->val[0] = (double)r->key;
                int l = data[EvtSystemLevel].ByteVal;
                cell(r, 1, l == 1 ? L"Critical" : l == 2 ? L"Error" : l == 3 ? L"Warning" : L"Information");
                printcol(r, 2, data[EvtSystemEventID].UInt16Val, L"%u", data[EvtSystemEventID].UInt16Val);
                cell(r, 3, data[EvtSystemProviderName].StringVal);
                cell(r, 4, logNames[eventKind]);
            }
            EvtClose(ev[i]);
        }
    }
    if (context)
        EvtClose(context);
    EvtClose(result);
}
static void settings(void) {
    columns("Setting|Value|Action or shortcut", 26, 22, 36);
    W buf[60];
    info(L"Theme", iniName);
    info(L"Typeface", resolvedFace);
    fmt(buf, L"%d px", fontSize);
    info(L"Font size", buf);
    info(L"Graph style", graphNames[graphmode]);
    fmt(buf, L"%d seconds", span);
    info(L"History window", buf);
    info(L"Resource heatmap", heat ? L"On" : L"Off");
    info(L"Auto freeze", autoFreeze ? L"On" : L"Off");
    info(L"Process highlights", highlights ? L"On" : L"Off");
    info(L"Adaptive refresh", adaptive ? L"On" : L"Off");
    info(L"Process disk / net", ownedSession ? L"ETW active" : L"Off");
    info(L"Open portable folder", L"Explorer");
    info(L"Restore defaults", L"Carbon");
    info(L"Save settings", L"config.ini");
    const int actions[] = {0, 9, 3, 1, 2, 4, 10, 11, 12, 8, 7, 6, 5};
    each (row, nrows) {
        int i = actions[row];
        rows[row].ref = i;
        cell(rows + row, 2,
             i == 0    ? L"Ctrl+T  Next theme"
             : i == 3  ? L"Ctrl +/-  Zoom    Ctrl+0  Reset"
             : i == 1  ? L"Next style"
             : i == 2  ? L"Next time range"
             : i == 4  ? L"Toggle cell colors"
             : i == 5  ? L"Next to Taskmgr++.exe"
             : i == 6  ? L"Preview defaults"
             : i == 7  ? L"Show files"
             : i == 10 ? L"Hold row order during input"
             : i == 11 ? L"+ New    - Exited    ! Spike"
             : i == 12 ? L"250 ms / 1 s / 2 s / 5 s"
             : i == 9  ? (faceIndex ? L"Next font" : L"Auto    /    Next font")
                       : L"Session only    /    May need admin");
    }
}
static void tabdata(void) {
    nrows = 0;
    used = 1;
    copy(emptymessage, L"No matches");
    switch (page) {
    case 0:
    case 5:
        processData();
        MEMSTEP("processData");
        break;
    case 1:
        columns("Hardware", 30);
        break;
    case 2:
        columns("App (since launch)|Running|CPU time|Peak RAM*|I/O read|I/O write", 32, 11, 14, 14, 15, 15);
        each (i, nu) {
            Usage *a = usage + i;
            Row *r = appendRow(i + 1, a->name);
            printcol(r, 1, a->running, L"%d", a->running);
            printcol(r, 2, (double)a->ticks, L"%.2f s", a->ticks / 1e7);
            bytescol(r, 3, a->peak, false);
            bytescol(r, 4, a->rd, false);
            bytescol(r, 5, a->wr, false);
        }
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
        columns("System|Value", 32, 84);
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
        columns("Taskmgr++", 30);
        break;
    case 10:
        settings();
        break;
    }
    if (page != 0 && page != 5)
        each (i, nrows)
            rows[i].show = matches(rows + i);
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
    Row *r = rows + i;
    switch (c) {
    case 0:
        return r->show;
    case 1:
        return r->group;
    case 2:
        return r->pin;
    case 3:
        return r->family;
    case 5:
        // Keep unavailable readings below measured zero in either sort direction.
        return sortcol >= 2 && sortcol <= 6 && r->val[sortcol] < 0;
    default:
        return r->child;
    }
}
gs_i64 compare_field(gs_i64 a, gs_i64 b, gs_i64 c) {
    if (page == 10 || page == 8)
        return a - b;
    if (rows[a].val[c] != rows[b].val[c])
        return rows[a].val[c] < rows[b].val[c] ? -1 : 1;
    return _wcsicmp(value(rows + a, c), value(rows + b, c));
}
void add_view(gs_i64 idx) {
    if (nv < N(views))
        views[nv++] = (int)idx;
}
// Negative IDs -1..-3 describe headers, -100 is a frozen placeholder,
// lower values are temporary, inert exits. None can resolve to a live Row.
static int exitIndex(int id) {
    return id <= -101 && id >= -100 - N(exits) ? -101 - id : -1;
}
static void captureOrder(void) {
    frozenN = nv;
    each (i, nv) {
        int id = viewRow(i), dead = exitIndex(id);
        if (at(i))
            frozenKeys[i] = at(i)->key;
        else if (dead >= 0)
            frozenKeys[i] = exits[dead].key;
        else if (id >= -3)
            frozenKeys[i] = UINT64_MAX + 1 + (U)id;
        else
            frozenKeys[i] = 0;
    }
}
static void interact(U t) {
    if (!autoFreeze || freeze || !orderedPage() || mini || hidden || !nv)
        return;
    if (!holdUntil)
        captureOrder();
    holdUntil = t + 1500;
    changed = true;
}
static void releaseHold(void) {
    if (holdUntil) {
        holdUntil = 0;
        needView = true;
        changed = true;
    }
}
static void expireHold(U t, bool busy) {
    if (holdUntil && t >= holdUntil && !busy)
        releaseHold();
}
static void retireOldRows(void) {
    each (i, N(exits))
        if (exits[i].until && now >= exits[i].until) {
            exits[i] = (ExitRow){0};
            needView = changed = true;
        }
}
static int lockedRow(U key, int mask) {
    if (key >= UINT64_MAX - 2)
        return -1 - (int)(UINT64_MAX - key);
    int i = (int)((key ^ (key >> 32)) & mask);
    while (orderMap[i]) {
        int r = orderMap[i] - 1;
        if (rows[r].key == key)
            return r;
        i = (i + 1) & mask;
    }
    if (key)
        each (j, N(exits))
            if (exits[j].key == key && exits[j].until > now)
                return -101 - j;
    return -100;
}
static void rebuildView(void) {
    nv = 0;
    if (orderLocked()) {
        int slots = 16;
        while (slots < 2 * nrows)
            slots *= 2;
        memset(orderMap, 0, slots * sizeof(orderMap[0]));
        int mask = slots - 1;
        each (r, nrows) {
            U key = rows[r].key;
            int i = (int)((key ^ (key >> 32)) & mask);
            while (orderMap[i])
                i = (i + 1) & mask;
            orderMap[i] = r + 1;
        }
        each (i, frozenN)
            add_view(lockedRow(frozenKeys[i], mask));
    } else {
        make_view(nrows, page, sortcol, desc, *query ? 0 : folds);
        if (orderedPage() && highlights)
            each (j, N(exits)) {
                ExitRow *x = &exits[j];
                if (x->until <= now || nv >= N(views) || procByKey(x->key))
                    continue;
                int atIndex = min(nv, x->position);
                memmove(&views[atIndex + 1], &views[atIndex], (nv - atIndex) * sizeof(views[0]));
                views[atIndex] = -101 - j;
                nv++;
            }
    }
    bool lost = false;
    if (keySel) {
        bool found = false;
        each (i, nv)
            if (at(i) && at(i)->key == keySel) {
                cur = i;
                found = true;
                break;
            }
        if (!found) {
            lost = true;
            cur = -1;
        }
    }
    clampView();
    if (lost)
        cur = -1;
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
    each (i, nrows) {
        Row *r = rows + i;
        if (r->child < 0)
            r->val[2] = -1;
    }
    each (i, count) {
        Row *r = rows + i;
        r->flash = pulseOf(&pr[i]);
        r->val[2] = pr[i].cpu;
        if (r->child > 0 && pr[i].cpu >= 0) {
            Row *parent = rows + r->family;
            parent->val[2] = max(parent->val[2], 0.) + pr[i].cpu;
        }
    }
    each (i, nrows) {
        if (rows[i].val[2] >= 0)
            printcol(&rows[i], 2, rows[i].val[2], L"%.1f%%", rows[i].val[2]);
    }
    if (sortcol == 2 || needView)
        rebuildView();
}
static void pageTo(int p) {
    if (p < 0 || p >= PAGE_COUNT)
        return;
    page = p;
    if (p == 1)
        havePerformance = GetPerformanceInfo(&perfinfo, sizeof(perfinfo)) != 0;
    if (onReport())
        enterReport();
    detail = -1;
    panel = 0;
    unlockOrder();
    clearExits();
    nm = 0;
    first = 1;
    query[0] = 0;
    top = cur = sortcol = 0;
    desc = p == 9;
    keySel = 0;
    eventOffset = 0;
    noticeEnd = 0;
    buildRows();
    if (page == 0 && nv > 1)
        cur = 1;
    reveal();
}
