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
    int state;
    W name[64];
    DWORD reserved;
} TaskItem;
// Native slots are stable until the review is destroyed. These objects are
// kept outside the shared Target layout and never enter Goose.
typedef struct {
    HANDLE handle;
    HWND window;
    bool wasVisible;
} TaskBinding;
ABI_SIZE(TaskItem, Target);
ABI_FIELD(TaskItem, Target, name);
ABI_FIELD(TaskItem, Target, state);
_Static_assert(T_READY == 0 && T_CLOSING == 1 && T_PROMPT == 2 && T_HUNG == 3 &&
               T_WINDOWLESS == 4 && T_CLOSED == 5 && T_OPEN == 6 && T_STOPPING == 7 &&
               T_EXITED == 8 && T_DENIED == 9 && T_PROTECTED == 10 && T_MISSING == 11 &&
               T_FAILED == 12 && T_STATES == 13, "actions.goose states");
static struct {
    TaskItem *items;
    TaskBinding *bindings;
    int count, capacity, kind;
    bool force, retry, adminReview, watching, waitQuietly, hadWindow;
    U next, revision;
    W progress[140];
} task;

static void releaseTask(void) {
    each (i, task.count)
        if (task.bindings[i].handle)
            CloseHandle(task.bindings[i].handle);
    free(task.bindings);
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
    task.bindings = calloc(size, sizeof(TaskBinding));
    if (!task.items || !task.bindings) {
        releaseTask();
        toast(L"Not enough memory to review these processes.");
        return false;
    }
    task.capacity = size;
    task.kind = kind;
    task.force = force_command(kind);
    return true;
}
static void addTask(TaskIdentity id) {
    if (task.count >= task.capacity)
        return;
    TaskBinding *binding = &task.bindings[task.count];
    TaskItem *t = &task.items[task.count++];
    t->id = id;
    Process *p = resolveIdentity(id);
    int row = !id.start ? findProc(id.pid) : -1;
    copy(t->name, p ? processName(p) : row >= 0 ? processName(pr + row) : L"Unavailable");
    if (id.pid <= 4 || id.pid == GetCurrentProcessId()) {
        t->state = T_PROTECTED;
        return;
    }
    if (!p) {
        // Without the original creation time, never target a PID in another instance.
        t->state = !id.start ? T_DENIED : T_MISSING;
        return;
    }
    binding->handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, id.pid);
    t->state = binding->handle ? verifyTaskHandle(id, binding->handle) : taskError(GetLastError());
}
static TaskCounts_g taskCounts(void) {
    return task_counts(SLICE(Target, task.items, task.count));
}
static bool showTaskRows(void) {
    int n = book.count_g + task.count;
    if (n > optionCapacity) {
        Option *large = calloc(n, sizeof(*large));
        if (!large) {
            clearPopup();
            toast(L"Cannot show the full process list. No further action taken.");
            return false;
        }
        memcpy(large, opts, book.count_g * sizeof(*opts));
        opts = large;
        optionCapacity = n;
    }
    if (task_rows(DIALOG_OUTPUT, SLICE(Target, task.items, task.count)))
        return true;
    clearPopup();
    toast(L"Cannot show the full process list. No further action taken.");
    return false;
}
static void taskResult(void) {
    TaskCounts_g c = taskCounts();
    desk.refresh_g = changed = true;
    task.watching = task.retry = false;
    TaskMessage_g result = task_message(c, task.count, task.force);
    if (!result.summary_g) {
        if (result.toast_g.units_g.e[0])
            toast(L"%ls", (W *)result.toast_g.units_g.e);
        clearPopup();
        return;
    }
    startPopup(TASK_RESULT, L"", -1, -1);
    result_summary(DIALOG_OUTPUT, c, task.force);
    bool offer = c.denied_g && !isAdministrator() && !task.adminReview;
    result_actions(DIALOG_OUTPUT, SLICE(Target, task.items, task.count), offer, c.denied_g != 0);
    showTaskRows();
}
static void reviewTask(void) {
    TaskCounts_g c = taskCounts();
    int ready = reviewable(c);
    if (!ready) {
        taskResult();
        return;
    }
    startPopup(TASK_REVIEW, L"", -1, -1);
    review_dialog(DIALOG_OUTPUT, task.kind, task.retry, task.force, task.adminReview, c.hung_g != 0, ready, task.count);
    showTaskRows();
}
static bool watchingItem(int i) {
    return task.bindings[i].handle && is_pending(task.items[i].state);
}
static bool ownsWindow(const TaskItem *t, HWND window) {
    DWORD pid = 0;
    return window && GetWindowThreadProcessId(window, &pid) && pid == t->id.pid;
}
#ifdef QA
static DWORD testHungPid;
#endif
static int observeTask(TaskItem *t, const TaskBinding *binding) {
    DWORD wait = WaitForSingleObject(binding->handle, 0);
    if (wait == WAIT_OBJECT_0)
        return T_EXITED;
    if (wait != WAIT_TIMEOUT)
        return T_FAILED;
    if (!binding->window || !follow_window(t->state))
        return t->state;

    // Follow the original window, even when enumeration now finds the save
    // prompt first. Do not use the dialog title or assume a particular app.
    bool valid = ownsWindow(t, binding->window) && (!binding->wasVisible || IsWindowVisible(binding->window));
    bool alive = valid || WaitForSingleObject(binding->handle, 0) != WAIT_OBJECT_0;
    bool enabled = valid && IsWindowEnabled(binding->window);
    bool stalled = enabled && IsHungAppWindow(binding->window);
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
        if (!watchingItem(i))
            continue;
        int state = observeTask(t, &task.bindings[i]);
        if (state != t->state) {
            t->state = state;
            task.revision++;
            update = true;
        }
    }
    TaskCounts_g c = taskCounts();
    Watch_g plan = watch_transition(c, task.hadWindow, task.waitQuietly, task.retry,
                                    update, tick, nativeText(task.count ? task.items[0].name : NULL));
    task.next = plan.next_g;
    switch (plan.effect_g.tag) {
    case WatchEffect_g_Finish_g_k: taskResult(); return;
    case WatchEffect_g_Review_g_k: task.retry = true; reviewTask(); return;
    case WatchEffect_g_Stay_g_k: return;
    case WatchEffect_g_Dismiss_g_k: task.retry = false; dismissPanel(); break;
    }
    const W *text = (W *)plan.text_g.units_g.e;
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
            if (watchingItem(i))
                handles[n++] = task.bindings[i].handle;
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
        TaskBinding *binding = &task.bindings[i];
        if (!may_act(t->state))
            continue;
        if (WaitForSingleObject(binding->handle, 0) == WAIT_OBJECT_0) {
            t->state = T_EXITED;
            continue;
        }
        t->state = verifyTaskHandle(t->id, binding->handle);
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
            HWND window = bindingFor(p)->window;
            if (!ownsWindow(t, window)) {
                t->state = T_WINDOWLESS;
                continue;
            }
            // An existing modal dialog may have been sampled as the main window.
            // Never send WM_CLOSE to a save prompt or a disabled owner.
            HWND root = GetAncestor(window, GA_ROOTOWNER);
            if (root != window && ownsWindow(t, root) && !IsWindowEnabled(root))
                window = root;
            binding->window = window;
            binding->wasVisible = IsWindowVisible(window) != FALSE;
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
    TargetSet_g source = target_set(kind, one != NULL);
    if (source.tag == TargetSet_g_None_g_k) {
        toast(L"Process no longer available.");
        return;
    }
    int slots = target_capacity(source, count, nm, group_count());
    if (!allocateTask(kind, slots))
        return;
    int root = one ? (int)(one - pr) : -1;
    sl_Target_g targets = SLICE(Target, task.items, slots);
    int total = prepare_targets(source, SAMPLES, KEYS(marks, nm),
                                root, targets);
    each (i, total)
        addTask(task.items[i].id);
    if (source.tag == TargetSet_g_Tree_g_k && task.count == 1 && task.items[0].state == T_READY) {
        total = expand_targets(SAMPLES, root, targets);
        for (int i = 1; i < total; i++)
            addTask(task.items[i].id);
    }
    if (!task.count) {
        releaseTask();
        toast(L"No matching processes.");
    } else if (requires_review(kind, task.force))
        reviewTask();
    else
        applyTask();
}
static void actOnGroup(int cmd) {
    GroupAction_g action = group_action(targetKey, cmd);
    switch (action.tag) {
    case GroupAction_g_Stale_g_k: toast(L"Group changed. Select it again."); return;
    case GroupAction_g_Reduce_g_k: reviewReduction(cmd, NULL); return;
    case GroupAction_g_Mark_g_k: markGroup(); return;
    case GroupAction_g_Tree_g_k: {
        Identity_g root = action.u.v_Tree_g.root_g;
        beginTask(A_TREE, resolveIdentity((TaskIdentity){root.pid_g, root.birth_g}));
        return;
    }
    case GroupAction_g_Task_g_k: beginTask(action.u.v_Task_g.command_g, NULL); return;
    }
}
static void endSelection(bool force) {
    Row *r = selected();
    int cmd = end_command(r != NULL, r && r->child < 0, nm != 0, force);
    if (r && (cmd == A_GROUP_END || cmd == A_GROUP_FORCE)) {
        targetKey = r->key;
        captureGroup(r);
        actOnGroup(cmd);
        release_group();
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
    if (args && !review_args(task.kind, SLICE(Target, task.items, task.count),
                             (sl_u16){(gs_u16 *)args, REVIEW_LIMIT})) {
        free(args);
        return NULL;
    }
    return args;
}
#if !defined(HEAP_DIAG) && !defined(BENCH)

static bool openReview(const W *args, bool elevated) {
    if (!elevated || !args)
        return false;
    size_t units = wcslen(args);
    if (units < 18 || units >= REVIEW_LIMIT)
        return false;
    int limit = min(MAXR, units / 4);
    TaskIdentity *ids = calloc(limit, sizeof(*ids));
    if (!ids)
        return false;
    ReviewList_g list = parse_review((sl_u16){(gs_u16 *)args, units}, SLICE(Identity, ids, limit));
    if (!list.count_g || !allocateTask(list.kind_g, list.count_g)) {
        free(ids);
        return false;
    }
    task.adminReview = true;
    each (i, list.count_g)
        addTask(ids[i]);
    free(ids);
    reviewTask();
    return true;
}
#endif
static void chooseTask(int cmd) {
    ReviewChoice_g choice = review_choice(cmd, overlay == TASK_REVIEW, overlay == TASK_RESULT,
        task.retry, task.force, task.adminReview, cmd == A_TASK_ADMIN && isAdministrator());
    switch (choice.tag) {
    case ReviewChoice_g_Wait_g_k:
        task.waitQuietly = true;
        watchTask();
        return;
    case ReviewChoice_g_Recheck_g_k: {
        // Counts alone could hide two processes exchanging states.
        U revision = task.revision;
        task.next = 0;
        pollTask(GetTickCount64());
        if (!same_review(task.retry, overlay == TASK_REVIEW, revision, task.revision))
            return;
        task.force = true;
        applyTask();
        return;
    }
    case ReviewChoice_g_Apply_g_k:
        applyTask();
        return;
    case ReviewChoice_g_Elevate_g_k: {
        W *args = reviewArgs();
        if (!args) {
            clearPopup();
            toast(L"Could not pass the full selection. Review smaller groups.");
            return;
        }
#ifdef QA
        toast(L"Administrator launch disabled in tests.");
#else
        if (!shellApi() || (INT_PTR)api_ShellExecuteW(win, L"runas", exe, *args ? args : NULL, folder, SW_SHOWNORMAL) <= 32)
            toast(L"Administrator window cancelled.");
        else
            toast(L"Review the selection in the administrator window.");
#endif
        free(args);
        break;
    }
    }
    clearPopup();
}
