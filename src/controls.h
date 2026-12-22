// SPDX-License-Identifier: GPL-3.0-only
// Process actions are bound to an identity, never to a row number.
#include "actions.h"
typedef struct {
    int id;
    W text[140];
    bool muted;
} Option;
ABI_SIZE(Option, MenuItem);
ABI_FIELD(Option, MenuItem, text);
ABI_FIELD(Option, MenuItem, muted);
static DialogBook_g book;
#define DIALOG_OUTPUT &book, SLICE(MenuItem, opts, optionCapacity)
static Option localOpts[140], *opts = localOpts;
static int optionCapacity = N(localOpts);
static int choice, overlay, ox, oy, ow, oh, onscreen, baseopt;
static W entry[2048], cmdline[32768], targetPath[2048];
static int licenseUnits;
static W *licenseText;
static int noteOffset, noteLimit, notePage;
static U targetKey;
#include "group.h"
static void releaseTask(void);
static U inspectedSince;

static W svcTarget[512];
static void setFont(void);
static void syncLayout(void);
static void releaseOptions(void) {
    if (licenseText) {
        free(licenseText);
        licenseText = NULL;
        licenseUnits = 0;
    }
    if (opts != localOpts)
        free(opts);
    opts = localOpts;
    optionCapacity = N(localOpts);
    book.count_g = book.lines_g = 0;
}
static void releaseReduction(void);
static void finishReduction(bool stop);
static void dismissPanel(void) {
    releaseOptions();
    overlay = 0;
    book.pending_g = 0;
    pressed = 0;
    changed = true;
    hot = 0;
    entry[0] = 0;
}
static void clearPopup(void) {
    switch (dialog_exit(overlay).tag) {
    case DialogExit_g_StopReduction_g_k: finishReduction(true); return;
    case DialogExit_g_ReleaseReduction_g_k: releaseReduction(); break;
    case DialogExit_g_Dismiss_g_k: break;
    }
    releaseTask();
    release_group();
    dismissPanel();
}
static void startPopup(int m, const W *title, int x, int y) {
    releaseOptions();
    if (start_dialog(&book, wideSpan(title), m))
        releaseTask();
    overlay = m;
    inspectedSince = 0;
    choice = baseopt = 0;
    noteOffset = noteLimit = notePage = 0;
    pressed = 0;
    ox = x;
    oy = y;
    entry[0] = 0;
    changed = true;
}
static void option(int cmd, const W *label) {
    add_option(DIALOG_OUTPUT, cmd, wideSpan(label));
}
static void explain(const W *s) {
    add_note(&book, wideSpan(s), s == targetPath ? 1 : s == cmdline ? 2 : 0);
}
// The original UTF-8 notices are available even in the standalone EXE.
static const struct {
    int resource;
    const W *title;
} notices[] = {
    {203, L"Taskmgr++    /    GNU GPL v3 only"},
    {201, L"Goose    /    Apache 2.0"},
    {202, L"LLVM    /    Apache 2.0 with LLVM exceptions"},
    {204, L"MinGW-w64    /    Runtime notices"},
};
_Static_assert(N(notices) == A_LICENSE_MINGW - A_LICENSE_TASKMGR + 1, "license command range");
static void showLicenses(void) {
    startPopup(MENU, L"Licenses", -1, -1);
    license_menu(DIALOG_OUTPUT, wideSpan(L"\u00a9 2026 " APP_DEVELOPER L" and contributors"));
}
static void showNotice(int cmd) {
    int i = cmd - A_LICENSE_TASKMGR;
    if (i < 0 || i >= N(notices))
        return;
    HRSRC resource = FindResourceW(NULL, MAKEINTRESOURCEW(notices[i].resource), RT_RCDATA);
    HGLOBAL handle = resource ? LoadResource(NULL, resource) : NULL;
    const char *data = handle ? LockResource(handle) : NULL;
    DWORD bytes = resource ? SizeofResource(NULL, resource) : 0;
    W *text = data && bytes && bytes <= 65536 ? malloc((bytes + 1) * sizeof(W)) : NULL;
    int n = text ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, bytes, text, bytes) : 0;
    if (!n) {
        free(text);
        toast(L"License unavailable.");
        return;
    }
    text[n] = 0;
    startPopup(HELP, notices[i].title, -1, -1);
    licenseText = text;
    licenseUnits = n;
    if (!license_lines(&book, (sl_u16){(gs_u16 *)text, n})) {
        clearPopup();
        toast(L"License too long to display.");
        return;
    }
    option(A_DISMISS, L"Close");
}
static void confirmOp(int cmd, const W *title, const W *text) {
    startPopup(CONFIRM, title, -1, -1);
    confirm_dialog(DIALOG_OUTPUT, cmd, wideSpan(text));
}
static void clip(const W *s) {
    if (!s || !*s || !OpenClipboard(win))
        return;
    SIZE_T n = (wcslen(s) + 1) * sizeof(W);
    HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, n);
    void *p = m ? GlobalLock(m) : NULL;
    if (p) {
        memcpy(p, s, n);
        GlobalUnlock(m);
        EmptyClipboard();
        if (SetClipboardData(CF_UNICODETEXT, m)) {
            m = NULL;
            toast(L"Copied to clipboard.");
        }
    }
    if (m)
        GlobalFree(m);
    CloseClipboard();
}
static void shell(const W *target, const W *args) {
    if (!shellApi() || (INT_PTR)api_ShellExecuteW(win, L"open", target, args, NULL, SW_SHOWNORMAL) <= 32)
        toast(L"Windows could not open this item.");
}
#ifdef QA
static int testElevation = -1;
#endif
static bool isAdministrator(void) {
#ifdef QA
    if (testElevation >= 0)
        return testElevation != 0;
#endif
    BOOL elevated = FALSE;
    HANDLE tok = NULL;
    TOKEN_ELEVATION te;
    DWORD n;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) {
        if (GetTokenInformation(tok, TokenElevation, &te, sizeof(te), &n))
            elevated = te.TokenIsElevated;
        CloseHandle(tok);
    }
    return elevated != FALSE;
}
static void adminOffer(void) {
    if (isAdministrator())
        toast(L"Access denied. Target may be protected.");
    else
        confirmOp(A_ADMIN, L"Access denied",
                  L"Open a separate administrator window? Review the target there and retry manually. No "
                  L"action is replayed.");
}
static bool pathOf(Process *p, W *buf, DWORD len) {
    return p && bindingFor(p)->handle && QueryFullProcessImageNameW(bindingFor(p)->handle, 0, buf, &len);
}
static bool live(Process *p) {
    return p && bindingFor(p)->handle && p->start && created(bindingFor(p)->handle) == p->start &&
           WaitForSingleObject(bindingFor(p)->handle, 0) == WAIT_TIMEOUT;
}
static bool allowed(Process *p) {
    BOOL critical = TRUE;
    return live(p) && p->pid > 4 && p->pid != GetCurrentProcessId() &&
           IsProcessCritical(bindingFor(p)->handle, &critical) && !critical;
}
static HANDLE checked(Process *p, DWORD rights) {
    if (!allowed(p)) {
        SetLastError(ERROR_ACCESS_DENIED);
        return NULL;
    }
    HANDLE h = OpenProcess(rights | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, p->pid);
    if (!h)
        return NULL;
    if (created(h) != p->start || WaitForSingleObject(h, 0) != WAIT_TIMEOUT) {
        CloseHandle(h);
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    return h;
}
#include "reduce.h"
static void getCommand(Process *p) {
    cmdline[0] = 0;
    if (!live(p))
        return;
    typedef LONG(NTAPI * Query)(HANDLE, ULONG, PVOID, ULONG, PULONG);
    Query f = (Query)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
    ULONG bytes = 0;
    if (!f)
        return;
    f(bindingFor(p)->handle, 60, NULL, 0, &bytes);
    if (bytes < sizeof(UNICODE_STRING) || bytes > 131072)
        return;
    UNICODE_STRING *s = malloc(bytes);
    if (s && f(bindingFor(p)->handle, 60, s, bytes, &bytes) >= 0 && (BYTE *)s->Buffer >= (BYTE *)s &&
        (BYTE *)s->Buffer + s->Length <= (BYTE *)s + bytes) {
        int l = min(N(cmdline) - 1, s->Length / 2);
        memcpy(cmdline, s->Buffer, l * 2);
        cmdline[l] = 0;
    }
    free(s);
}
static bool endWindow(Process *p) {
    DWORD pid = 0;
    if (!allowed(p)) {
        toast(L"Protected or unavailable process.");
        return false;
    }
    if (!bindingFor(p)->window || !GetWindowThreadProcessId(bindingFor(p)->window, &pid) || pid != p->pid) {
        toast(L"No window to close. Force kill is available separately.");
        return false;
    }
    if (!PostMessageW(bindingFor(p)->window, WM_CLOSE, 0, 0)) {
        if (GetLastError() == ERROR_ACCESS_DENIED)
            adminOffer();
        else
            failure(L"Close failed", GetLastError());
        return false;
    }
    toast(L"Close requested for %ls. Unsaved work may require attention.", processName(p));
    return true;
}

#include "tasks.h"
typedef struct {
    U key;
    HANDLE h;
} Held;
static Held held[4096];
static int nh;
static int resumeOwned(U key) {
    int n = 0;
    for (int i = nh - 1; i >= 0; i--) {
        if (key && held[i].key != key)
            continue;
        HANDLE h = held[i].h;
        if (WaitForSingleObject(h, 0) == WAIT_TIMEOUT && ResumeThread(h) == (DWORD)-1)
            continue;
        CloseHandle(h);
        held[i] = held[--nh];
        n++;
    }
    return n;
}
static void suspendOwned(Process *p) {
    if (!allowed(p) || p->group == 2) {
        toast(L"Suspension blocked for Windows or protected processes.");
        return;
    }
    each (i, nh)
        if (held[i].key == p->key) {
            toast(L"Already suspended by Taskmgr++.");
            return;
        }
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (s == INVALID_HANDLE_VALUE)
        return;
    THREADENTRY32 e = {sizeof(e)};
    int before = nh;
    bool failed = false;
    if (Thread32First(s, &e)) {
        do {
            if (e.th32OwnerProcessID != p->pid)
                continue;
            HANDLE h = OpenThread(THREAD_QUERY_LIMITED_INFORMATION | THREAD_SUSPEND_RESUME | SYNCHRONIZE,
                                  FALSE, e.th32ThreadID);
            if (!h || nh >= N(held) || GetProcessIdOfThread(h) != p->pid || !live(p) ||
                SuspendThread(h) == (DWORD)-1) {
                if (h)
                    CloseHandle(h);
                failed = true;
                break;
            }
            held[nh++] = (Held){p->key, h};
        } while (Thread32Next(s, &e));
    }
    CloseHandle(s);
    if (failed || nh == before) {
        resumeOwned(p->key);
        toast(L"Could not suspend process. Check permissions.");
    } else
        toast(L"%d threads suspended. Resume before closing Taskmgr++.", nh - before);
}
static void updatePropertyAge(void) {
    if (inspectedSince && overlay == PROPERTIES)
        property_age(&book, inspectedSince, wallClock);
}
static void properties(Process *p) {
    W text[512];
    startPopup(PROPERTIES, L"Process properties", -1, -1);
    fmt(text, L"%.220ls   /   PID %lu   /   Parent %lu", processName(p), p->pid, p->ppid);
    explain(text);
    inspectedSince = p->start;
    FILETIME ft, local;
    SYSTEMTIME tm;
    LocalStart_g start = {0};
    memcpy(&ft, &p->start, 8);
    if (p->start && FileTimeToLocalFileTime(&ft, &local) && FileTimeToSystemTime(&local, &tm))
        start = (LocalStart_g){tm.wYear, tm.wMonth, tm.wDay, tm.wHour, tm.wMinute, tm.wSecond};
    bool path = pathOf(p, targetPath, N(targetPath));
    getCommand(p);
    property_lines(DIALOG_OUTPUT, p->threads, p->time, start, path, cmdline[0] != 0);
    updatePropertyAge();
}
static void jump(DWORD pid) {
    pageTo(5);
    int index = locate_process(RECORDS, INTS(views, nv), pid);
    if (index < 0)
        toast(L"Process has exited.");
    else {
        desk.cursor_g = index;
        reveal();
    }
}
static struct {
    SC_HANDLE handle;
    RestartWindow_g timer;
    W name[N(svcTarget)];
    bool closeAfter;
} serviceJob;

static void serviceResult(DWORD error, const W *name) {
    bool denied = error == ERROR_ACCESS_DENIED;
    switch (action_feedback(error != 0, denied, denied && isAdministrator()).tag) {
    case Feedback_g_Protected_g_k: toast(L"Access denied. Target may be protected."); break;
    case Feedback_g_OfferAdmin_g_k: adminOffer(); break;
    case Feedback_g_Failure_g_k: failure(L"Service", error); break;
    case Feedback_g_Sent_g_k: toast(L"Request sent to %ls.", name); break;
    }
    desk.refresh_g = true;
}

static void pollService(U tick) {
    if (!serviceJob.handle || tick < serviceJob.timer.next_g)
        return;
    SERVICE_STATUS status;
    DWORD error = 0;
    if (!QueryServiceStatus(serviceJob.handle, &status))
        error = GetLastError();
    else {
        ServicePoll_g step = poll_service(tick, serviceJob.timer.deadline_g, status.dwCurrentState == SERVICE_STOPPED,
                                          status.dwCurrentState == SERVICE_STOP_PENDING);
        if (step.action_g.tag == ServiceAction_g_Wait_g_k) {
            serviceJob.timer.next_g = step.next_g;
            return;
        }
        if (step.action_g.tag != ServiceAction_g_Start_g_k)
            error = ERROR_SERVICE_REQUEST_TIMEOUT;
        else if (!StartServiceW(serviceJob.handle, 0, NULL))
            error = GetLastError();
    }
    CloseServiceHandle(serviceJob.handle);
    serviceJob.handle = NULL;
    serviceResult(error, serviceJob.name);
    if (serviceJob.closeAfter)
        quitting = true;
}

static void changeService(int cmd) {
    if (serviceJob.handle) {
        toast(L"Service restart already in progress.");
        return;
    }
    ServicePlan_g plan = service_plan(cmd);
    SC_HANDLE sc = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    DWORD access = SERVICE_QUERY_STATUS | (plan.start_g ? SERVICE_START : 0) |
                   (plan.stop_g ? SERVICE_STOP : 0);
    SC_HANDLE s = sc ? OpenServiceW(sc, svcTarget, access) : NULL;
    DWORD err = s ? 0 : GetLastError();
    if (sc)
        CloseServiceHandle(sc);
    SERVICE_STATUS status = {0};
    if (s && plan.stop_g && !ControlService(s, SERVICE_CONTROL_STOP, &status))
        err = GetLastError();
    if (s && !err && plan.wait_g) {
        serviceJob.handle = s;
        serviceJob.timer = service_window(GetTickCount64());
        copy(serviceJob.name, svcTarget);
        toast(L"Restarting %ls...", serviceJob.name);
        pollService(serviceJob.timer.next_g);
        return;
    }
    if (s && !err && plan.start_g && !StartServiceW(s, 0, NULL))
        err = GetLastError();
    if (s)
        CloseServiceHandle(s);
    serviceResult(err, svcTarget);
}
static void setOption(int id) {
    SettingChange_g effect = change_setting(prefs, id, ownedSession);
    prefs = effect.state_g;
    switch (effect.effect_g.tag) {
    case SettingEffect_g_None_g_k: break;
    case SettingEffect_g_Theme_g_k:
        nextTheme();
        colors();
        toast(L"Theme    %ls", iniName);
        break;
    case SettingEffect_g_Release_g_k:
        changed |= release_hold(&desk);
        break;
    case SettingEffect_g_Pulses_g_k:
        exitCursor = clear_departures(DEPARTED);
        clear_pulses(SAMPLES);
        break;
    case SettingEffect_g_Font_g_k:
        nextFont();
        break;
    case SettingEffect_g_Resize_g_k:
        setFont();
        syncLayout();
        break;
    case SettingEffect_g_Save_g_k:
        config(true);
        break;
    case SettingEffect_g_Reset_g_k:
        copy(iniName, L"Carbon");
        faceIndex = 0;
        colors();
        setFont();
        syncLayout();
        break;
    case SettingEffect_g_Folder_g_k:
        shell(folder, NULL);
        break;
    case SettingEffect_g_StopTrace_g_k:
        stopIO();
        toast(L"Per-process I/O monitoring off.");
        break;
    case SettingEffect_g_StartTrace_g_k: {
        ULONG err = startIO();
        if (err == ERROR_ACCESS_DENIED || err == ERROR_PRIVILEGE_NOT_HELD)
            adminOffer();
        else if (err)
            failure(L"ETW unavailable", err);
        else
            toast(L"Per-process I/O on for this session.");
        break;
    }
    }
    desk.refresh_g = true;
    changed = true;
}
static W approvedName[512], approvedCommand[4096];
static int approvedType, approvedState;
static void requestStartup(Row *r) {
    if (!r || !r->val[1]) {
        shell(L"ms-settings:startupapps", NULL);
        return;
    }
    copy(approvedName, value(r, 0));
    copy(approvedCommand, value(r, 3));
    approvedState = (int)r->val[1];
    approvedType = r->ref;
    W question[640];
    fmt(question, L"%ls %.200ls for future sign-ins?   (%ls)", approvedState == 1 ? L"Disable" : L"Enable",
        approvedName, value(r, 2));
    confirmOp(A_CHANGE_STARTUP, L"Startup apps", question);
}
static void changeStartup(void) {
    tabdata();
    StartupChange_g change = startup_change(desk.page_g, RECORDS, (sl_u16){(gs_u16 *)arena, used},
                                             approvedType, approvedState, wideSpan(approvedName),
                                             wideSpan(approvedCommand));
    desk.refresh_g = true;
    if (change.tag == StartupChange_g_Stale_g_k) {
        toast(L"Startup registration changed. Refresh and try again.");
        return;
    }
    HKEY key;
    LONG e = RegOpenKeyExW(startupHive(approvedType), approvalKey(approvedType), 0,
                           KEY_QUERY_VALUE | KEY_SET_VALUE, &key);
    if (!e) {
        DWORD v[3] = {0};
        DWORD size = sizeof(v), type = 0;
        e = RegQueryValueExW(key, approvedName, NULL, &type, (BYTE *)v, &size);
        if (!e && size == 12 && type == REG_BINARY && v[0] == (approvedState == 1 ? 2u : 3u)) {
            v[0] = change.tag == StartupChange_g_Disable_g_k ? 3 : 2;
            v[1] = v[2] = 0;
            if (v[0] == 3) {
                FILETIME ft;
                GetSystemTimeAsFileTime(&ft);
                memcpy(v + 1, &ft, 8);
            }
            e = RegSetValueExW(key, approvedName, 0, REG_BINARY, (const BYTE *)v, 12);
        } else
            e = ERROR_INVALID_DATA;
        RegCloseKey(key);
    }
    if (e == ERROR_ACCESS_DENIED)
        adminOffer();
    else if (e)
        failure(L"Startup", e);
    else if (readStatus(approvedType, approvedName) == -approvedState)
        toast(L"Startup setting updated.");
    else
        toast(L"Could not verify state. Check Windows Startup Apps.");
}
static void menuOpen(int kind, int x, int y) {
    Row *r = selected();
    targetKey = r ? r->key : 0;
    release_group();
    startPopup(kind, kind == PALETTE ? L"Commands" : L"Actions", x, y);
    bool header = r && process_table(desk.page_g) && r->child < 0;
    if (r && process_table(desk.page_g) && kind != PALETTE)
        lstrcpynW((W *)book.title_g.e, value(r, 0), N(book.title_g.e));
    if (r && desk.page_g == 6)
        copy(svcTarget, value(r, 0));
    build_menu(DIALOG_OUTPUT, desk.page_g, kind == PALETTE, r != NULL, header, header && captureGroup(r),
               nm != 0, r && r->pid, desk.page_g == 3 && r ? (int)r->val[1] : 0, r ? r->ref : 0);
}
static HANDLE waitRestart;
static U restartTimeout;
static W restartPath[2048];
static void processSetting(Process *p, Request_g op) {
    HANDLE h = checked(p, PROCESS_SET_INFORMATION);
    if (!h) {
        adminOffer();
        return;
    }
    bool ok = false;
    if (op.kind_g.tag == Operation_g_SetClass_g_k) {
        static const DWORD classes[] = {IDLE_PRIORITY_CLASS, BELOW_NORMAL_PRIORITY_CLASS, NORMAL_PRIORITY_CLASS,
                                         ABOVE_NORMAL_PRIORITY_CLASS, HIGH_PRIORITY_CLASS};
        if ((unsigned)op.kind_g.u.v_SetClass_g.index_g < N(classes)) {
            DWORD priority = classes[op.kind_g.u.v_SetClass_g.index_g];
            ok = SetPriorityClass(h, priority) && GetPriorityClass(h) == priority;
        }
    } else {
        DWORD_PTR mask, all;
        if (GetProcessAffinityMask(h, &mask, &all)) {
            DWORD_PTR next = affinity_change(op.kind_g.u.v_SetMask_g.command_g, mask, all);
            ok = next && SetProcessAffinityMask(h, next) && GetProcessAffinityMask(h, &mask, &all) && mask == next;
        }
    }
    CloseHandle(h);
    toast(ok ? L"Process setting updated." : L"Cannot apply that setting.");
    desk.refresh_g = true;
}
static void executeAction(int cmd, int approval) {
    W buf[2200];
    Row *r = selected();
    Process *p = procByKey(targetKey);
    CommandContext_g c = {desk.page_g, approval, r ? r->pid : 0, r && r->key == targetKey, p != NULL,
                          waitRestart != NULL, p ? p->pid : 0};
    Request_g op = command_request(cmd, c);
    if (op.verify_g && (!p || !live(p))) {
        toast(L"Cannot verify target. It has exited or is protected.");
        return;
    }
    switch (op.kind_g.tag) {
    case Operation_g_Ignore_g_k: return;
    case Operation_g_Notice_g_k: showNotice(op.kind_g.u.v_Notice_g.id_g); return;
    case Operation_g_Hit_g_k: hit(op.kind_g.u.v_Hit_g.id_g, false); return;
    case Operation_g_Setting_g_k: setOption(op.kind_g.u.v_Setting_g.index_g); return;
    case Operation_g_Startup_g_k: changeStartup(); return;
    case Operation_g_Admin_g_k:
        if (!shellApi() || (INT_PTR)api_ShellExecuteW(win, L"runas", exe, NULL, folder, SW_SHOWNORMAL) <= 32)
            toast(L"Administrator window cancelled.");
        return;
    case Operation_g_Service_g_k: changeService(op.kind_g.u.v_Service_g.command_g); return;
    case Operation_g_Restart_g_k:
        if (p && pathOf(p, restartPath, N(restartPath))) {
            HANDLE h = checked(p, 0);
            if (h && endWindow(p)) {
                waitRestart = h;
                restartTimeout = now + 15000;
            } else if (h)
                CloseHandle(h);
            return;
        }
        // fall through
    case Operation_g_Reject_g_k: toast(L"Action cancelled. Verify target."); return;
    case Operation_g_ConfirmAdmin_g_k:
        confirmOp(A_ADMIN, L"Administrator", L"Open a separate elevated Taskmgr++ window?");
        return;
    case Operation_g_Reduce_g_k: reviewReduction(op.kind_g.u.v_Reduce_g.scope_g, p); return;
    case Operation_g_Run_g_k: startPopup(RUN, L"Run new task  /  Application or path", -1, -1); return;
    case Operation_g_End_g_k: beginTask(op.kind_g.u.v_End_g.command_g, p); return;
    case Operation_g_StartupReview_g_k: requestStartup(r); return;
    case Operation_g_StartSettings_g_k: shell(L"ms-settings:startupapps", NULL); return;
    case Operation_g_StartupFolder_g_k: shell(L"shell:startup", NULL); return;
    case Operation_g_EventViewer_g_k: shell(L"eventvwr.msc", NULL); return;
    case Operation_g_Events_g_k: {
        EventFilter_g f = update_filter((EventFilter_g){eventOffset, eventKind, eventLevel, eventHours}, op.kind_g.u.v_Events_g.id_g);
        eventOffset = f.offset_g;
        eventKind = f.source_g;
        eventLevel = f.level_g;
        eventHours = f.hours_g;
        desk.refresh_g = true;
        desk.top_g = desk.cursor_g = 0;
        desk.selected_g = 0;
        return;
    }
    case Operation_g_ServiceReview_g_k: {
        ServicePlan_g plan = service_plan(op.kind_g.u.v_ServiceReview_g.command_g);
        fmt(buf, L"%ls %ls? Dependent services will not be stopped automatically.",
            (W *)plan.action_g.units_g.e, svcTarget);
        confirmOp(op.kind_g.u.v_ServiceReview_g.command_g, L"Service control", buf);
        return;
    }
    case Operation_g_Jump_g_k:
        jump(op.kind_g.u.v_Jump_g.pid_g);
        return;
    case Operation_g_Expand_g_k:
        ncollapsed = select_command(&desk, op.kind_g, KEYS(collapsed, N(collapsed)), ncollapsed, targetKey);
        exitCursor = clear_departures(DEPARTED);
        desk.refresh_g = true;
        return;
    case Operation_g_NeedSelection_g_k: toast(L"Select an individual process first."); return;
    }
    if (!p)
        return;
    switch (op.kind_g.tag) {
    case Operation_g_CopyPid_g_k: fmt(buf, L"%lu", p->pid); clip(buf); return;
    case Operation_g_Mark_g_k: nm = select_command(&desk, op.kind_g, KEYS(marks, N(marks)), nm, targetKey); changed = true; return;
    case Operation_g_Pin_g_k:
        exitCursor = clear_departures(DEPARTED);
        np = select_command(&desk, op.kind_g, KEYS(pins, N(pins)), np, targetKey);
        desk.refresh_g = true;
        return;
    case Operation_g_Properties_g_k: properties(p); return;
    case Operation_g_CopyCommand_g_k: clip(cmdline); return;
    case Operation_g_CopyPath_g_k:
    case Operation_g_Folder_g_k:
        if (pathOf(p, targetPath, N(targetPath))) {
            if (op.kind_g.tag == Operation_g_CopyPath_g_k)
                clip(targetPath);
            else {
                fmt(buf, L"/select,\"%ls\"", targetPath);
                shell(L"explorer.exe", buf);
            }
        } else
            toast(L"Path unavailable.");
        return;
    case Operation_g_Switch_g_k: {
        DWORD owner = 0;
        if (bindingFor(p)->window && GetWindowThreadProcessId(bindingFor(p)->window, &owner) && owner == p->pid) {
            if (IsIconic(bindingFor(p)->window))
                ShowWindowAsync(bindingFor(p)->window, SW_RESTORE);
            SetForegroundWindow(bindingFor(p)->window);
        } else
            toast(L"No visible window.");
        return;
    }
    case Operation_g_RestartReview_g_k:
        fmt(buf,
            L"Close %.160ls and launch its executable without arguments after it exits? Requires a visible "
            L"app window.",
            processName(p));
        confirmOp(cmd, L"Restart application", buf);
        return;
    case Operation_g_Suspend_g_k: suspendOwned(p); return;
    case Operation_g_Resume_g_k:
        toast(L"Resumed %d threads held by this instance.", resumeOwned(p->key));
        return;
    case Operation_g_Priority_g_k:
        startPopup(MENU, L"Set priority", -1, -1);
        priority_menu(DIALOG_OUTPUT);
        return;
    case Operation_g_Affinity_g_k: {
        DWORD_PTR mask, all;
        if (!GetProcessAffinityMask(bindingFor(p)->handle, &mask, &all)) {
            adminOffer();
            return;
        }
        startPopup(MENU, L"Affinity    /    Logical CPUs", -1, -1);
        affinity_menu(DIALOG_OUTPUT, mask, all);
        return;
    }
    case Operation_g_SetClass_g_k:
    case Operation_g_SetMask_g_k: processSetting(p, op); return;
    }
}
static void action(int cmd) {
    executeAction(cmd, 0);
}
