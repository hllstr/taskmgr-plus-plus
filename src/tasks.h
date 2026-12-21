// SPDX-License-Identifier: GPL-3.0-only
// A process exit is authoritative. Window observations only explain what is
// happening while it is still alive. No deadline makes a force decision.
enum {
    T_READY,
    T_CLOSING,
    T_PROMPT,
    T_HUNG,
    T_WINDOWLESS,
    T_CLOSED,
    T_OPEN,
    T_STOPPING,
    T_EXITED,
    T_DENIED,
    T_PROTECTED,
    T_MISSING,
    T_FAILED,
    T_STATES
};
typedef struct {
    TaskIdentity id;
    HANDLE handle;
    HWND window;
    bool wasVisible;
    int state;
    W name[64];
} TaskItem;
ABI_SIZE(TaskItem, Target);
ABI_FIELD(TaskItem, Target, state);
_Static_assert(T_READY == 0 && T_CLOSING == 1 && T_PROMPT == 2 && T_HUNG == 3 &&
               T_WINDOWLESS == 4 && T_CLOSED == 5 && T_OPEN == 6 && T_STOPPING == 7 &&
               T_EXITED == 8 && T_DENIED == 9 && T_PROTECTED == 10 && T_MISSING == 11 &&
               T_FAILED == 12 && T_STATES == 13, "actions.goose states");
static struct {
    TaskItem *items;
    int count, kind;
    bool force, retry, adminReview, watching, waitQuietly, hadWindow;
    U next;
    W progress[140];
} task;
static const W *const taskStatus[T_STATES] = {
    L"Ready",         L"Closing",           L"Needs input", L"Not responding", L"No window",
    L"Window closed", L"Window still open", L"Pending",     L"Exited",         L"Access denied",
    L"Protected",     L"Unavailable",       L"Failed"};

static void releaseTask(void) {
    each (i, task.count)
        if (task.items[i].handle)
            CloseHandle(task.items[i].handle);
    free(task.items);
    memset(&task, 0, sizeof(task));
}
static int taskError(DWORD error) {
    if (error == ERROR_ACCESS_DENIED || error == ERROR_PRIVILEGE_NOT_HELD)
        return T_DENIED;
    return error == ERROR_INVALID_PARAMETER ? T_MISSING : T_FAILED;
}
static int verifyTaskHandle(TaskIdentity id, HANDLE h) {
    if (!h || !id.start || GetProcessId(h) != id.pid || created(h) != id.start ||
        WaitForSingleObject(h, 0) != WAIT_TIMEOUT)
        return T_MISSING;
    BOOL critical = TRUE;
    if (!IsProcessCritical(h, &critical))
        return taskError(GetLastError());
    if (critical || id.pid <= 4 || id.pid == GetCurrentProcessId())
        return T_PROTECTED;
    PROCESS_PROTECTION_LEVEL_INFORMATION level = {0};
    if (!GetProcessInformation(h, ProcessProtectionLevelInfo, &level, sizeof(level)))
        return taskError(GetLastError());
    if (level.ProtectionLevel != PROTECTION_LEVEL_NONE)
        return T_PROTECTED;
#ifdef QA
    if (!taskTestAllowed(id))
        return T_PROTECTED;
#endif
    return T_READY;
}
static bool allocateTask(int kind, int size) {
    releaseTask();
    if (size <= 0 || size > MAXR) {
        toast(L"No matching processes.");
        return false;
    }
    task.items = calloc(size, sizeof(TaskItem));
    if (!task.items) {
        toast(L"Not enough memory to review these processes.");
        return false;
    }
    task.kind = kind;
    task.force = force_command(kind);
    return true;
}
static void addTask(TaskIdentity id) {
    TaskItem *t = &task.items[task.count++];
    t->id = id;
    Process *p = resolveIdentity(id);
    int row = !id.start ? findProc(id.pid) : -1;
    copy(t->name, p ? p->name : row >= 0 ? pr[row].name : L"Unavailable");
    if (id.pid <= 4 || id.pid == GetCurrentProcessId()) {
        t->state = T_PROTECTED;
        return;
    }
    if (!p) {
        // Without the original creation time, never target a PID in another instance.
        t->state = !id.start ? T_DENIED : T_MISSING;
        return;
    }
    t->handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, id.pid);
    t->state = t->handle ? verifyTaskHandle(id, t->handle) : taskError(GetLastError());
}
static bool actionable(int state) {
    return may_act(state);
}
static int taskCounts(int counts[T_STATES]) {
    return task_counts(SLICE(Target, task.items, task.count), INTS(counts, T_STATES));
}
static bool showTaskRows(void) {
    int n = no + task.count;
    if (n > optionCapacity) {
        Option *large = calloc(n, sizeof(*large));
        if (!large) {
            clearPopup();
            toast(L"Cannot show the full process list. No further action taken.");
            return false;
        }
        memcpy(large, opts, no * sizeof(*opts));
        opts = large;
        optionCapacity = n;
    }
    each (i, task.count) {
        TaskItem *t = task.items + i;
        W line[128];
        fmt(line, L"%-30.30ls  PID %-8lu  %ls", t->name, t->id.pid, taskStatus[t->state]);
        option(A_DISMISS, line);
    }
    return true;
}
static void taskResult(void) {
    int c[T_STATES];
    taskCounts(c);
    W line[160];
    fmt(line, L"Exited %d    Protected %d    Denied %d    Failed %d", c[T_EXITED], c[T_PROTECTED],
        c[T_DENIED], c[T_FAILED]);
    refresh = changed = true;
    task.watching = task.retry = false;
    Outcome_g result = task_result(INTS(c, T_STATES), task.count, task.force);
    if (result.tag == Outcome_g_WindowClosed_g_k) {
        if (task.count > 1)
            toast(L"End task    /    %d exited    %d still running", c[T_EXITED], task.count - c[T_EXITED]);
        else if (c[T_CLOSED])
            toast(L"End task    /    Window closed");
        // A re-enabled owner may mean Cancel or a save still finishing.
        // Clear the waiting indicator without guessing the user's choice.
        clearPopup();
        return;
    }
    if (result.tag == Outcome_g_AllExited_g_k) {
        toast(L"%ls    /    %d of %d exited", task.force ? L"Force kill" : L"End task", c[T_EXITED],
              task.count);
        clearPopup();
        return;
    }
    startPopup(TASK_RESULT, task.force ? L"Force kill    /    Result" : L"End task    /    Result", -1, -1);
    explain(line);
    if (c[T_MISSING] || c[T_STOPPING]) {
        fmt(line, L"Unavailable %d    Pending %d", c[T_MISSING], c[T_STOPPING]);
        explain(line);
    }
    bool offer = c[T_DENIED] && !isAdministrator() && !task.adminReview;
    if (offer)
        explain(L"Review denied processes in a new administrator window.");
    else if (c[T_DENIED])
        explain(L"Windows denied access. No further action taken.");
    if (c[T_DENIED]) {
        each (i, task.count)
            if (task.items[i].state == T_DENIED && !task.items[i].id.start) {
                explain(L"Unknown creation time. Select unverified processes manually.");
                break;
            }
    }
    option(A_DISMISS, L"Done              Esc");
    if (offer)
        option(A_TASK_ADMIN, L"Run as administrator...");
    showTaskRows();
}
static void reviewTask(void) {
    int c[T_STATES];
    int ready = taskCounts(c);
    if (!ready) {
        taskResult();
        return;
    }
    bool destructive = task.force || task.retry;
    const W *title = task.retry                   ? L"End task    /    Still running"
                     : task.adminReview           ? L"Administrator    /    Review processes"
                     : task.kind == A_TREE        ? L"End process tree"
                     : task.kind == A_GROUP_FORCE ? L"Force kill group"
                     : task.kind == A_BULK        ? L"Bulk kill"
                     : task.force                 ? L"Force kill"
                                                  : L"End task";
    startPopup(TASK_REVIEW, title, -1, -1);
    W line[180];
    if (task.retry)
        explain(c[T_HUNG] ? L"Windows reports an unresponsive window."
                          : L"No window to close for the remaining processes.");
    if (task.kind == A_TREE)
        explain(L"Includes descendants, even those with different names.");
    if (task.adminReview)
        explain(L"Check each name and PID before continuing.");
    if (task.count == 1)
        copy(line, destructive ? L"Force kill this process?" : L"Ask this application to close?");
    else
        fmt(line, L"%ls %d of %d processes?", destructive ? L"Force kill" : L"Request close for", ready,
            task.count);
    explain(line);
    if (destructive)
        explain(L"Unsaved changes may be lost.");
    option(A_DISMISS, L"Cancel            Esc");
    if (task.retry)
        option(A_TASK_WAIT, L"Wait");
    option(destructive ? A_TASK_KILL : A_TASK_END, destructive ? L"Force kill" : L"End task");
    showTaskRows();
}
static bool watchingItem(const TaskItem *t) {
    return t->handle && is_pending(t->state);
}
static bool ownsWindow(const TaskItem *t, HWND window) {
    DWORD pid = 0;
    return window && GetWindowThreadProcessId(window, &pid) && pid == t->id.pid;
}
#ifdef QA
static DWORD testHungPid;
#endif
static int observeTask(TaskItem *t) {
    DWORD wait = WaitForSingleObject(t->handle, 0);
    if (wait == WAIT_OBJECT_0)
        return T_EXITED;
    if (wait != WAIT_TIMEOUT)
        return T_FAILED;
    if (t->state == T_STOPPING || !t->window || t->state == T_CLOSED || t->state == T_OPEN)
        return t->state;

    // Follow the original window, even when enumeration now finds the save
    // prompt first. Do not use the dialog title or assume a particular app.
    bool valid = ownsWindow(t, t->window) && (!t->wasVisible || IsWindowVisible(t->window));
    bool alive = valid || WaitForSingleObject(t->handle, 0) != WAIT_OBJECT_0;
    bool enabled = valid && IsWindowEnabled(t->window);
    bool stalled = enabled && t->state != T_PROMPT && IsHungAppWindow(t->window);
#ifdef QA
    stalled |= testHungPid == t->id.pid;
#endif
    return window_state(t->state, alive, valid, enabled, stalled);
}
static void pollTask(U tick) {
    if (!task.watching || tick < task.next)
        return;
    bool update = false;
    each (i, task.count) {
        TaskItem *t = task.items + i;
        if (!watchingItem(t))
            continue;
        int state = observeTask(t);
        if (state != t->state) {
            t->state = state;
            update = true;
        }
    }
    int c[T_STATES];
    taskCounts(c);
    // A windowless helper should not trigger a force prompt after its
    // application's window has closed. A windowless-only request may offer it.
    Progress_g phase = task_progress(INTS(c, T_STATES), task.hadWindow, task.waitQuietly);
    if (phase.tag == Progress_g_Done_g_k) {
        taskResult();
        return;
    }
    // Process handles wake the UI on exit. This sampling interval is only
    // for window changes and selections larger than the Windows wait set.
    task.next = tick + 200;
    if (phase.tag == Progress_g_OfferReview_g_k) {
        if (!task.retry || update) {
            task.retry = true;
            reviewTask();
        }
        return;
    }
    if (task.retry) {
        task.retry = false;
        dismissPanel();
    }
    const W *state = phase.tag == Progress_g_UserPrompt_g_k ? L"Waiting for your response"
                     : phase.tag == Progress_g_AwaitExit_g_k ? L"Checking process exit"
                     : phase.tag == Progress_g_Quiet_g_k ? L"Still running"
                                  : L"Close requested";
    W text[140];
    fmt(text, L"%.18ls  /  %ls    Esc  Stop waiting", task.items[0].name, state);
    if (wcscmp(text, task.progress)) {
        copy(task.progress, text);
        changed = true;
    }
}

#if !defined(HEAP_DIAG) && !defined(BENCH)
static void waitForInputOrExit(DWORD delay) {
    HANDLE handles[MAXIMUM_WAIT_OBJECTS - 1];
    DWORD n = 0;
    if (task.watching) {
        for (int i = 0; i < task.count && n < N(handles); i++)
            if (watchingItem(task.items + i))
                handles[n++] = task.items[i].handle;
    }
    DWORD event =
        MsgWaitForMultipleObjectsEx(n, n ? handles : NULL, delay, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    // Pending input can win the message wait even when a process has
    // already exited. Consume that exit before dispatching another click.
    if (n && event >= n)
        event = WaitForMultipleObjects(n, handles, FALSE, 0);
    if (event < n || (n && event == WAIT_FAILED)) {
        task.next = 0;
        pollTask(GetTickCount64());
    }
}
#endif
static void watchTask(void) {
    if (overlay == TASK_REVIEW)
        dismissPanel();
    task.watching = true;
    task.retry = false;
    task.next = 0;
    noticeEnd = 0;
    pollTask(GetTickCount64());
}
static void applyTask(void) {
    if (task.kind == A_BULK || task.kind == A_MARKED_END)
        nm = 0;
    each (i, task.count) {
        TaskItem *t = task.items + i;
        if (!actionable(t->state))
            continue;
        if (WaitForSingleObject(t->handle, 0) == WAIT_OBJECT_0) {
            t->state = T_EXITED;
            continue;
        }
        t->state = verifyTaskHandle(t->id, t->handle);
        if (t->state != T_READY)
            continue;
        if (task.force) {
            HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE | PROCESS_TERMINATE,
                                   FALSE, t->id.pid);
            if (!h) {
                t->state = taskError(GetLastError());
                continue;
            }
            t->state = verifyTaskHandle(t->id, h);
            if (t->state == T_READY)
                t->state = TerminateProcess(h, 1) ? T_STOPPING : taskError(GetLastError());
            CloseHandle(h);
        } else {
            Process *p = resolveIdentity(t->id);
            if (!p) {
                t->state = T_MISSING;
                continue;
            }
            HWND window = p->window;
            if (!ownsWindow(t, window)) {
                t->state = T_WINDOWLESS;
                continue;
            }
            // An existing modal dialog may have been sampled as the main window.
            // Never send WM_CLOSE to a save prompt or a disabled owner.
            HWND root = GetAncestor(window, GA_ROOTOWNER);
            if (root != window && ownsWindow(t, root) && !IsWindowEnabled(root))
                window = root;
            t->window = window;
            t->wasVisible = IsWindowVisible(window) != FALSE;
            if (!IsWindowEnabled(window))
                t->state = T_PROMPT;
            else
                t->state = PostMessageW(window, WM_CLOSE, 0, 0) ? T_CLOSING : taskError(GetLastError());
            if (t->state == T_CLOSING || t->state == T_PROMPT)
                task.hadWindow = true;
        }
    }
    watchTask();
}
static void beginTask(int kind, Process *one) {
    if (kind == A_BULK || kind == A_MARKED_END) {
        if (!allocateTask(kind, nm))
            return;
        each (i, nm) {
            Process *p = procByKey(marks[i]);
            if (p)
                addTask(identityOf(p));
        }
    } else if (kind == A_GROUP_END || kind == A_GROUP_FORCE) {
        if (!allocateTask(kind, groupSelection.count))
            return;
        each (i, groupSelection.count)
            addTask(groupSelection.members[i]);
    } else if (kind == A_TREE && one) {
        if (!allocateTask(kind, count))
            return;
        // Never branch out from an unverified or protected root.
        addTask(identityOf(one));
        if (task.items[0].state == T_READY)
            each (i, count)
                if (pr + i != one && inTree(pr + i, one))
                    addTask(identityOf(pr + i));
    } else if (one && (kind == A_CLOSE || kind == A_FORCE)) {
        if (!allocateTask(kind, 1))
            return;
        addTask(identityOf(one));
    } else {
        toast(L"Process no longer available.");
        return;
    }
    if (!task.count) {
        releaseTask();
        toast(L"No matching processes.");
    } else if (requires_review(kind, task.force))
        reviewTask();
    else
        applyTask();
}
static bool groupCommand(int cmd) {
    return cmd >= A_GROUP_END && cmd <= A_GROUP_MARK;
}
static void actOnGroup(int cmd) {
    if (!groupSelection.members || groupSelection.header != targetKey) {
        toast(L"Group changed. Select it again.");
        return;
    }
    if (cmd == A_GROUP_REDUCE)
        reviewReduction(cmd, NULL);
    else if (cmd == A_GROUP_MARK)
        markGroup();
    else if (cmd == A_GROUP_TREE)
        beginTask(A_TREE, resolveIdentity(groupSelection.root));
    else
        beginTask(cmd, NULL);
}
static void endSelection(bool force) {
    Row *r = selected();
    int cmd = end_command(r != NULL, r && r->child < 0, nm != 0, force);
    if (r && groupCommand(cmd)) {
        targetKey = r->key;
        captureGroup(r);
        actOnGroup(cmd);
        releaseGroup();
    } else if (cmd == A_BULK || cmd == A_MARKED_END)
        beginTask(cmd, NULL);
    else if (r && cmd) {
        targetKey = r->key;
        action(cmd);
    }
}

// Only numeric identities cross the UAC boundary. The new instance builds a
// fresh, cancel-first review. A command line must never authorize a mutation.
#define REVIEW_LIMIT 28000
static W *reviewArgs(void) {
    W *args = calloc(REVIEW_LIMIT, sizeof(W));
    if (!args)
        return NULL;
    // A mixed batch must not upgrade a denied close to a forced stop.
    bool originalClose = task.kind == A_CLOSE || task.kind == A_GROUP_END || task.kind == A_MARKED_END;
    int pos = swprintf(args, REVIEW_LIMIT, L"--review-%ls", originalClose ? L"close" : L"force");
    int written = 0;
    each (i, task.count) {
        TaskItem *t = task.items + i;
        if (t->state != T_DENIED || !t->id.start)
            continue;
        int n = swprintf(args + pos, REVIEW_LIMIT - pos, L" %lu:%llu", t->id.pid, t->id.start);
        if (n <= 0 || n >= REVIEW_LIMIT - pos) {
            free(args);
            return NULL;
        }
        pos += n;
        written++;
    }
    if (!written)
        args[0] = 0;
    return args;
}
#if !defined(HEAP_DIAG) && !defined(BENCH)
static bool readNumber(const W **ptr, W separator, U *value, U limit) {
    if (**ptr != separator)
        return false;
    (*ptr)++;
    const W *p = *ptr;
    U n = 0;
    while (*p >= L'0' && *p <= L'9') {
        unsigned d = *p++ - L'0';
        if (n > (limit - d) / 10)
            return false;
        n = n * 10 + d;
    }
    if (!n)
        return false;
    *ptr = p;
    *value = n;
    return true;
}
static bool openReview(const W *args, bool elevated) {
    if (!elevated || !args || wcslen(args) >= REVIEW_LIMIT)
        return false;
    bool force = begins(args, L"--review-force ");
    if (!force && !begins(args, L"--review-close "))
        return false;
    const W *cursor = wcschr(args, L' ');
    int n = 0;
    for (const W *p = cursor; *p; p++)
        if (*p == L' ')
            n++;
    if (!n || n > MAXR)
        return false;
    TaskIdentity *ids = calloc(n, sizeof(*ids));
    if (!ids)
        return false;
    each (i, n) {
        U pid, birth;
        if (!readNumber(&cursor, L' ', &pid, MAXDWORD) || !readNumber(&cursor, L':', &birth, UINT64_MAX) ||
            (*cursor && *cursor != L' ')) {
            free(ids);
            return false;
        }
        ids[i] = (TaskIdentity){(DWORD)pid, birth};
        for (int j = 0; j < i; j++)
            if (ids[j].pid == pid) {
                free(ids);
                return false;
            }
    }
    if (*cursor || !allocateTask(force ? A_FORCE : A_CLOSE, n)) {
        free(ids);
        return false;
    }
    task.adminReview = true;
    each (i, n)
        addTask(ids[i]);
    free(ids);
    reviewTask();
    return true;
}
#endif
static void chooseTask(int cmd) {
    if (overlay == TASK_REVIEW && cmd == A_TASK_WAIT && task.retry) {
        task.waitQuietly = true;
        watchTask();
    } else if (overlay == TASK_REVIEW && cmd == (task.force || task.retry ? A_TASK_KILL : A_TASK_END)) {
        if (task.retry) {
            // Recheck before accepting a click from the previous frame. A
            // recovered app, new dialog or changed selection invalidates it.
            int before[T_STATES], after[T_STATES];
            taskCounts(before);
            task.next = 0;
            pollTask(GetTickCount64());
            if (!task.retry || overlay != TASK_REVIEW)
                return;
            taskCounts(after);
            if (memcmp(before, after, sizeof(before)))
                return;
            task.force = true;
        }
        applyTask();
    } else if (overlay == TASK_RESULT && cmd == A_TASK_ADMIN && !task.adminReview && !isAdministrator()) {
        W *args = reviewArgs();
        if (!args) {
            clearPopup();
            toast(L"Could not pass the full selection. Review smaller groups.");
            return;
        }
#ifdef QA
        toast(L"Administrator launch disabled in tests.");
#else
        if ((INT_PTR)ShellExecuteW(win, L"runas", exe, *args ? args : NULL, folder, SW_SHOWNORMAL) <= 32)
            toast(L"Administrator window cancelled.");
        else
            toast(L"Review the selection in the administrator window.");
#endif
        free(args);
        clearPopup();
    } else
        clearPopup();
}
