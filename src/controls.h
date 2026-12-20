// SPDX-License-Identifier: GPL-3.0-only
// Process actions are bound to an identity, never to a row number.
enum {
    A_SWITCH = 200,
    A_CLOSE,
    A_FORCE,
    A_TREE,
    A_RESTART,
    A_SUSPEND,
    A_RESUME,
    A_PRIORITY,
    A_AFFINITY,
    A_FOLDER,
    A_PROPS,
    A_DETAILS,
    A_PID,
    A_PATH,
    A_PIN,
    A_MARK,
    A_BULK,
    A_RUN,
    A_ADMIN,
    A_SELECT,
    A_NAMES,
    A_SYS,
    A_SERVICE_START,
    A_SERVICE_STOP,
    A_SERVICE_RESTART,
    A_PREV,
    A_NEXT,
    A_LOG,
    A_SEV,
    A_TIME,
    A_OPENLOG,
    A_STARTUP,
    A_SHOWDIR,
    A_RELOAD,
    A_DISMISS,
    A_CMDLINE,
    A_EXPAND,
    A_HELP,
    A_SHOWTHEMES,
    A_CHANGE_STARTUP,
    A_REDUCE,
    A_REDUCE_ONE,
    A_REDUCE_MARKED,
    A_REDUCE_APPLY,
    A_REDUCE_TOGGLE,
    A_LICENSE_TASKMGR,
    A_LICENSE_GOOSE,
    A_LICENSE_LLVM,
    A_LICENSE_MINGW,
    A_GROUP_END,
    A_GROUP_FORCE,
    A_GROUP_TREE,
    A_GROUP_REDUCE,
    A_GROUP_MARK,
    A_MARKED_END,
    A_TASK_WAIT,
    A_TASK_END,
    A_TASK_KILL,
    A_TASK_ADMIN
};
enum {
    MENU = 1,
    PALETTE,
    SEARCH,
    RUN,
    CONFIRM,
    PROPERTIES,
    HELP,
    REDUCE_REVIEW,
    REDUCE_RUNNING,
    REDUCE_RESULT,
    TASK_REVIEW,
    TASK_RESULT
};
typedef struct {
    int id;
    W text[140];
} Option;
static Option localOpts[140], *opts = localOpts;
static int optionCapacity = N(localOpts);
static int no, choice, overlay, ox, oy, ow, oh, onscreen, baseopt;
static W menuTitle[140], entry[2048], body[MAXCOL][600], cmdline[32768], targetPath[2048];
static const W *noteText[768];
static W *licenseText;
static int nbod, noteOffset, noteLimit, notePage;
static U targetKey;
static int confirmed;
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
        nbod = 0;
    }
    if (opts != localOpts)
        free(opts);
    opts = localOpts;
    optionCapacity = N(localOpts);
    no = 0;
}
static void releaseReduction(void);
static void finishReduction(bool stop);
static void dismissPanel(void) {
    releaseOptions();
    overlay = 0;
    pressed = 0;
    changed = true;
    hot = 0;
    entry[0] = 0;
}
static void clearPopup(void) {
    if (overlay == REDUCE_RUNNING) {
        finishReduction(true);
        return;
    }
    if (overlay == REDUCE_REVIEW)
        releaseReduction();
    releaseTask();
    releaseGroup();
    dismissPanel();
}
static void startPopup(int m, const W *title, int x, int y) {
    // A new operation must never be displaced by an earlier close request.
    if (m != TASK_REVIEW && m != TASK_RESULT)
        releaseTask();
    releaseOptions();
    overlay = m;
    inspectedSince = 0;
    copy(menuTitle, title);
    no = choice = baseopt = nbod = 0;
    noteOffset = noteLimit = notePage = 0;
    pressed = 0;
    ox = x;
    oy = y;
    entry[0] = 0;
    changed = true;
}
static void option(int cmd, const W *label) {
    if (no >= optionCapacity)
        return;
    opts[no].id = cmd;
    copy(opts[no].text, label);
    no++;
}
static void explain(const W *s) {
    if (!*s || nbod >= N(body))
        return;
    // The two long process strings already live for the lifetime of the dialog.
    // Keep each logical line intact so resizing can reflow the text.
    if (s == cmdline || s == targetPath)
        noteText[nbod] = s;
    else {
        copy(body[nbod], s);
        noteText[nbod] = body[nbod];
    }
    nbod++;
}
// The original UTF-8 notices are available even in the standalone EXE.
static const struct {
    int resource;
    const W *label, *title;
} notices[] = {
    {203, L"Taskmgr++   /   GPL v3 only", L"Taskmgr++    /    GNU GPL v3 only"},
    {201, L"Goose       /   Apache 2.0", L"Goose    /    Apache 2.0"},
    {202, L"LLVM        /   License & terms", L"LLVM    /    Apache 2.0 with LLVM exceptions"},
    {204, L"MinGW-w64   /   Runtime notices", L"MinGW-w64    /    Runtime notices"},
};
_Static_assert(N(notices) == A_LICENSE_MINGW - A_LICENSE_TASKMGR + 1, "license command range");
static void showLicenses(void) {
    startPopup(MENU, L"Licenses", -1, -1);
    explain(L"\u00a9 2026 " APP_DEVELOPER L" and contributors");
    explain(L"Redistribution under GPL v3 only.");
    explain(L"No warranty.");
    each (i, N(notices))
        option(A_LICENSE_TASKMGR + i, notices[i].label);
    option(A_DISMISS, L"Close");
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
    for (W *p = text; *p;) {
        if (nbod == N(noteText)) {
            clearPopup();
            toast(L"License too long to display.");
            return;
        }
        W *end = wcschr(p, L'\n');
        if (end) {
            *end = 0;
            if (end > p && end[-1] == L'\r')
                end[-1] = 0;
        }
        noteText[nbod++] = *p ? p : L" ";
        if (!end)
            break;
        p = end + 1;
    }
    option(A_DISMISS, L"Close");
}
static void confirmOp(int cmd, const W *title, const W *text) {
    startPopup(CONFIRM, title, -1, -1);
    confirmed = cmd;
    explain(text);
    option(A_DISMISS, L"Cancel   [Esc]");
    option(800 + cmd, L"Confirm");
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
    if ((INT_PTR)ShellExecuteW(win, L"open", target, args, NULL, SW_SHOWNORMAL) <= 32)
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
    return p && p->handle && QueryFullProcessImageNameW(p->handle, 0, buf, &len);
}
static bool live(Process *p) {
    return p && p->handle && p->start && created(p->handle) == p->start &&
           WaitForSingleObject(p->handle, 0) == WAIT_TIMEOUT;
}
static bool allowed(Process *p) {
    BOOL critical = TRUE;
    return live(p) && p->pid > 4 && p->pid != GetCurrentProcessId() &&
           IsProcessCritical(p->handle, &critical) && !critical;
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
    f(p->handle, 60, NULL, 0, &bytes);
    if (bytes < sizeof(UNICODE_STRING) || bytes > 131072)
        return;
    UNICODE_STRING *s = malloc(bytes);
    if (s && f(p->handle, 60, s, bytes, &bytes) >= 0 && (BYTE *)s->Buffer >= (BYTE *)s &&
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
    if (!p->window || !GetWindowThreadProcessId(p->window, &pid) || pid != p->pid) {
        toast(L"No window to close. Force kill is available separately.");
        return false;
    }
    if (!PostMessageW(p->window, WM_CLOSE, 0, 0)) {
        if (GetLastError() == ERROR_ACCESS_DENIED)
            adminOffer();
        else
            failure(L"Close failed", GetLastError());
        return false;
    }
    toast(L"Close requested for %ls. Unsaved work may require attention.", p->name);
    return true;
}
static bool inTree(Process *p, Process *root) {
    for (int i = 0; i < count && p; i++) {
        if (p == root)
            return true;
        int j = findProc(p->ppid);
        if (j < 0 || !pr[j].start || pr[j].start > p->start || p->ppid == p->pid)
            break;
        p = &pr[j];
    }
    return false;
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
static int uptimeLine;
static void updatePropertyAge(void) {
    if (!inspectedSince || overlay != PROPERTIES || uptimeLine >= nbod)
        return;
    W age[40];
    lifetime(age, N(age), age_seconds(inspectedSince, wallClock));
    fmt(body[uptimeLine], L"Uptime    %ls", age);
}
static void properties(Process *p) {
    W text[512];
    startPopup(PROPERTIES, L"Process properties", -1, -1);
    fmt(text, L"%.220ls   /   PID %lu   /   Parent %lu", p->name, p->pid, p->ppid);
    explain(text);
    fmt(text, L"%lu threads    CPU time %.2f seconds", p->threads, p->time / 1e7);
    explain(text);
    inspectedSince = p->start;
    uptimeLine = nbod;
    explain(L"Uptime    N/A");
    updatePropertyAge();
    FILETIME ft, local;
    SYSTEMTIME tm;
    memcpy(&ft, &p->start, 8);
    if (p->start && FileTimeToLocalFileTime(&ft, &local) && FileTimeToSystemTime(&local, &tm)) {
        fmt(text, L"Started   %04d-%02d-%02d   %02d:%02d:%02d", tm.wYear, tm.wMonth, tm.wDay, tm.wHour,
            tm.wMinute, tm.wSecond);
        explain(text);
    }
    explain(L"Path");
    if (pathOf(p, targetPath, N(targetPath)))
        explain(targetPath);
    else
        explain(L"Access denied");
    getCommand(p);
    explain(L"Command line");
    explain(cmdline[0] ? cmdline : NA);
    option(A_DISMISS, L"Close");
    option(A_PID, L"Copy PID");
    option(A_PATH, L"Copy path");
    if (cmdline[0])
        option(A_CMDLINE, L"Copy command line");
}
static void jump(DWORD pid) {
    pageTo(5);
    each (i, nv)
        if (at(i) && at(i)->pid == pid) {
            cur = i;
            reveal();
            return;
        }
    toast(L"Process has exited.");
}
static void changeService(int cmd) {
    SC_HANDLE sc = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    DWORD access = SERVICE_QUERY_STATUS | (cmd != A_SERVICE_STOP ? SERVICE_START : 0) |
                   (cmd != A_SERVICE_START ? SERVICE_STOP : 0);
    SC_HANDLE s = sc ? OpenServiceW(sc, svcTarget, access) : NULL;
    DWORD err = s ? 0 : GetLastError();
    SERVICE_STATUS status = {0};
    if (s && cmd != A_SERVICE_START && !ControlService(s, SERVICE_CONTROL_STOP, &status))
        err = GetLastError();
    if (s && !err && cmd == A_SERVICE_RESTART) {
        int n = 50;
        while (n-- && QueryServiceStatus(s, &status) && status.dwCurrentState == SERVICE_STOP_PENDING)
            Sleep(100);
        if (status.dwCurrentState != SERVICE_STOPPED)
            err = ERROR_SERVICE_REQUEST_TIMEOUT;
    }
    if (s && !err && cmd != A_SERVICE_STOP && !StartServiceW(s, 0, NULL))
        err = GetLastError();
    if (s)
        CloseServiceHandle(s);
    if (sc)
        CloseServiceHandle(sc);
    if (err == ERROR_ACCESS_DENIED)
        adminOffer();
    else if (err)
        failure(L"Service", err);
    else
        toast(L"Request sent to %ls.", svcTarget);
    refresh = true;
}
static void setOption(int id) {
    switch (id) {
    case 0:
        nextTheme();
        colors();
        toast(L"Theme    %ls", iniName);
        break;
    case 10:
        autoFreeze = !autoFreeze;
        releaseHold();
        break;
    case 11:
        highlights = !highlights;
        clearExits();
        each (i, count) {
            pr[i].arrivedUntil = 0;
            pr[i].burstUntil = 0;
        }
        break;
    case 12:
        adaptive = !adaptive;
        break;
    case 9:
        nextFont();
        break;
    case 1:
        graphmode = (graphmode + 1) % 3;
        break;
    case 2:
        span = span == 30 ? 60 : span == 60 ? 120 : span == 120 ? 300 : span == 300 ? 600 : 30;
        break;
    case 3:
        fontSize = fontSize >= 22 ? 12 : fontSize + 1;
        setFont();
        syncLayout();
        break;
    case 4:
        heat = !heat;
        break;
    case 5:
        config(true);
        break;
    case 6:
        copy(iniName, L"Carbon");
        faceIndex = 0;
        autoFreeze = highlights = adaptive = true;
        fontSize = 14;
        colors();
        span = 60;
        graphmode = 0;
        heat = true;
        setFont();
        syncLayout();
        break;
    case 7:
        shell(folder, NULL);
        break;
    case 8:
        if (ownedSession) {
            stopIO();
            toast(L"Per-process I/O monitoring off.");
        } else {
            ULONG err = startIO();
            if (err == ERROR_ACCESS_DENIED || err == ERROR_PRIVILEGE_NOT_HELD)
                adminOffer();
            else if (err)
                failure(L"ETW unavailable", err);
            else
                toast(L"Per-process I/O on for this session.");
        }
        break;
    }
    refresh = true;
    changed = true;
}
static const W *names[] = {L"Processes", L"Performance", L"App history", L"Startup",     L"Users",
                           L"Details",   L"Services",    L"Network",     L"System info", L"Event log",
                           L"Settings",  L"Statistics",  L"About"};
_Static_assert(N(names) == PAGE_COUNT, "all pages need navigation titles");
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
    bool same = false;
    each (i, nrows)
        if (rows[i].ref == approvedType && rows[i].val[1] == approvedState &&
            !wcscmp(approvedName, value(rows + i, 0)) && !wcscmp(approvedCommand, value(rows + i, 3)))
            same = true;
    refresh = true;
    if (!same || page != 3) {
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
            v[0] = approvedState == 1 ? 3 : 2;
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
static void processOptions(void) {
    option(A_SWITCH, L"Switch to");
    option(A_CLOSE, L"End task                 F9");
    option(A_FORCE, L"Force kill         Shift+F9");
    option(A_TREE, L"End process tree");
    option(A_RESTART, L"Restart application");
    option(A_SUSPEND, L"Suspend");
    option(A_RESUME, L"Resume");
    option(A_REDUCE_ONE, L"Reduce memory for this process");
    if (nm)
        option(A_REDUCE_MARKED, L"Reduce memory for marked");
    option(A_PRIORITY, L"Set priority               ›");
    option(A_AFFINITY, L"Set affinity               ›");
    option(A_FOLDER, L"Open file location");
    option(A_PROPS, L"Properties");
    option(A_DETAILS, L"Go to details");
    option(A_PID, L"Copy PID");
    option(A_PATH, L"Copy path");
    option(A_PIN, L"Pin / unpin");
    option(A_MARK, L"Mark / unmark          Space");
    option(A_BULK, L"Bulk kill marked");
}
static void menuOpen(int kind, int x, int y) {
    Row *r = selected();
    targetKey = r ? r->key : 0;
    releaseGroup();
    startPopup(kind, kind == PALETTE ? L"Commands" : L"Actions", x, y);
    if (kind == PALETTE) {
        each (i, PAGE_COUNT)
            option(20 + i, names[i]);
        option(A_RUN, L"Run new task");
        option(A_REDUCE, L"Reduce memory for my apps     Ctrl+R");
        option(4, L"Toggle sidebar");
        if (!onReport())
            option(5, L"Freeze / resume order");
        option(6, L"Mini mode");
        if (!onReport())
            option(7, L"Search");
        option(500, L"Next theme              Ctrl+T");
        option(A_ADMIN, L"Open as administrator");
        option(13, L"Keyboard help");
    }
    if (r && (page == 0 || page == 5)) {
        if (r->child < 0) {
            option(A_EXPAND, L"Expand / collapse group");
            if (captureGroup(r)) {
                option(A_GROUP_END, L"End task                 F9");
                option(A_GROUP_FORCE, L"Force kill group   Shift+F9");
                option(A_GROUP_TREE, L"End process tree");
                option(A_GROUP_REDUCE, L"Reduce memory for group");
                option(A_GROUP_MARK, L"Mark all processes");
            }
        } else
            processOptions();
        if (kind != PALETTE) {
            copy(menuTitle, value(r, 0));
            option(A_RUN, L"Run new task");
        }
    } else if (page == 6 && r) {
        copy(svcTarget, value(r, 0));
        option(A_SERVICE_START, L"Start service");
        option(A_SERVICE_STOP, L"Stop service");
        option(A_SERVICE_RESTART, L"Restart service");
        if (r->pid)
            option(A_DETAILS, L"Go to details");
    } else if (page == 9) {
        option(A_OPENLOG, L"Open Event Viewer");
        option(A_LOG, L"Change log");
        option(A_SEV, L"Filter level");
        option(A_TIME, L"Filter time");
        option(A_NEXT, L"Older events");
        option(A_PREV, L"Newer events");
    } else if (page == 3) {
        if (r && r->val[1])
            option(A_CHANGE_STARTUP, r->val[1] == 1 ? L"Disable startup item" : L"Enable startup item");
        option(A_STARTUP, L"Windows Startup Apps");
        option(A_SHOWDIR, L"Open user Startup folder");
    } else if (page == 7 && r && r->pid)
        option(A_DETAILS, L"Go to details");
    else if (page == 10 && r)
        option(500 + r->ref, L"Change / activate");
    if (page == STATISTICS) {
        option(16, L"Toggle memory map         M");
        option(18, L"Inspect Other private     O");
    }
    if (page == ABOUT)
        option(19, L"Licenses                  L");
    if (onReport())
        option(15, L"Copy summary          Ctrl+C");
    option(A_RELOAD, L"Refresh                  F5");
    if (kind != PALETTE) {
        if (page == 1)
            option(A_REDUCE, L"Reduce memory          Ctrl+R");
        option(12, L"All commands         Ctrl+K");
    }
}
static HANDLE waitRestart;
static U restartTimeout;
static W restartPath[2048];
static void action(int cmd) {
    W buf[2200];
    Row *r = selected();
    Process *p = procByKey(targetKey);
    if (cmd == A_DISMISS)
        return;
    if (cmd >= A_LICENSE_TASKMGR && cmd <= A_LICENSE_MINGW) {
        showNotice(cmd);
        return;
    }
    if (cmd < 200) {
        hit(cmd, false);
        return;
    }
    if (cmd >= 800 && cmd == 800 + confirmed) {
        cmd -= 800;
        if (cmd == A_CHANGE_STARTUP) {
            changeStartup();
            return;
        }
        if (cmd == A_ADMIN) {
            if ((INT_PTR)ShellExecuteW(win, L"runas", exe, NULL, folder, SW_SHOWNORMAL) <= 32)
                toast(L"Administrator window cancelled.");
            return;
        }
        if (cmd >= A_SERVICE_START && cmd <= A_SERVICE_RESTART) {
            changeService(cmd);
            return;
        }
        if (cmd == A_RESTART && p && live(p) && !waitRestart && pathOf(p, restartPath, N(restartPath))) {
            HANDLE h = checked(p, 0);
            if (h && endWindow(p)) {
                waitRestart = h;
                restartTimeout = now + 15000;
            } else if (h)
                CloseHandle(h);
            return;
        }
        toast(L"Action cancelled. Verify target.");
        return;
    }
    if (cmd >= 500 && cmd < 513) {
        setOption(cmd - 500);
        return;
    }
    if (cmd == A_ADMIN) {
        confirmOp(cmd, L"Administrator", L"Open a separate elevated Taskmgr++ window?");
        return;
    }
    if (cmd == A_REDUCE || cmd == A_REDUCE_ONE || cmd == A_REDUCE_MARKED) {
        reviewReduction(cmd, p);
        return;
    }
    if (cmd == A_RUN) {
        startPopup(RUN, L"Run new task  /  Application or path", -1, -1);
        return;
    }
    if (cmd == A_RELOAD) {
        hit(14, false);
        return;
    }
    if (cmd == A_BULK || cmd == A_CLOSE || cmd == A_FORCE || cmd == A_TREE) {
        beginTask(cmd, p);
        return;
    }
    if (cmd == A_CHANGE_STARTUP && r && r->key == targetKey && page == 3) {
        requestStartup(r);
        return;
    }
    if (cmd == A_STARTUP) {
        shell(L"ms-settings:startupapps", NULL);
        return;
    }
    if (cmd == A_SHOWDIR) {
        shell(L"shell:startup", NULL);
        return;
    }
    if (cmd == A_OPENLOG) {
        shell(L"eventvwr.msc", NULL);
        return;
    }
    if (cmd >= A_PREV && cmd <= A_TIME) {
        if (cmd == A_NEXT)
            eventOffset += 50;
        else if (cmd == A_PREV)
            eventOffset = max(eventOffset - 50, 0);
        else {
            eventOffset = 0;
            if (cmd == A_LOG)
                eventKind = !eventKind;
            if (cmd == A_SEV)
                eventLevel = (eventLevel + 1) % 3;
            if (cmd == A_TIME)
                eventHours = (eventHours + 1) % 3;
        }
        refresh = true;
        top = cur = 0;
        keySel = 0;
        return;
    }
    if (cmd >= A_SERVICE_START && cmd <= A_SERVICE_RESTART) {
        fmt(buf, L"%ls %ls? Dependent services will not be stopped automatically.",
            cmd == A_SERVICE_START  ? L"Start"
            : cmd == A_SERVICE_STOP ? L"Stop"
                                    : L"Restart",
            svcTarget);
        confirmOp(cmd, L"Service control", buf);
        return;
    }
    if (cmd == A_DETAILS && r && r->pid && page != 0 && page != 5) {
        jump(r->pid);
        return;
    }
    if (cmd == A_EXPAND) {
        toggle(collapsed, &ncollapsed, targetKey);
        unlockOrder();
        clearExits();
        refresh = true;
        return;
    }
    if (!p) {
        toast(L"Select an individual process first.");
        return;
    }
    if (cmd == A_PID) {
        fmt(buf, L"%lu", p->pid);
        clip(buf);
        return;
    }
    if (cmd == A_MARK) {
        toggle(marks, &nm, targetKey);
        changed = true;
        return;
    }
    if (cmd == A_PIN) {
        releaseHold();
        clearExits();
        toggle(pins, &np, targetKey);
        refresh = true;
        return;
    }
    if (cmd == A_PROPS) {
        properties(p);
        return;
    }
    if (cmd == A_DETAILS) {
        jump(p->pid);
        return;
    }
    if (cmd == A_CMDLINE) {
        clip(cmdline);
        return;
    }
    if (!live(p)) {
        toast(L"Cannot verify target. It has exited or is protected.");
        return;
    }
    if (cmd == A_PATH || cmd == A_FOLDER) {
        if (pathOf(p, targetPath, N(targetPath))) {
            if (cmd == A_PATH)
                clip(targetPath);
            else {
                fmt(buf, L"/select,\"%ls\"", targetPath);
                shell(L"explorer.exe", buf);
            }
        } else
            toast(L"Path unavailable.");
        return;
    }
    if (cmd == A_SWITCH) {
        DWORD owner = 0;
        if (p->window && GetWindowThreadProcessId(p->window, &owner) && owner == p->pid) {
            if (IsIconic(p->window))
                ShowWindowAsync(p->window, SW_RESTORE);
            SetForegroundWindow(p->window);
        } else
            toast(L"No visible window.");
        return;
    }
    if (cmd == A_RESTART) {
        fmt(buf,
            L"Close %.160ls and launch its executable without arguments after it exits? Requires a visible "
            L"app window.",
            p->name);
        confirmOp(cmd, L"Restart application", buf);
        return;
    }
    if (cmd == A_SUSPEND) {
        suspendOwned(p);
        return;
    }
    if (cmd == A_RESUME) {
        int n = resumeOwned(p->key);
        toast(L"Resumed %d threads held by this instance.", n);
        return;
    }
    if (cmd == A_PRIORITY) {
        startPopup(MENU, L"Set priority", -1, -1);
        option(300, L"Low");
        option(301, L"Below normal");
        option(302, L"Normal");
        option(303, L"Above normal");
        option(304, L"High");
        return;
    }
    if (cmd == A_AFFINITY) {
        DWORD_PTR mask, all;
        if (!GetProcessAffinityMask(p->handle, &mask, &all)) {
            adminOffer();
            return;
        }
        startPopup(MENU, L"Affinity    /    Logical CPUs", -1, -1);
        option(399, L"Enable all");
        each (i, 64)
            if (all & ((DWORD_PTR)1 << i)) {
                fmt(buf, L"[%lc] CPU %d", (mask & ((DWORD_PTR)1 << i)) ? L'x' : L' ', i);
                option(400 + i, buf);
            }
        return;
    }
    if (cmd >= 300 && cmd < 464) {
        HANDLE h = checked(p, PROCESS_SET_INFORMATION);
        if (!h) {
            adminOffer();
            return;
        }
        BOOL ok = FALSE;
        if (cmd <= 304) {
            DWORD v[] = {IDLE_PRIORITY_CLASS, BELOW_NORMAL_PRIORITY_CLASS, NORMAL_PRIORITY_CLASS,
                         ABOVE_NORMAL_PRIORITY_CLASS, HIGH_PRIORITY_CLASS};
            ok = SetPriorityClass(h, v[cmd - 300]) && GetPriorityClass(h) == v[cmd - 300];
        } else {
            DWORD_PTR mask, all;
            if (GetProcessAffinityMask(h, &mask, &all)) {
                DWORD_PTR m = cmd == 399 ? all : (mask ^ ((DWORD_PTR)1 << (cmd - 400)));
                if (m)
                    ok =
                        SetProcessAffinityMask(h, m) && GetProcessAffinityMask(h, &mask, &all) && mask == m;
            }
        }
        if (ok)
            toast(L"Process setting updated.");
        else
            toast(L"Cannot apply that setting.");
        CloseHandle(h);
        refresh = true;
    }
}
