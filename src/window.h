// SPDX-License-Identifier: GPL-3.0-only
static int cx = 0, cy = 0;
gs_i32 profile_number(sl_u8 group, sl_u8 name, gs_i32 fallback) {
    W section[32], key[32];
    decodeText(section, N(section), group);
    decodeText(key, N(key), name);
    return (int)GetPrivateProfileIntW(section, key, fallback, cfg);
}
uint8_t save_number(sl_u16 path, sl_u8 group, sl_u8 name, gs_i32 value) {
    if (path.len < 2 || path.data[path.len - 1])
        return false;
    W section[32], key[32], number[24];
    decodeText(section, N(section), group);
    decodeText(key, N(key), name);
    fmt(number, L"%d", value);
    return WritePrivateProfileStringW(section, key, number, (const W *)path.data) != 0;
}
static void config(bool write) {
    if (write) {
        W tmp[680];
        fmt(tmp, L"%ls.%lu.tmp", cfg, GetCurrentProcessId());
        if (GetFileAttributesW(cfg) != INVALID_FILE_ATTRIBUTES && !CopyFileW(cfg, tmp, FALSE)) {
            failure(L"Save", GetLastError());
            return;
        }
        bool ok = WritePrivateProfileStringW(L"Appearance", L"Theme", iniName, tmp);
        ok &= WritePrivateProfileStringW(L"Appearance", L"Typeface", faces[faceIndex], tmp);
        ok &= save_settings((sl_u16){(gs_u16 *)tmp, wcslen(tmp) + 1}, currentPreferences());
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
    applyPreferences(load_settings());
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
    findOptions();
    int index = visible_option(INTS(mapOpts, shownOpts), choice, book.count_g);
    PopupChoice_g pick = popup_choice(overlay, index, index >= 0 ? opts[index].id : 0, book.pending_g);
    switch (pick.tag) {
    case PopupChoice_g_Ignore_g_k: return;
    case PopupChoice_g_Dismiss_g_k: clearPopup(); return;
    case PopupChoice_g_Search_g_k:
        desk = search_changed(desk, (sl_u16){(gs_u16 *)query, N(query)}, wideSpan(entry));
        exitCursor = clear_departures(DEPARTED);
        clearPopup();
        return;
    case PopupChoice_g_Run_g_k: {
        W path[2048];
        copy(path, entry);
        clearPopup();
        if (path[0])
            shell(path, NULL);
        return;
    }
    case PopupChoice_g_Reduction_g_k: pickReduction(pick.u.v_Reduction_g.index_g); return;
    case PopupChoice_g_Task_g_k: chooseTask(pick.u.v_Task_g.id_g); return;
    case PopupChoice_g_Group_g_k: {
        // Transfer the menu snapshot for this one command only.
        GroupSelection saved = groupSelection;
        groupSelection = (GroupSelection){0};
        clearPopup();
        groupSelection = saved;
        actOnGroup(pick.u.v_Group_g.id_g);
        releaseGroup();
        return;
    }
    case PopupChoice_g_Confirmed_g_k:
        clearPopup();
        executeAction(pick.u.v_Confirmed_g.id_g, pick.u.v_Confirmed_g.expected_g);
        return;
    case PopupChoice_g_Command_g_k: clearPopup(); action(pick.u.v_Command_g.id_g); return;
    }
}
static void help(void) {
    startPopup(HELP, L"Help    /    Keyboard shortcuts", -1, -1);
    shortcut_help(DIALOG_OUTPUT);
}
static HitContext_g hitContext(void) {
    return (HitContext_g){overlay != 0, nv, ncol, PAGE_COUNT, view_height(Ht), cy, hwVisible};
}
static void dispatchInput(Dispatch_g d, bool twice) {
    changed = true;
    desk = d.state_g;
    switch (d.route_g.tag) {
    case Route_g_Ignore_g_k: return;
    case Route_g_Theme_g_k: setOption(0); return;
    case Route_g_Zoom_g_k: zoomFont(d.route_g.u.v_Zoom_g.step_g); return;
    case Route_g_StopWaiting_g_k: releaseTask(); return;
    case Route_g_Release_g_k: changed |= release_hold(&desk); return;
    case Route_g_ClearSearch_g_k: query[0] = 0; exitCursor = clear_departures(DEPARTED); return;
    case Route_g_Menu_g_k: menuOpen(MENU, -1, -1); return;
    case Route_g_ReportScroll_g_k: reportScroll(d.route_g.u.v_ReportScroll_g.delta_g); return;
    case Route_g_Panel_g_k:
        if (d.route_g.u.v_Panel_g.reset_scroll_g) hwOffset = 0;
        metricsUI();
        return;
    case Route_g_Reveal_g_k: reveal(); return;
    case Route_g_End_g_k:
    case Route_g_Mark_g_k:
    case Route_g_Remember_g_k: {
        Row *r = selected();
        if (!r) { reveal(); return; }
        targetKey = r->key;
        if (d.route_g.tag == Route_g_End_g_k)
            endSelection(d.route_g.u.v_End_g.mode_g.tag == EndMode_g_RequestForce_g_k);
        else if (d.route_g.tag == Route_g_Mark_g_k && r->child >= 0)
            action(A_MARK);
        return;
    }
    case Route_g_Pick_g_k: choice = d.route_g.u.v_Pick_g.index_g; choose(); return;
    case Route_g_Dismiss_g_k: clearPopup(); return;
    case Route_g_Minimize_g_k: ShowWindow(win, SW_MINIMIZE); return;
    case Route_g_Maximize_g_k:
        if (mini)
            changeMini();
        ShowWindow(win, IsZoomed(win) ? SW_RESTORE : SW_MAXIMIZE);
        return;
    case Route_g_Close_g_k: PostMessageW(win, WM_CLOSE, 0, 0); return;
    case Route_g_Command_g_k: action(d.route_g.u.v_Command_g.id_g); return;
    case Route_g_Licenses_g_k: showLicenses(); return;
    case Route_g_Map_g_k: toggleMap(); return;
    case Route_g_Other_g_k: toggleOther(); return;
    case Route_g_SortMap_g_k: sortMap(); return;
    case Route_g_Refresh_g_k:
        if (d.route_g.u.v_Refresh_g.scope_g.tag == RefreshScope_g_Hardware_g_k)
            nextGpuTemp = 0;
        if (desk.page_g == 1 && desk.detail_g >= 0)
            nextInfo[desk.detail_g] = 0;
        if (d.route_g.u.v_Refresh_g.scope_g.tag == RefreshScope_g_Report_g_k)
            requestSample = true;
        return;
    case Route_g_CopyReport_g_k: copyReport(); return;
    case Route_g_RejectFreeze_g_k: toast(L"Freeze is for tables."); return;
    case Route_g_Capture_g_k: captureOrder(); // fall through
    case Route_g_Frozen_g_k: toast(L"Order frozen. Values still update."); return;
    case Route_g_Live_g_k: toast(L"Live sorting restored."); return;
    case Route_g_Mini_g_k: changeMini(); return;
    case Route_g_Palette_g_k: menuOpen(PALETTE, -1, -1); return;
    case Route_g_SelectTile_g_k: toast(L"Select a hardware tile."); return;
    case Route_g_Search_g_k:
        startPopup(SEARCH, L"Search    /    Text or PID", -1, -1);
        copy(entry, query);
        return;
    case Route_g_HardwareThumb_g_k: hwScrollTo(d.route_g.u.v_HardwareThumb_g.pointer_y_g); return;
    case Route_g_HardwareScroll_g_k: hwScroll(d.route_g.u.v_HardwareScroll_g.delta_g); return;
    case Route_g_Help_g_k: help(); return;
    case Route_g_Page_g_k: pageTo(d.route_g.u.v_Page_g.index_g); return;
    case Route_g_Overview_g_k:
    case Route_g_Tile_g_k:
        if (mini)
            changeMini();
        if (desk.page_g != 1)
            pageTo(1);
        hwOffset = 0;
        desk.detail_g = d.route_g.tag == Route_g_Overview_g_k ? -1 : d.route_g.u.v_Tile_g.panel_g;
        if (desk.detail_g >= 0)
            desk.panel_g = desk.detail_g;
        metricsUI();
        return;
    case Route_g_Sort_g_k:
    case Route_g_Regroup_g_k:
        exitCursor = clear_departures(DEPARTED);
        if (d.route_g.tag == Route_g_Regroup_g_k)
            buildRows();
        return;
    case Route_g_Row_g_k: {
        int prev = d.route_g.u.v_Row_g.previous_g;
        Row *r = selected();
        reveal();
        RowClick_g click = click_row(desk.page_g, view_index(INTS(views, nv), desk.cursor_g), r && r->child < 0,
                                     GetKeyState(VK_CONTROL) < 0, GetKeyState(VK_SHIFT) < 0,
                                     desk.frozen_g, query[0] != 0, twice);
        if (r)
            targetKey = r->key;
        switch (click.tag) {
        case RowClick_g_Fold_g_k:
            changed |= release_hold(&desk);
            exitCursor = clear_departures(DEPARTED);
            folds ^= click.u.v_Fold_g.bit_g;
            desk.reorder_g = true;
            break;
        case RowClick_g_Command_g_k: action(click.u.v_Command_g.id_g); break;
        case RowClick_g_Extend_g_k:
            nm = extend_marks(RECORDS, INTS(views, nv), KEYS(marks, N(marks)), nm, prev, desk.cursor_g);
            break;
        case RowClick_g_Open_g_k: hit(11, true); break;
        }
        return;
    }
    case Route_g_Open_g_k: {
        Row *r = selected();
        OpenRow_g intent = open_row(desk.page_g, twice, r != NULL, r && r->child < 0,
                                    desk.cursor_g >= 0 && desk.cursor_g < nv && view_index(INTS(views, nv), desk.cursor_g) >= -3);
        switch (intent.tag) {
        case OpenRow_g_End_g_k: endSelection(false); return;
        case OpenRow_g_Panel_g_k: hit(50 + desk.panel_g, false); return;
        case OpenRow_g_Header_g_k: hit(1000 + desk.cursor_g, false); return;
        }
        if (!r)
            return;
        targetKey = r->key;
        switch (intent.tag) {
        case OpenRow_g_Expand_g_k: action(A_EXPAND); break;
        case OpenRow_g_Properties_g_k: action(A_PROPS); break;
        case OpenRow_g_Setting_g_k: setOption(r->ref); break;
        case OpenRow_g_Startup_g_k: requestStartup(r); break;
        case OpenRow_g_Menu_g_k: menuOpen(MENU, -1, -1); break;
        case OpenRow_g_Details_g_k:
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
}
static void hit(int id, bool twice) {
    dispatchInput(route_hit(desk, id, hitContext()), twice);
}
static void inputKey(int k) {
    changed = true;
    bool shift = GetKeyState(VK_SHIFT) < 0, ctrl = GetKeyState(VK_CONTROL) < 0;
    if (overlay) {
        DialogInput_g input = {noteLimit, noteOffset, notePage, book.count_g, onscreen, choice,
                               overlay == REDUCE_REVIEW, overlay == SEARCH || overlay == PALETTE ||
                               overlay == RUN, entry[0] != 0};
        DialogKey_g key = dialog_key(k, ctrl, input);
        switch (key.tag) {
        case DialogKey_g_Dismiss_g_k: clearPopup(); return;
        case DialogKey_g_Choose_g_k: choose(); return;
        case DialogKey_g_Stay_g_k: return;
        case DialogKey_g_Note_g_k: noteOffset = key.u.v_Note_g.offset_g; return;
        case DialogKey_g_Select_g_k: choice = key.u.v_Select_g.index_g; break;
        case DialogKey_g_Edit_g_k:
            erase_entry((sl_u16){(gs_u16 *)entry, N(entry)});
            choice = baseopt = 0;
            break;
        case DialogKey_g_Paste_g_k:
            if (OpenClipboard(win)) {
                HANDLE m = GetClipboardData(CF_UNICODETEXT);
                W *s = m ? GlobalLock(m) : NULL;
                if (s) {
                    paste_entry((sl_u16){(gs_u16 *)entry, N(entry)},
                                (sl_u16){(gs_u16 *)s, GlobalSize(m) / sizeof(W)});
                    choice = baseopt = 0;
                    GlobalUnlock(m);
                }
                CloseClipboard();
            }
            break;
        }
        findOptions();
        return;
    }
    if (interacting_key(k, shift))
        interact(GetTickCount64());
    bool hardware = desk.page_g == 1 && desk.detail_g >= 0;
    Navigation_g nav = {desk.page_g, PAGE_COUNT, hardware ? hwVisible : view_height(Ht), desk.cursor_g,
                        hardware ? hwCount : is_report(desk.page_g) ? reportRows() : nv, desk.panel_g,
                        desk.detail_g >= 0, mini, task.watching, otherVisible(), mapVisible(), desk.hold_g != 0, *query != 0};
    dispatchInput(route_key(desk, k, ctrl, shift, nav, hitContext()), false);
}
#ifdef QA
static int cadence(U t) {
    return update_mode(t, lastInput, adaptive, hidden, background);
}
#endif
#if !defined(BENCH) && !defined(QA) && !defined(HEAP_DIAG)
static DWORD waitForWork(U t) {
    DWORD delay = next_wakeup(t, next_delay(t), task.watching, task.next, overlay == REDUCE_RUNNING,
                              reduction.next, desk.hold_g, pressed || overlay || dragscroll);
    return service_wakeup(t, delay, serviceJob.handle != NULL, serviceJob.next);
}
#endif
static void housekeeping(void) {
    MEMSTEP("between refreshes");
    now = GetTickCount64();
    pollService(now);
    if (task.watching)
        pollTask(now);
    if (overlay == REDUCE_RUNNING)
        advanceReduction();
    changed |= expire_hold(&desk, now, overlay || pressed || dragscroll);
    if (process_table(desk.page_g))
        retireOldRows();
    Activity_g activity = {now, lastInput, firstStart, desk.page_g, adaptive, hidden, background, q || pdReady,
                           desk.refresh_g, query[0] != 0, nrows >= count, desk.reorder_g};
    Frame_g frame = frame_plan(activity);
    refreshMs = frame.interval_g;
    if (waitRestart) {
        Restart_g step = restart_state(WaitForSingleObject(waitRestart, 0) == WAIT_OBJECT_0, now, restartTimeout);
        if (step.tag != Restart_g_Wait_g_k) {
            HANDLE previous = waitRestart;
            waitRestart = NULL;
            CloseHandle(previous);
            if (step.tag == Restart_g_Launch_g_k)
                shell(restartPath, NULL);
            else
                toast(L"Restart cancelled. The app is still running.");
        }
    }
    if (frame.initialize_g) {
        initCounters();
        MEMSTEP("initCounters");
        pdReady = true;
    }
    Refresh_g plan = frame.work_g;
    if (plan.discover_g)
        discover();
    MEMSTEP("discover");
    if (plan.measure_g)
        measure();
    MEMSTEP("measure");
    if (plan.slow_g) {
        if (q || rawOn)
            slowCounters();
        if (ownedSession)
            updateIO();
        MEMSTEP("slowCounters");
    }
    if (plan.battery_g)
        batteries();
    MEMSTEP("batteries");
    if (plan.metrics_g) {
        metricsUI();
        updatePropertyAge();
        if (plan.record_g) {
            if (plan.gaps_g)
                history_gap(plan.gaps_g);
            remember();
        }
        changed = true;
    }
    MEMSTEP("metricsUI");
    if (plan.redraw_g.tag == Redraw_g_CpuColumn_g_k)
        refreshProcessTimes();
    else if (plan.redraw_g.tag == Redraw_g_Rows_g_k) {
        buildRows();
        desk.refresh_g = false;
    } else if (plan.redraw_g.tag == Redraw_g_Order_g_k)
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
            changed |= release_hold(&desk);
        else
            lastInput = GetTickCount64();
        if (!hidden && win && ready) {
            syncLayout();
            desk.refresh_g = true;
            paintGrid();
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paintWindow();
        return 0;
    case WM_KEYDOWN:
        if (!(lp & (1LL << 30)) || repeatable((int)wp))
            inputKey((int)wp);
        return 0;
    case WM_CHAR:
        if (type_unit((sl_u16){(gs_u16 *)entry, N(entry)}, overlay, (W)wp)) {
            choice = baseopt = 0;
            changed = true;
        }
        return 0;
    case WM_MOUSEWHEEL: {
        Wheel_g wheel = wheel_input(scrollrem + GET_WHEEL_DELTA_WPARAM(wp), WHEEL_DELTA,
                                    GET_KEYSTATE_WPARAM(wp) & MK_SHIFT ? 1 : 0, overlay != 0, noteLimit != 0,
                                    desk.page_g == 1 && desk.detail_g >= 0, is_report(desk.page_g), mini);
        scrollrem = wheel.carry_g;
        int delta = wheel.delta_g;
        switch (wheel.target_g.tag) {
        case WheelTarget_g_Note_g_k: noteOffset = CLAMP(noteOffset + delta, 0, noteLimit); break;
        case WheelTarget_g_Choices_g_k: choice += delta; findOptions(); break;
        case WheelTarget_g_Hardware_g_k: hwScroll(delta); break;
        case WheelTarget_g_Report_g_k: reportScroll(delta); break;
        case WheelTarget_g_Horizontal_g_k: hit(delta, false); break;
        case WheelTarget_g_Table_g_k:
            if (delta)
                interact(lastInput);
            desk.top_g += delta;
            clampView();
            wheelPending = delta != 0;
            break;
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
        Row *row = k >= 1000 && k < 30000 ? at(k - 1000) : NULL;
        Pointer_g state = {k, pressed, hot, desk.page_g, overlay != 0, dragscroll, mini, row && row->child >= 0,
                           row ? row->key : 0, targetKey};
        PointerAction_g a = pointer_action(state, msg == WM_MOUSEMOVE, msg == WM_RBUTTONDOWN,
                                           msg == WM_RBUTTONUP, msg == WM_LBUTTONDBLCLK, msg == WM_LBUTTONDOWN);
        if (a.interact_g)
            interact(lastInput);
        switch (a.gesture_g.tag) {
        case Gesture_g_Drag_g_k: hit(10, false); break;
        case Gesture_g_Hover_g_k: {
            hot = k;
            if (a.index_g >= 0)
                choice = a.index_g;
            changed = true;
            TRACKMOUSEEVENT track = {sizeof(track), TME_LEAVE, h, 0};
            TrackMouseEvent(&track);
            break;
        }
        case Gesture_g_Dismiss_g_k: clearPopup(); break;
        case Gesture_g_Context_g_k:
            if (a.index_g >= 0) {
                desk.cursor_g = a.index_g;
                reveal();
            }
            if (a.click_g)
                menuOpen(MENU, cx, cy);
            break;
        case Gesture_g_Activate_g_k: hit(k, true); break;
        case Gesture_g_Capture_g_k:
            changed = true;
            pressed = k;
            dragscroll = a.click_g;
            if (a.remember_g)
                targetKey = state.current_g;
            SetCapture(h);
            if (dragscroll)
                hit(k, false);
            break;
        case Gesture_g_Release_g_k:
            pressed = 0;
            dragscroll = false;
            ReleaseCapture();
            if (a.click_g)
                hit(k, false);
            break;
        }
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
        if (serviceJob.handle)
            serviceJob.closeAfter = true;
        else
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
    char *args[] = {"Taskmgr++", NULL};
    goose_init(1, args);
    MEMSTEP("goose_init");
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
    if (!win) {
        goose_exit();
        return 2;
    }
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
    MEMSTEP("syncLayout");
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
        if (!quitting)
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
        api_PdhCloseQuery(thermalQ);
    if (q)
        api_PdhCloseQuery(q);
    each (i, count)
        if (pr[i].handle)
            CloseHandle(pr[i].handle);
    if (serviceJob.handle)
        CloseServiceHandle(serviceJob.handle);
    if (waitRestart)
        CloseHandle(waitRestart);
    goose_exit();
    DestroyWindow(win);
    DeleteObject(font);
    if (strongFont)
        DeleteObject(strongFont);
    VirtualFree(pr, 0, MEM_RELEASE);
    VirtualFree(usage, 0, MEM_RELEASE);
    VirtualFree(processNames, 0, MEM_RELEASE);
    VirtualFree(historyNames, 0, MEM_RELEASE);
    VirtualFree(rows, 0, MEM_RELEASE);
    VirtualFree(arena, 0, MEM_RELEASE);
    free(front);
    free(back);
    return rc;
}
