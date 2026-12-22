// SPDX-License-Identifier: GPL-3.0-only
// A manual working-set trim. The only mutation is EmptyWorkingSet, once per
// reviewed identity. Nothing is scheduled between user-initiated runs.
typedef struct {
    DWORD pid;
    U start, working;
    bool selected, sampleAfter;
} ReduceTarget;
ABI_SIZE(ReduceTarget, Trim);
ABI_FIELD(ReduceTarget, Trim, pid);
ABI_FIELD(ReduceTarget, Trim, working);
ABI_FIELD(ReduceTarget, Trim, selected);
#define TRIM_ITEMS SLICE(Trim, reduction.list, reduction.count)
typedef struct {
    DWORD session;
    BYTE sid[SECURITY_MAX_SID_SIZE];
} ReduceOwner;
typedef struct {
    int selected, attempted, ok, skipped, failed, measured;
    U wsBefore, wsAfter, ramBefore, ramAfter;
    bool beforeValid, afterValid, stopped;
} ReduceResult;
ABI_SIZE(ReduceResult, TrimResult);
ABI_FIELD(ReduceResult, TrimResult, selected);
ABI_FIELD(ReduceResult, TrimResult, attempted);
ABI_FIELD(ReduceResult, TrimResult, ok);
ABI_FIELD(ReduceResult, TrimResult, skipped);
ABI_FIELD(ReduceResult, TrimResult, failed);
ABI_FIELD(ReduceResult, TrimResult, measured);
ABI_FIELD(ReduceResult, TrimResult, wsBefore);
ABI_FIELD(ReduceResult, TrimResult, wsAfter);
ABI_FIELD(ReduceResult, TrimResult, ramBefore);
ABI_FIELD(ReduceResult, TrimResult, ramAfter);
ABI_FIELD(ReduceResult, TrimResult, beforeValid);
ABI_FIELD(ReduceResult, TrimResult, afterValid);
ABI_FIELD(ReduceResult, TrimResult, stopped);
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
        !_wcsicmp(processName(p), L"Taskmgr++.exe"))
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
enum { REDUCE_ROWS = 3 };
static void updateReductionChoices(int index) {
    int selected = choose_trim(TRIM_ITEMS, index, reduction.result.selected);
    reduction.result.selected = selected;
    each (i, reduction.count)
    {
        opts[i + REDUCE_ROWS].text[1] = reduction.list[i].selected ? L'x' : L' ';
        opts[i + REDUCE_ROWS].muted = !reduction.list[i].selected;
    }
    Words_g summary = trim_selection(selected, reduction.count);
    copy(opts[1].text, (W *)summary.units_g.e);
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
        if (!trim_scope(cmd, (Sample_g *)p, p == one, KEYS(marks, nm),
                        SLICE(Identity, groupSelection.members, groupSelection.count)))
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
    rank_trim(TRIM_ITEMS);
    startPopup(REDUCE_REVIEW, L"", -1, -1);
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
    trim_dialog(DIALOG_OUTPUT, cmd);
    each (i, reduction.count) {
        ReduceTarget *t = &reduction.list[i];
        int j = findProc(t->pid);
        Words_g label = trim_line(wideSpan(j >= 0 ? processName(pr + j) : L"Unavailable"), t->pid, t->working);
        option(A_REDUCE_TOGGLE, (W *)label.units_g.e);
    }
    updateReductionChoices(-1);
}
static void reduceOne(ReduceTarget *t) {
    ReduceResult *r = &reduction.result;
    int i = findProc(t->pid);
    Process *p = i >= 0 ? pr + i : NULL;
    // Reopen and validate on the very same handle passed to EmptyWorkingSet.
    if (!p || p->start != t->start) {
        record_trim((TrimResult_g *)r, (Trim_g *)t, false, false, false, 0);
        return;
    }
    HANDLE h = checked(p, PROCESS_SET_QUOTA);
    if (!h || !canReduce(p, h)) {
        if (h)
            CloseHandle(h);
        record_trim((TrimResult_g *)r, (Trim_g *)t, false, false, false, 0);
        return;
    }
    U before = 0;
    bool measured = workingBytes(h, &before);
#ifdef QA
    reduceTestCalls++;
#endif
    bool ok = EmptyWorkingSet(h) != 0;
    CloseHandle(h);
    record_trim((TrimResult_g *)r, (Trim_g *)t, true, ok, measured, before);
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
            measure_trim((TrimResult_g *)&r, t->working, after);
        }
    }
    r.afterValid = availableBytes(&r.ramAfter);
    lastReduction = r;
    releaseReduction();
    startPopup(REDUCE_RESULT, L"", -1, -1);
    trim_result(DIALOG_OUTPUT, (TrimResult_g *)&r);
    desk.refresh_g = changed = true;
}
static void pickReduction(int index) {
    if (overlay != REDUCE_REVIEW)
        return;
    TrimChoice_g request = trim_choice(index, book.count_g, reduction.result.selected);
    switch (request.tag) {
    case TrimChoice_g_Dismiss_g_k: clearPopup(); return;
    case TrimChoice_g_Toggle_g_k: updateReductionChoices(index); return;
    case TrimChoice_g_Start_g_k: break;
    default: return;
    }
    startPopup(REDUCE_RUNNING, L"", -1, -1);
    trim_start(DIALOG_OUTPUT);
    reduction.result.beforeValid = availableBytes(&reduction.result.ramBefore);
    reduction.next = GetTickCount64();
}
// Keep normal sampling, painting and cancellation alive between small batches.
static void advanceReduction(void) {
    TrimPhase_g phase = trim_phase(overlay == REDUCE_RUNNING, now, reduction.next,
                                   reduction.cursor, reduction.count);
    switch (phase.tag) {
    case TrimPhase_g_Wait_g_k: return;
    case TrimPhase_g_Finish_g_k: finishReduction(false); return;
    case TrimPhase_g_Work_g_k: break;
    }
    ReduceResult *r = &reduction.result;
    for (int batch = 0;; batch++) {
        TrimStep_g step = trim_step(TRIM_ITEMS, reduction.cursor, batch, GetTickCount64() - now);
        if (step.tag == TrimStep_g_Complete_g_k)
            reduction.cursor = reduction.count;
        if (step.tag != TrimStep_g_Apply_g_k)
            break;
        reduction.cursor = step.u.v_Apply_g.next_g;
        reduceOne(&reduction.list[step.u.v_Apply_g.index_g]);
    }
    bool done = reduction.cursor == reduction.count;
    TrimWait_g wait = trim_wait(done, now, GetTickCount64(), reduction.redraw);
    reduction.next = wait.next_g;
    reduction.redraw = wait.redraw_g;
    if (wait.update_g) {
        Words_g line = trim_progress(r->attempted, r->selected, done);
        lstrcpynW((W *)book.notes_g.e[0].units_g.e, (W *)line.units_g.e, N(book.notes_g.e[0].units_g.e));
        changed = true;
    }
}
