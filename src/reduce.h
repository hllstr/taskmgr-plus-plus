// SPDX-License-Identifier: GPL-3.0-only
// A manual working-set trim. The only mutation is EmptyWorkingSet, once per
// reviewed identity. Nothing is scheduled between user-initiated runs.
typedef struct {
    DWORD pid;
    U start, working;
    bool selected, sampleAfter;
} ReduceTarget;
typedef struct {
    DWORD session;
    BYTE sid[SECURITY_MAX_SID_SIZE];
} ReduceOwner;
typedef struct {
    int selected, attempted, ok, skipped, failed, measured;
    U wsBefore, wsAfter, ramBefore, ramAfter;
    bool beforeValid, afterValid, stopped;
} ReduceResult;
static struct {
    ReduceOwner owner;
    ReduceTarget *list;
    ReduceResult result;
    int count, cursor;
    U next, redraw;
} reduction;
static ReduceResult lastReduction;
#ifdef QA
// Tests may trim only the child that the harness itself created.
static DWORD reduceTestPid;
static U reduceTestStart;
static int reduceTestCalls;
#endif
static void releaseReduction(void) {
    free(reduction.list);
    memset(&reduction, 0, sizeof(reduction));
}
static bool readOwner(HANDLE process, ReduceOwner *out) {
    HANDLE token;
    if (!OpenProcessToken(process, TOKEN_QUERY, &token))
        return false;
    _Alignas(TOKEN_USER) BYTE buffer[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    TOKEN_USER *owner = (void *)buffer;
    DWORD n;
    bool ok = GetTokenInformation(token, TokenSessionId, &out->session, sizeof(out->session), &n) &&
              GetTokenInformation(token, TokenUser, buffer, sizeof(buffer), &n) &&
              IsValidSid(owner->User.Sid) && CopySid(sizeof(out->sid), out->sid, owner->User.Sid);
    CloseHandle(token);
    return ok;
}
static bool canReduce(Process *p, HANDLE h) {
    if (!p || !h || p->group == 2 || p->pid <= 4 || p->pid == GetCurrentProcessId() ||
        !_wcsicmp(p->name, L"Taskmgr++.exe"))
        return false;
#ifdef QA
    if ((p->pid != reduceTestPid || p->start != reduceTestStart) && !taskTestAllowed(identityOf(p)))
        return false;
#endif
    DWORD foreground = 0;
    HWND active = GetForegroundWindow();
    if (active)
        GetWindowThreadProcessId(active, &foreground);
    BOOL critical = TRUE;
    PROCESS_PROTECTION_LEVEL_INFORMATION protection = {0};
    W path[1024];
    DWORD len = N(path);
    ReduceOwner other;
    return p->pid != foreground && p->start && GetProcessId(h) == p->pid && created(h) == p->start &&
           WaitForSingleObject(h, 0) == WAIT_TIMEOUT && IsProcessCritical(h, &critical) && !critical &&
           GetProcessInformation(h, ProcessProtectionLevelInfo, &protection, sizeof(protection)) &&
           protection.ProtectionLevel == PROTECTION_LEVEL_NONE &&
           QueryFullProcessImageNameW(h, 0, path, &len) && !begins(path, systemDir) &&
           readOwner(h, &other) && other.session == reduction.owner.session &&
           EqualSid(other.sid, reduction.owner.sid);
}
static bool workingBytes(HANDLE h, U *out) {
    PROCESS_MEMORY_COUNTERS c = {sizeof(c)};
    if (!GetProcessMemoryInfo(h, &c, sizeof(c)))
        return false;
    *out = c.WorkingSetSize;
    return true;
}
static bool availableBytes(U *out) {
    MEMORYSTATUSEX m = {sizeof(m)};
    if (!GlobalMemoryStatusEx(&m))
        return false;
    *out = m.ullAvailPhys;
    return true;
}
static int largerWorkingSet(const void *a, const void *b) {
    const ReduceTarget *x = a, *y = b;
    if (x->working != y->working)
        return x->working < y->working ? 1 : -1;
    return (x->pid > y->pid) - (x->pid < y->pid);
}
enum { REDUCE_ROWS = 3 };
static void updateReductionChoices(void) {
    int selected = 0;
    each (i, reduction.count) {
        bool yes = reduction.list[i].selected;
        opts[i + REDUCE_ROWS].text[1] = yes ? L'x' : L' ';
        selected += yes;
    }
    reduction.result.selected = selected;
    fmt(opts[1].text, L"Reduce memory     %d of %d selected", selected, reduction.count);
    copy(opts[2].text, selected == reduction.count ? L"Clear selection" : L"Select all");
    changed = true;
}
static void reviewReduction(int cmd, Process *one) {
    if (overlay || reduction.list)
        return;
    releaseReduction();
    if (!readOwner(GetCurrentProcess(), &reduction.owner) || !reduction.owner.session) {
        toast(L"Could not verify your user session.");
        return;
    }
    reduction.list = calloc(max(1, count), sizeof(*reduction.list));
    if (!reduction.list) {
        toast(L"Not enough memory to build the review list.");
        return;
    }
    each (i, count) {
        Process *p = pr + i;
        if (cmd == A_GROUP_REDUCE && !groupIncludes(p))
            continue;
        if (cmd == A_REDUCE_ONE && p != one)
            continue;
        if (cmd == A_REDUCE_MARKED && has(marks, nm, p->key) < 0)
            continue;
        U working;
        if (!canReduce(p, p->handle) || !workingBytes(p->handle, &working))
            continue;
        reduction.list[reduction.count++] = (ReduceTarget){p->pid, p->start, working, true};
    }
    if (!reduction.count) {
        releaseReduction();
        toast(cmd == A_REDUCE_ONE ? L"Process unavailable, active or excluded. No changes."
                                  : L"No eligible processes in this selection. No changes.");
        return;
    }
    qsort(reduction.list, reduction.count, sizeof(*reduction.list), largerWorkingSet);
    startPopup(REDUCE_REVIEW,
               cmd == A_GROUP_REDUCE    ? L"Reduce memory    /    Selected group"
               : cmd == A_REDUCE_ONE    ? L"Reduce memory    /    Selected process"
               : cmd == A_REDUCE_MARKED ? L"Reduce memory    /    Marked processes"
                                        : L"Reduce memory    /    My apps",
               -1, -1);
    if (reduction.count + REDUCE_ROWS > optionCapacity) {
        Option *more = calloc(reduction.count + REDUCE_ROWS, sizeof(*more));
        if (!more) {
            clearPopup();
            toast(L"Could not show the full list. No changes.");
            return;
        }
        opts = more;
        optionCapacity = reduction.count + REDUCE_ROWS;
    }
    explain(L"Trim selected working sets once. Apps stay open.");
    explain(L"RAM use may rise again. Switching back may be slower.");
    explain(L"Your session only. Windows and protected processes excluded.");
    explain(L"Working set    /    Largest first");
    explain(L"Space or click  Toggle    /    Home  Actions");
    option(A_DISMISS, L"Cancel            Esc");
    option(A_REDUCE_APPLY, L"");
    option(A_REDUCE_TOGGLE, L"");
    each (i, reduction.count) {
        ReduceTarget *t = &reduction.list[i];
        int j = findProc(t->pid);
        W label[128];
        fmt(label, L"[x]  %-30.30ls  PID %-7lu  %8.1f MiB", j >= 0 ? pr[j].name : L"Unavailable", t->pid,
            t->working / 1048576.);
        option(A_REDUCE_TOGGLE, label);
    }
    updateReductionChoices();
}
static void reduceOne(ReduceTarget *t) {
    ReduceResult *r = &reduction.result;
    r->attempted++;
    int i = findProc(t->pid);
    Process *p = i >= 0 ? pr + i : NULL;
    // Reopen and validate on the very same handle passed to EmptyWorkingSet.
    if (!p || p->start != t->start) {
        r->skipped++;
        return;
    }
    HANDLE h = checked(p, PROCESS_SET_QUOTA);
    if (!h || !canReduce(p, h)) {
        if (h)
            CloseHandle(h);
        r->skipped++;
        return;
    }
    U before = 0;
    bool measured = workingBytes(h, &before);
#ifdef QA
    reduceTestCalls++;
#endif
    if (EmptyWorkingSet(h)) {
        r->ok++;
        t->sampleAfter = measured;
        t->working = before;
    } else
        r->failed++;
    CloseHandle(h);
}
static void reduceComparison(const W *label, U before, U after, bool valid) {
    W line[128];
    if (valid)
        fmt(line, L"%-16ls %8.1f  → %8.1f MiB    %+.1f MiB", label, before / 1048576., after / 1048576.,
            ((double)after - (double)before) / 1048576.);
    else
        fmt(line, L"%-16ls       N/A", label);
    explain(line);
}
static void finishReduction(bool stop) {
    if (overlay != REDUCE_RUNNING)
        return;
    ReduceResult r = reduction.result;
    r.stopped = stop && r.attempted < r.selected;
    // Sample both sides of the comparison for the same surviving identities.
    // A read immediately after EmptyWorkingSet can report a transient zero.
    each (i, reduction.count) {
        ReduceTarget *t = &reduction.list[i];
        if (!t->sampleAfter)
            continue;
        int j = findProc(t->pid);
        U after;
        if (j >= 0 && pr[j].start == t->start && live(&pr[j]) && workingBytes(pr[j].handle, &after)) {
            r.wsBefore += t->working;
            r.wsAfter += after;
            r.measured++;
        }
    }
    r.afterValid = availableBytes(&r.ramAfter);
    lastReduction = r;
    releaseReduction();
    startPopup(REDUCE_RESULT,
               r.stopped ? L"Reduce memory    /    Stopped" : L"Reduce memory    /    Result", -1, -1);
    W line[128];
    fmt(line, L"Trimmed %d    Skipped %d    Failed %d    Remaining %d", r.ok, r.skipped, r.failed,
        r.selected - r.attempted);
    explain(line);
    explain(L"                   Before       After         Change");
    reduceComparison(L"Available RAM", r.ramBefore, r.ramAfter, r.beforeValid && r.afterValid);
    reduceComparison(L"Working sets", r.wsBefore, r.wsAfter, r.measured > 0);
    if (r.measured == 1)
        copy(line, L"Working set for one process.");
    else if (!r.measured)
        copy(line, L"No matching samples.");
    else
        fmt(line, L"Sum for %d processes. Shared pages can be counted twice.", r.measured);
    explain(line);
    explain(L"Available RAM reflects all system activity.");
    explain(L"Apps may reload memory as needed.");
    option(A_DISMISS, L"Done              Enter / Esc");
    refresh = changed = true;
}
static void pickReduction(int index) {
    if (overlay != REDUCE_REVIEW || index < 0 || index >= no)
        return;
    if (index == 0) {
        clearPopup();
        return;
    }
    if (index == 2) {
        bool select = reduction.result.selected != reduction.count;
        each (i, reduction.count)
            reduction.list[i].selected = select;
        updateReductionChoices();
        return;
    }
    if (index >= REDUCE_ROWS) {
        ReduceTarget *t = reduction.list + index - REDUCE_ROWS;
        t->selected = !t->selected;
        updateReductionChoices();
        return;
    }
    if (!reduction.result.selected)
        return;
    startPopup(REDUCE_RUNNING, L"Reduce memory    /    In progress", -1, -1);
    explain(L"Preparing selected processes...");
    explain(L"Stop cancels the remaining requests only.");
    option(A_DISMISS, L"Stop              Esc");
    reduction.result.beforeValid = availableBytes(&reduction.result.ramBefore);
    reduction.next = GetTickCount64();
}
// Keep normal sampling, painting and cancellation alive between small batches.
static void advanceReduction(void) {
    if (overlay != REDUCE_RUNNING || now < reduction.next)
        return;
    ReduceResult *r = &reduction.result;
    if (reduction.cursor == reduction.count) {
        finishReduction(false);
        return;
    }
    int batch = 0;
    while (reduction.cursor < reduction.count && batch < 3) {
        ReduceTarget *t = &reduction.list[reduction.cursor++];
        if (t->selected) {
            reduceOne(t);
            batch++;
            if (GetTickCount64() >= now + 8)
                break;
        }
    }
    bool done = reduction.cursor == reduction.count;
    reduction.next = GetTickCount64() + (done ? 500 : 10);
    if (done || now >= reduction.redraw) {
        fmt(body[0], L"Processed %d of %d    /    %ls", r->attempted, r->selected,
            done ? L"Measuring available RAM..." : L"Trimming working sets...");
        reduction.redraw = now + 75;
        changed = true;
    }
}
