// SPDX-License-Identifier: GPL-3.0-only
static int cx = 0, cy = 0;
static void config(bool write) {
    if (write) {
        W tmp[680], s[50];
        fmt(tmp, L"%ls.%lu.tmp", cfg, GetCurrentProcessId());
        if (GetFileAttributesW(cfg) != INVALID_FILE_ATTRIBUTES && !CopyFileW(cfg, tmp, FALSE)) {
            failure(L"Save", GetLastError());
            return;
        }
        bool ok = WritePrivateProfileStringW(L"Appearance", L"Theme", iniName, tmp);
        fmt(s, L"%d", fontSize);
        ok &= WritePrivateProfileStringW(L"Appearance", L"Font", s, tmp);
        ok &= WritePrivateProfileStringW(L"Appearance", L"Typeface", faces[faceIndex], tmp);
        fmt(s, L"%d", heat ? 1 : 0);
        ok &= WritePrivateProfileStringW(L"Appearance", L"Heatmap", s, tmp);
        fmt(s, L"%d", graphmode);
        ok &= WritePrivateProfileStringW(L"Graphs", L"Style", s, tmp);
        fmt(s, L"%d", span);
        ok &= WritePrivateProfileStringW(L"Graphs", L"Seconds", s, tmp);
        ok &= WritePrivateProfileStringW(L"Monitoring", L"AutoFreeze", autoFreeze ? L"1" : L"0", tmp);
        ok &= WritePrivateProfileStringW(L"Monitoring", L"Highlights", highlights ? L"1" : L"0", tmp);
        ok &= WritePrivateProfileStringW(L"Monitoring", L"Adaptive", adaptive ? L"1" : L"0", tmp);
        WritePrivateProfileStringW(NULL, NULL, NULL, tmp);
        if (ok && MoveFileExW(tmp, cfg, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            toast(L"Settings saved.");
        else
            failure(L"Could not save config.ini", GetLastError());
        return;
    }
    GetPrivateProfileStringW(L"Appearance", L"Theme", L"Carbon", iniName, N(iniName), cfg);
    W chosen[LF_FACESIZE];
    GetPrivateProfileStringW(L"Appearance", L"Typeface", L"Auto", chosen, N(chosen), cfg);
    faceIndex = 0;
    each (i, N(faces))
        if (!_wcsicmp(faces[i], chosen))
            faceIndex = i;
    fontSize = GetPrivateProfileIntW(L"Appearance", L"Font", 14, cfg);
    autoFreeze = GetPrivateProfileIntW(L"Monitoring", L"AutoFreeze", 1, cfg) != 0;
    highlights = GetPrivateProfileIntW(L"Monitoring", L"Highlights", 1, cfg) != 0;
    adaptive = GetPrivateProfileIntW(L"Monitoring", L"Adaptive", 1, cfg) != 0;
    fontSize = CLAMP(fontSize, 12, 22);
    heat = GetPrivateProfileIntW(L"Appearance", L"Heatmap", 1, cfg) != 0;
    graphmode = GetPrivateProfileIntW(L"Graphs", L"Style", 0, cfg);
    graphmode = CLAMP(graphmode, 0, 2);
    span = GetPrivateProfileIntW(L"Graphs", L"Seconds", 60, cfg);
    span = CLAMP(span, 10, 600);
    colors();
}
static void syncLayout(void) {
    RECT r;
    GetClientRect(win, &r);
    pxw = r.right;
    pxh = r.bottom;
    if (ready && !mini && !hidden && !IsZoomed(win) && !IsIconic(win) && (pxw < 74 * cw || pxh < 17 * ch)) {
        RECT r0;
        GetWindowRect(win, &r0);
        MONITORINFO info = {sizeof(info)};
        if (GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &info)) {
            RECT work = info.rcWork;
            int nw = min(work.right - work.left, max(74 * cw, pxw));
            int nh = min(work.bottom - work.top, max(17 * ch, pxh));
            if (nw > pxw || nh > pxh) {
                SetWindowPos(win, NULL, CLAMP(r0.left, work.left, work.right - nw),
                             CLAMP(r0.top, work.top, work.bottom - nh), nw, nh,
                             SWP_NOACTIVATE | SWP_NOZORDER);
                GetClientRect(win, &r);
                pxw = r.right;
                pxh = r.bottom;
            }
        }
    }
    int w = CLAMP(pxw / cw, 1, 1024), h = CLAMP(pxh / ch, 1, 400);
    if (w != Wd || h != Ht || !front) {
        free(front);
        free(back);
        front = calloc(w * h, sizeof(Glyph));
        back = calloc(w * h, sizeof(Glyph));
        if (!front || !back)
            ExitProcess(8);
        Wd = w;
        Ht = h;
    }
    clampView();
    changed = true;
    InvalidateRect(win, NULL, FALSE);
}
static void changeMini(void) {
    clearPopup();
    if (!mini) {
        if (IsZoomed(win))
            ShowWindow(win, SW_RESTORE);
        GetWindowRect(win, &normalRect);
        mini = true;
        SetWindowPos(win, NULL, 0, 0, 92 * cw, 4 * ch, SWP_NOMOVE | SWP_NOZORDER);
    } else {
        mini = false;
        SetWindowPos(win, NULL, normalRect.left, normalRect.top, normalRect.right - normalRect.left,
                     normalRect.bottom - normalRect.top, SWP_NOZORDER);
    }
    syncLayout();
}
static void choose(void) {
    if (overlay == SEARCH) {
        copy(query, entry);
        top = cur = 0;
        keySel = 0;
        unlockOrder();
        clearExits();
        clearPopup();
        refresh = true;
        return;
    }
    if (overlay == RUN) {
        W path[2048];
        copy(path, entry);
        clearPopup();
        if (path[0])
            shell(path, NULL);
        return;
    }
    findOptions();
    if (!shownOpts)
        return;
    if (overlay == REDUCE_REVIEW) {
        pickReduction(mapOpts[choice]);
        return;
    }
    int i = opts[mapOpts[choice]].id;
    if (overlay == TASK_REVIEW || overlay == TASK_RESULT) {
        chooseTask(i);
        return;
    }
    if (groupCommand(i)) {
        // Transfer the menu snapshot for this one command only.
        GroupSelection saved = groupSelection;
        groupSelection = (GroupSelection){0};
        clearPopup();
        groupSelection = saved;
        actOnGroup(i);
        releaseGroup();
        return;
    }
    clearPopup();
    action(i);
}
static void help(void) {
    startPopup(HELP, L"Help    /    Keyboard shortcuts", -1, -1);
    explain(L"Ctrl+K     Commands          Tab / Shift+Tab  Switch tabs");
    explain(L"F3 or /    Search            Esc       Clear filter or return");
    explain(L"Ctrl+T     Next theme        Ctrl+B    Toggle sidebar");
    explain(L"Ctrl +/-   Zoom              Ctrl+0    Reset zoom");
    explain(L"F5         Refresh           F6        Freeze or resume order");
    explain(L"F8         Mini mode         F10       Quit");
    explain(L"F9         End task          Shift+F9  Force kill");
    explain(L"Space      Mark process      Shift+F10 Context menu");
    explain(L"Ctrl+N     New task          Ctrl+R    Reduce memory");
    explain(L"Enter      Open or expand    Left/Right  Columns");
    explain(L"Processes     + New   - Exited   ! Spike   Esc  Release hold");
    explain(L"Performance   Left/Right  Switch panels   Up/Down  Scroll");
    explain(L"Event log     [ ]  Switch pages    Right-click for filters");
    explain(L"Statistics    M  Map   O  Other   Ctrl+C  Copy   About  L Licenses");
    explain(L"Private RAM samples update only while Statistics is open.");
    explain(L"Session history stays in memory and clears on exit.");
    option(A_DISMISS, L"Close");
}
static void hit(int id, bool twice) {
    changed = true;
    if (overlay) {
        if (id >= 30000) {
            choice = id - 30000;
            choose();
        } else if (id != 991)
            clearPopup();
        return;
    }
    if (id == 1) {
        ShowWindow(win, SW_MINIMIZE);
        return;
    }
    if (id == 2) {
        if (mini)
            changeMini();
        ShowWindow(win, IsZoomed(win) ? SW_RESTORE : SW_MAXIMIZE);
        return;
    }
    if (id == 3) {
        PostMessageW(win, WM_CLOSE, 0, 0);
        return;
    }
    if (id == 4) {
        collapse = !collapse;
        return;
    }
    if (id == 60 && page == 1 && detail == 1) {
        action(A_REDUCE);
        return;
    }
    if (page == ABOUT && id == 19) {
        showLicenses();
        return;
    }
    if (id == 16) {
        toggleMap();
        return;
    }
    if (id == 18) {
        toggleOther();
        return;
    }
    if (id == 17) {
        sortMap();
        return;
    }
    if (id == 14) {
        if (page == 1 || page == 8)
            nextGpuTemp = 0;
        if (page == 1 && detail >= 0)
            nextInfo[detail] = 0;
        if (onReport())
            requestSample = true;
        refresh = true;
        return;
    }
    if (onReport() && id == 15) {
        copyReport();
        return;
    }
    if (id == 5) {
        if (page == 1 || page == 10 || onReport()) {
            toast(L"Freeze is for tables.");
            return;
        }
        if (freeze) {
            unlockOrder();
            refresh = true;
        } else {
            if (!holdUntil)
                captureOrder();
            holdUntil = 0;
            freeze = true;
        }
        toast(freeze ? L"Order frozen. Values still update." : L"Live sorting restored.");
        return;
    }
    if (id == 6) {
        changeMini();
        return;
    }
    if (id == 7) {
        if (onReport()) {
            menuOpen(PALETTE, -1, -1);
            return;
        }
        if (page == 1) {
            toast(L"Select a hardware tile.");
            return;
        }
        startPopup(SEARCH, L"Search    /    Text or PID", -1, -1);
        copy(entry, query);
        return;
    }
    if (id == 8 || id == 9) {
        first = CLAMP(first + (id == 9 ? 1 : -1), 1, max(1, ncol - 1));
        return;
    }
    if (id == 10 && page == 1 && detail >= 0) {
        hwScrollTo(cy);
        return;
    }
    if (page == 1 && id == 58) {
        hwScroll(-hwVisible);
        return;
    }
    if (page == 1 && id == 59) {
        hwScroll(hwVisible);
        return;
    }
    if (id == 10) {
        top = (int)((long long)CLAMP(cy - 4, 0, pageRows() - 1) * max(0, nv - pageRows()) /
                    max(1, pageRows() - 1));
        return;
    }
    if (id == 12) {
        menuOpen(PALETTE, -1, -1);
        return;
    }
    if (id == 13) {
        help();
        return;
    }
    if (id >= 20 && id < 20 + PAGE_COUNT) {
        pageTo(id - 20);
        return;
    }
    if (id >= 49 && id <= 57) {
        if (mini)
            changeMini();
        if (page != 1)
            pageTo(1);
        hwOffset = 0;
        detail = id - 50;
        if (detail >= 0)
            panel = detail;
        metricsUI();
        return;
    }
    if (id >= 70 && id < 86) {
        int c = id - 70;
        bool regroup = page == 0 && ((sortcol == 0) != (c == 0));
        desc = c == sortcol ? !desc : (c > 0 && page != 9);
        sortcol = c;
        unlockOrder();
        clearExits();
        needView = true;
        top = cur = 0;
        keySel = 0;
        if (regroup)
            buildRows();
        return;
    }
    if (id >= 1000 && id < 1000 + nv) {
        int prev = cur;
        cur = id - 1000;
        Row *r = selected();
        reveal();
        if (!r) {
            if (viewRow(cur) >= -3 && !freeze && !query[0]) {
                releaseHold();
                clearExits();
                folds ^= 1 << (-viewRow(cur) - 1);
                needView = true;
            }
            return;
        }
        targetKey = r->key;
        if ((page == 0 || page == 5) && r->child >= 0) {
            if (GetKeyState(VK_CONTROL) < 0) {
                action(A_MARK);
                return;
            }
            if (GetKeyState(VK_SHIFT) < 0) {
                for (int i = min(cur, prev); i <= max(cur, prev); i++)
                    if (at(i) && at(i)->child >= 0 && nm < MAXR && has(marks, nm, at(i)->key) < 0)
                        marks[nm++] = at(i)->key;
                return;
            }
        }
        if (r->child < 0) {
            action(A_EXPAND);
            return;
        }
        if (page == 10 || twice)
            hit(11, true);
        return;
    }
    if (id == 11) {
        if (!twice && (page == 0 || page == 5)) {
            endSelection(false);
            return;
        }
        Row *r = selected();
        if (page == 1) {
            hit(50 + panel, false);
            return;
        }
        if (!r) {
            if (cur >= 0 && cur < nv && viewRow(cur) >= -3)
                hit(1000 + cur, false);
            return;
        }
        targetKey = r->key;
        if (r->child < 0) {
            action(A_EXPAND);
            return;
        }
        if (page == 0 || page == 5)
            action(A_PROPS);
        else if (page == 10) {
            setOption(r->ref);
        } else if (page == 3)
            requestStartup(r);
        else if (page == 6 || page == 7 || page == 9)
            menuOpen(MENU, -1, -1);
        else {
            startPopup(PROPERTIES, L"Details", -1, -1);
            each (i, ncol) {
                W s[600];
                fmt(s, L"%-16ls  %.510ls", cols[i], value(r, i));
                explain(s);
            }
            option(A_DISMISS, L"Close");
        }
    }
}
static void inputKey(int k) {
    changed = true;
    bool shift = GetKeyState(VK_SHIFT) < 0, ctrl = GetKeyState(VK_CONTROL) < 0;
    if (overlay) {
        if (k == VK_ESCAPE) {
            clearPopup();
            return;
        }
        if (noteLimit && (k == VK_PRIOR || k == VK_NEXT || k == VK_HOME || k == VK_END ||
                          (no <= 1 && (k == VK_UP || k == VK_DOWN)))) {
            int step = k == VK_HOME    ? -noteLimit
                       : k == VK_END   ? noteLimit
                       : k == VK_PRIOR ? -notePage
                       : k == VK_NEXT  ? notePage
                       : k == VK_UP    ? -1
                                       : 1;
            noteOffset = CLAMP(noteOffset + step, 0, noteLimit);
            return;
        }
        if (overlay == REDUCE_REVIEW && k == VK_SPACE) {
            if (choice >= 2)
                choose();
            return;
        }
        if (k == VK_RETURN) {
            choose();
            return;
        }
        if (k == VK_UP)
            choice--;
        if (k == VK_DOWN)
            choice++;
        if (k == VK_PRIOR)
            choice -= onscreen;
        if (k == VK_NEXT)
            choice += onscreen;
        if (k == VK_HOME)
            choice = 0;
        if (k == VK_END)
            choice = no - 1;
        if (k == VK_BACK && entry[0]) {
            entry[wcslen(entry) - 1] = 0;
            choice = baseopt = 0;
        }
        if (ctrl && k == 'V' && (overlay == SEARCH || overlay == PALETTE || overlay == RUN) &&
            OpenClipboard(win)) {
            HANDLE m = GetClipboardData(CF_UNICODETEXT);
            W *s = m ? GlobalLock(m) : NULL;
            if (s) {
                copy(entry, s);
                entry[wcscspn(entry, L"\n\r")] = 0;
                GlobalUnlock(m);
            }
            CloseClipboard();
        }
        findOptions();
        return;
    }
    if (k == VK_UP || k == VK_DOWN || k == VK_HOME || k == VK_END || k == VK_PRIOR || k == VK_NEXT ||
        k == VK_APPS || k == VK_SPACE || k == VK_RETURN || (k == VK_F10 && shift))
        interact(GetTickCount64());
    if (k == VK_F8 || (k == VK_ESCAPE && mini)) {
        changeMini();
        return;
    }
    if (k == VK_F10 && !shift) {
        PostMessageW(win, WM_CLOSE, 0, 0);
        return;
    }
    if (mini)
        return;
    if (ctrl && k == 'T') {
        setOption(0);
        return;
    }
    if (ctrl && (k == VK_OEM_PLUS || k == VK_ADD || k == VK_OEM_MINUS || k == VK_SUBTRACT || k == '0' ||
                 k == VK_NUMPAD0)) {
        int delta = (k == VK_OEM_PLUS || k == VK_ADD)         ? 1
                    : (k == VK_OEM_MINUS || k == VK_SUBTRACT) ? -1
                                                              : 0;
        zoomFont(delta);
        return;
    }
    if (k == VK_ESCAPE) {
        if (task.watching) {
            releaseTask();
            return;
        }
        if (page == STATISTICS && otherOpen) {
            toggleOther();
            return;
        }
        if (page == STATISTICS && mapOpen) {
            toggleMap();
            return;
        }
        if (holdUntil) {
            releaseHold();
            return;
        }
        if (*query) {
            query[0] = 0;
            keySel = 0;
            unlockOrder();
            clearExits();
            top = 0;
            refresh = true;
        } else if (page == 1 && detail >= 0)
            detail = -1;
        return;
    }
    if (k == VK_F1) {
        help();
        return;
    }
    if (k == VK_TAB) {
        pageTo((page + (shift ? PAGE_COUNT - 1 : 1)) % PAGE_COUNT);
        return;
    }
    if (k == VK_F3 || k == VK_OEM_2) {
        hit(7, false);
        return;
    }
    if (k == VK_F5) {
        hit(14, false);
        return;
    }
    if (k == VK_F6) {
        hit(5, false);
        return;
    }
    if (k == VK_F10 || k == VK_APPS) {
        menuOpen(MENU, -1, -1);
        return;
    }
    if (ctrl && !shift && k == 'R') {
        action(A_REDUCE);
        return;
    }
    if (ctrl && k == 'K') {
        hit(12, false);
        return;
    }
    if (ctrl && k == 'N') {
        action(A_RUN);
        return;
    }
    if (ctrl && k == 'B') {
        collapse = !collapse;
        return;
    }
    if (onReport()) {
        if (page == ABOUT && !ctrl && k == 'L')
            hit(19, false);
        else if (!ctrl && k == 'O')
            toggleOther();
        else if (!ctrl && k == 'M')
            toggleMap();
        else if (!ctrl && k == 'S')
            sortMap();
        else if (ctrl && k == 'C')
            copyReport();
        else if (k == VK_UP)
            reportScroll(-1);
        else if (k == VK_DOWN)
            reportScroll(1);
        else if (k == VK_PRIOR)
            reportScroll(-max(1, Ht - 6));
        else if (k == VK_NEXT)
            reportScroll(max(1, Ht - 6));
        else if (k == VK_HOME)
            reportScroll(-reportRows());
        else if (k == VK_END)
            reportScroll(reportRows());
        else if (k == VK_RETURN)
            pageTo(page == ABOUT ? STATISTICS : ABOUT);
        return;
    }
    if (k == VK_RETURN) {
        hit(11, true);
        return;
    }
    if (page == 9 && (k == VK_OEM_4 || k == VK_OEM_6)) {
        action(k == VK_OEM_4 ? A_PREV : A_NEXT);
        return;
    }
    if (page == 1) {
        if (detail >= 0) {
            if (k == VK_UP || k == VK_DOWN) {
                hwScroll(k == VK_UP ? -1 : 1);
                return;
            }
            if (k == VK_PRIOR || k == VK_NEXT) {
                hwScroll(k == VK_PRIOR ? -hwVisible : hwVisible);
                return;
            }
            if (k == VK_HOME || k == VK_END) {
                hwScroll(k == VK_HOME ? -hwCount : hwCount);
                return;
            }
            if (k == VK_LEFT || k == VK_RIGHT)
                hwOffset = 0;
        }
        int d = k == VK_LEFT ? -1 : k == VK_RIGHT ? 1 : k == VK_UP ? -2 : k == VK_DOWN ? 2 : 0;
        panel = (panel + d + 8) % 8;
        if (detail >= 0)
            detail = panel;
        metricsUI();
        return;
    }
    if (k == VK_LEFT || k == VK_RIGHT) {
        hit(k == VK_LEFT ? 8 : 9, false);
        return;
    }
    if (k == VK_UP)
        cur--;
    else if (k == VK_DOWN)
        cur++;
    else if (k == VK_NEXT)
        cur += pageRows();
    else if (k == VK_PRIOR)
        cur -= pageRows();
    else if (k == VK_HOME)
        cur = 0;
    else if (k == VK_END)
        cur = nv - 1;
    else if ((page == 0 || page == 5) && selected()) {
        Row *r = selected();
        targetKey = r->key;
        if (k == VK_F9 || k == VK_DELETE)
            endSelection(shift);
        if (k == VK_SPACE && r->child >= 0)
            action(A_MARK);
        return;
    }
    reveal();
}
static int cadence(U t) {
    if (!adaptive)
        return hidden ? 4 : 0;
    if (hidden)
        return 3;
    if (background)
        return 2;
    return t >= lastInput + 5000 ? 1 : 0;
}
#if !defined(BENCH) && !defined(QA) && !defined(HEAP_DIAG)
static DWORD waitForWork(U t) {
    U wait = next_delay(t);
    if (task.watching)
        wait = min(wait, task.next > t ? task.next - t : 0);
    if (overlay == REDUCE_RUNNING)
        wait = min(wait, reduction.next > t ? reduction.next - t : 0);
    if (holdUntil && !pressed && !overlay && !dragscroll)
        wait = min(wait, holdUntil > t ? holdUntil - t : 0);
    return (DWORD)wait;
}
#endif
static void housekeeping(void) {
    MEMSTEP("between refreshes");
    now = GetTickCount64();
    if (task.watching)
        pollTask(now);
    if (overlay == REDUCE_RUNNING)
        advanceReduction();
    expireHold(now, overlay || pressed || dragscroll);
    if (orderedPage())
        retireOldRows();
    updateMode = cadence(now);
    refreshMs = (int)pace(updateMode);
    int mask = (int)schedule(now, updateMode);
    bool tick = mask & 1, dis = mask & 2, sl = mask & 4;
    if (waitRestart && (WaitForSingleObject(waitRestart, 0) == WAIT_OBJECT_0 || now > restartTimeout)) {
        if (WaitForSingleObject(waitRestart, 0) == WAIT_OBJECT_0)
            shell(restartPath, NULL);
        else
            toast(L"Restart cancelled. The app is still running.");
        CloseHandle(waitRestart);
        waitRestart = NULL;
    }
    if (!q && now - firstStart > 350 && !pdReady) {
        initCounters();
        MEMSTEP("initCounters");
        pdReady = true;
        sl = false;
    }
    if (dis)
        discover();
    MEMSTEP("discover");
    if (tick)
        measure();
    MEMSTEP("measure");
    if (sl) {
        if (q || rawOn)
            slowCounters();
        if (ownedSession)
            updateIO();
        MEMSTEP("slowCounters");
    }
    if (mask & 8)
        batteries();
    MEMSTEP("batteries");
    if (tick || sl || refresh) {
        metricsUI();
        updatePropertyAge();
        static U lastSecond;
        U second = now / 1000;
        if ((mask & 32) && second > lastSecond) {
            if (lastSecond && second > lastSecond + 1)
                history_gap(second - lastSecond - 1);
            remember();
            lastSecond = second;
        }
        changed = true;
    }
    MEMSTEP("metricsUI");
    if (tick && !dis && !sl && page == 0 && !refresh && !query[0] && nrows >= count) {
        refreshProcessTimes();
    } else if (((tick || dis || sl) && (page == 0 || page == 5 || page == 2)) ||
               ((mask & 16) && (page == 4 || page == 6 || page == 7 || page == 8)) || refresh) {
        buildRows();
        refresh = false;
    } else if (needView)
        rebuildView();
    if (changed && !hidden)
        paintGrid();
    MEMSTEP("view refresh");
}
static LRESULT CALLBACK procedure(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_KEYDOWN || msg == WM_MOUSEWHEEL || msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN ||
        msg == WM_RBUTTONUP || msg == WM_MOUSEMOVE || msg == WM_LBUTTONUP || msg == WM_LBUTTONDBLCLK)
        lastInput = GetTickCount64();
    switch (msg) {
    case WM_ACTIVATE:
        background = LOWORD(wp) == WA_INACTIVE;
        if (!background)
            lastInput = GetTickCount64();
        return DefWindowProcW(h, msg, wp, lp);
    case WM_NCCALCSIZE:
        if (wp) {
            NCCALCSIZE_PARAMS *p = (NCCALCSIZE_PARAMS *)lp;
            if (IsZoomed(h)) {
                MONITORINFO m = {sizeof(m)};
                GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &m);
                p->rgrc[0] = m.rcWork;
            }
            return 0;
        }
        return 0;
    case WM_NCHITTEST: {
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(h, &p);
        RECT r;
        GetClientRect(h, &r);
        int edge = IsZoomed(h) ? 0 : max(4, MulDiv(5, dpi, 96));
        bool l = p.x < edge, t = p.y < edge, b = p.y >= r.bottom - edge, rt = p.x >= r.right - edge;
        if (!mini && (l || rt || t || b))
            return t   ? (l    ? HTTOPLEFT
                          : rt ? HTTOPRIGHT
                               : HTTOP)
                   : b ? (l    ? HTBOTTOMLEFT
                          : rt ? HTBOTTOMRIGHT
                               : HTBOTTOM)
                   : l ? HTLEFT
                       : HTRIGHT;
        if (p.y < ch && p.x < (Wd - 15) * cw)
            return HTCAPTION;
        return HTCLIENT;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO *m = (MINMAXINFO *)lp;
        m->ptMinTrackSize.x = (mini ? 64 : 74) * cw;
        m->ptMinTrackSize.y = (mini ? 4 : 17) * ch;
        return 0;
    }
    case WM_DPICHANGED: {
        dpi = HIWORD(wp);
        RECT *r = (RECT *)lp;
        setFont();
        SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        syncLayout();
        return 0;
    }
    case WM_SIZE:
        hidden = wp == SIZE_MINIMIZED;
        if (hidden)
            releaseHold();
        else
            lastInput = GetTickCount64();
        if (!hidden && win && ready) {
            syncLayout();
            refresh = true;
            paintGrid();
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paintWindow();
        return 0;
    case WM_KEYDOWN:
        if (!(lp & (1LL << 30)) || wp == VK_UP || wp == VK_DOWN || wp == VK_BACK || wp == VK_NEXT ||
            wp == VK_PRIOR || wp == VK_LEFT || wp == VK_RIGHT)
            inputKey((int)wp);
        return 0;
    case WM_CHAR:
        if ((overlay == SEARCH || overlay == PALETTE || overlay == RUN) && wp >= 32 && wp != 127 &&
            wcslen(entry) < N(entry) - 1) {
            if (wp == '/' && overlay == SEARCH && !entry[0])
                return 0;
            int i = (int)wcslen(entry);
            entry[i] = (W)wp;
            entry[i + 1] = 0;
            choice = baseopt = 0;
            changed = true;
        }
        return 0;
    case WM_MOUSEWHEEL: {
        scrollrem += GET_WHEEL_DELTA_WPARAM(wp);
        int steps = scrollrem / WHEEL_DELTA;
        scrollrem -= steps * WHEEL_DELTA;
        if (overlay && noteLimit) {
            noteOffset = CLAMP(noteOffset - 3 * steps, 0, noteLimit);
        } else if (overlay) {
            choice -= steps;
            findOptions();
        } else if (page == 1 && detail >= 0 && !mini)
            hwScroll(-steps * 3);
        else if (onReport() && !mini)
            reportScroll(-steps * 3);
        else if (steps && (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT))
            hit(steps > 0 ? 8 : 9, false);
        else if (!mini) {
            if (steps)
                interact(lastInput);
            top -= steps * 3;
            clampView();
            wheelPending = steps != 0;
        }
        changed = true;
        return 0;
    }
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP: {
        cx = GET_X_LPARAM(lp) / cw;
        cy = GET_Y_LPARAM(lp) / ch;
        int k = hitAt(cx, cy);
        if (!overlay && (k == 10 || (k >= 1000 && k < 30000)) && msg != WM_MOUSEMOVE)
            interact(lastInput);
        if (msg == WM_RBUTTONDOWN)
            return 0;
        if (msg == WM_MOUSEMOVE) {
            if (dragscroll) {
                hit(10, false);
                return 0;
            }
            if (hot != k) {
                hot = k;
                if (k >= 30000)
                    choice = k - 30000;
                changed = true;
                TRACKMOUSEEVENT track = {sizeof(track), TME_LEAVE, h, 0};
                TrackMouseEvent(&track);
            }
            return 0;
        }
        if (msg == WM_RBUTTONUP) {
            if (overlay) {
                clearPopup();
                return 0;
            }
            if (k >= 1000) {
                cur = k - 1000;
                reveal();
            }
            if (!mini)
                menuOpen(MENU, cx, cy);
            return 0;
        }
        if (msg == WM_LBUTTONDBLCLK) {
            if (k >= 1000 && k < 30000 && at(k - 1000) && at(k - 1000)->child >= 0 && page != 10)
                hit(k, true);
            return 0;
        }
        if (msg == WM_LBUTTONDOWN) {
            changed = true;
            pressed = k;
            dragscroll = k == 10;
            SetCapture(h);
            if (k >= 1000 && k < 30000)
                targetKey = at(k - 1000) ? at(k - 1000)->key : 0;
            if (dragscroll)
                hit(k, false);
            return 0;
        }
        int down = pressed;
        pressed = 0;
        dragscroll = false;
        ReleaseCapture();
        if (k == down && (k < 1000 || k >= 30000 || targetKey == (at(k - 1000) ? at(k - 1000)->key : 0)))
            hit(k, false);
        return 0;
    }
    case WM_MOUSELEAVE:
        hot = 0;
        changed = true;
        return 0;
    case WM_CAPTURECHANGED:
        dragscroll = false;
        pressed = 0;
        return 0;
    case WM_CLOSE:
        quitting = true;
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
#ifdef HEAP_DIAG
#include "../tests/scenario.h"
#elif defined(BENCH)
#include "../tests/bench.h"
#elif defined(QA)
#include "../tests/checks.h"
#endif
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE prev, PWSTR arg, int show) {
    (void)prev;
    (void)arg;
    (void)show;
    MEMSTEP("before wWinMain");
    now = firstStart = lastInput = GetTickCount64();
    GetModuleFileNameW(NULL, exe, N(exe));
    copy(folder, exe);
    W *sep = wcsrchr(folder, L'\\');
    if (sep)
        *sep = 0;
    fmt(cfg, L"%ls\\config.ini", folder);
    MEMSTEP("module path");
    config(false);
    MEMSTEP("config");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW cls = {0};
    cls.style = CS_DBLCLKS;
    cls.lpfnWndProc = procedure;
    cls.hInstance = hi;
    cls.lpszClassName = L"TaskmgrPPWindow";
    cls.hCursor = LoadCursorW(NULL, IDC_ARROW);
    MEMSTEP("DPI & cursor");
    cls.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(101));
    if (!cls.hIcon)
        cls.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    RegisterClassW(&cls);
    MEMSTEP("register class & icon");
    win = CreateWindowExW(WS_EX_APPWINDOW, cls.lpszClassName, L"Taskmgr++", WS_OVERLAPPEDWINDOW,
                          CW_USEDEFAULT, CW_USEDEFAULT, 980, 610, NULL, NULL, hi, NULL);
    if (!win)
        return 2;
    dpi = GetDpiForWindow(win);
    MEMSTEP("CreateWindowExW");
    setFont();
    RECT area;
    MEMSTEP("setFont");
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    MEMSTEP("SystemParametersInfoW");
    int w = min(cw * 122, area.right - area.left - 32), h = min(30 * ch, area.bottom - area.top - 32);
    SetWindowPos(win, NULL, (area.left + area.right - w) / 2, (area.top + area.bottom - h) / 2, w, h,
                 SWP_NOZORDER);
    MEMSTEP("SetWindowPos");
    syncLayout();
    char *args[] = {"Taskmgr++", NULL};
    MEMSTEP("syncLayout");
    goose_init(1, args);
    MEMSTEP("goose_init");
    initSources();
    MEMSTEP("initSources");
    ready = true;
    metricsUI();
    pageTo(0);
    MEMSTEP("Processes");
    paintGrid();
    int rc = 0;
    MEMSTEP("paintGrid");
#ifdef HEAP_DIAG
    rc = quitting ? 1 : labScenario();
#elif defined(BENCH)
    rc = quitting ? 1 : run_bench();
#elif defined(QA)
    rc = run_checks();
#else
    if (arg && *arg && begins(arg, L"--review-")) {
        if (!openReview(arg, isAdministrator()))
            toast(L"Could not verify the review request. Select processes manually.");
        paintGrid();
    }
    ShowWindow(win, show == SW_HIDE ? SW_HIDE : SW_SHOWNORMAL);
    UpdateWindow(win);
    while (!quitting) {
        MSG m;
        int cap = 96;
        while (cap-- && PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) {
                quitting = true;
                break;
            }
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (quitting)
            break;
        housekeeping();
        waitForInputOrExit(waitForWork(GetTickCount64()));
    }
#endif
    releaseReduction();
    releaseGroup();
    releaseTask();
    releaseOptions();
    stopIO();
    resumeOwned(0);
    if (rawOn)
        rawClose();
    if (thermalQ)
        PdhCloseQuery(thermalQ);
    if (q)
        PdhCloseQuery(q);
    each (i, count)
        if (pr[i].handle)
            CloseHandle(pr[i].handle);
    if (waitRestart)
        CloseHandle(waitRestart);
    goose_exit();
    DestroyWindow(win);
    DeleteObject(font);
    if (strongFont)
        DeleteObject(strongFont);
    VirtualFree(pr, 0, MEM_RELEASE);
    VirtualFree(usage, 0, MEM_RELEASE);
    VirtualFree(rows, 0, MEM_RELEASE);
    free(arena);
    free(front);
    free(back);
    return rc;
}
