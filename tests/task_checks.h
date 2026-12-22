// SPDX-License-Identifier: GPL-3.0-only
// Test-only capabilities. Every process handle belongs to a child of this test.
static bool pickTaskOption(int cmd) {
    findOptions();
    each (i, shownOpts)
        if (opts[mapOpts[i]].id == cmd) {
            choice = i;
            choose();
            return true;
        }
    return false;
}
static void taskSnapshot(const char *file) {
    int savedPage = desk.page_g;
    desk.page_g = ABOUT;
    paintGrid();
    snapshot(file);
    desk.page_g = savedPage;
    paintGrid();
}
static void reviewChecks(Process *p) {
    TaskIdentity id = identityOf(p);
    taskTestIds[0] = id;
    CHECK(taskError(ERROR_ACCESS_DENIED) == T_DENIED);
    CHECK(allocateTask(A_CLOSE, 2));
    addTask(id);
    addTask((TaskIdentity){GetCurrentProcessId(), created(GetCurrentProcess())});
    CHECK(task.items[0].state == T_READY && task.items[1].state == T_PROTECTED);
    // Simulate an OS denial. QA cannot launch an administrator window.
    task.items[0].state = T_DENIED;
    testElevation = 1;
    taskResult();
    CHECK(overlay == TASK_RESULT && choice == 0 && opts[1].id == A_DISMISS);
    testElevation = 0;
    taskResult();
    taskSnapshot("task-denied.bmp");
    CHECK(overlay == TASK_RESULT && choice == 0 && opts[1].id == A_TASK_ADMIN);
    W *args = reviewArgs();
    CHECK(args && begins(args, L"--review-close "));
    task.force = task.retry = true;
    W *retry = reviewArgs();
    CHECK(args && retry && !wcscmp(args, retry));
    free(retry);
    CHECK(pickTaskOption(A_TASK_ADMIN));
    CHECK(!task.items && !overlay && live(p) && wcsstr(notice, L"disabled in tests"));
    CHECK(allocateTask(A_FORCE, 1));
    addTask((TaskIdentity){p->pid, 0});
    taskResult();
    W *unverified = reviewArgs();
    CHECK(overlay == TASK_RESULT && task.items[0].state == T_DENIED && unverified && !*unverified);
    free(unverified);
    inputKey(VK_ESCAPE);
    testElevation = -1;
    CHECK(!task.items);
    CHECK(!openReview(args, false) && !overlay);
    CHECK(!openReview(L"--review-force 1:0", true));
    CHECK(!openReview(L"--review-force 42:35 42:35", true));
    CHECK(!openReview(L"--review-force 4294967296:77", true));
    CHECK(!openReview(L"--review-close 77:1 extra", true));
    CHECK(!openReview(L"--review-close 77:18446744073709551616", true));
    CHECK(openReview(args, true));
    taskSnapshot("task-admin.bmp");
    CHECK(overlay == TASK_REVIEW && task.adminReview && !task.force && choice == 0 && task.count == 1);
    CHECK(task.items && task.items[0].id.pid == p->pid && task.items[0].id.start == p->start);
    inputKey(VK_RETURN);
    CHECK(!overlay && !task.items && live(p));
    free(args);
    W text[100];
    fmt(text, L"--review-force %lu:%llu", p->pid, p->start + 1);
    CHECK(openReview(text, true));
    CHECK(overlay == TASK_RESULT && task.items && task.items[0].state == T_MISSING && live(p));
    clearPopup();
    fmt(text, L"--review-force %lu:%llu", p->pid, p->start);
    CHECK(openReview(text, true));
    CHECK(overlay == TASK_REVIEW && task.force && choice == 0 && live(p));
    inputKey(VK_ESCAPE);
    CHECK(!task.items && live(p));
    HWND original = bindingFor(p)->window;
    bindings[p - pr].window = NULL;
    beginTask(A_CLOSE, p);
    CHECK(overlay == TASK_REVIEW && task.retry && task.watching && !task.force && choice == 0);
    CHECK(task.items && task.items[0].state == T_WINDOWLESS);
    inputKey(VK_ESCAPE);
    bindings[p - pr].window = original;
    CHECK(!overlay && live(p));
}
typedef struct {
    DWORD pid;
    HWND hwnd;
} ChildWindow;
static BOOL CALLBACK findTestWindow(HWND h, LPARAM param) {
    ChildWindow *child = (ChildWindow *)param;
    DWORD pid;
    GetWindowThreadProcessId(h, &pid);
    if (pid != child->pid)
        return TRUE;
    W title[100];
    GetWindowTextW(h, title, N(title));
    if (wcscmp(title, L"Taskmgr++ test child"))
        return TRUE;
    child->hwnd = h;
    return FALSE;
}
static bool selectTestGroup(Process *root) {
    pageTo(0);
    each (i, nv)
        if (at(i) && at(i)->child < 0 && at(i)->pid == root->pid) {
            desk.cursor_g = i;
            reveal();
            return true;
        }
    return false;
}
// These private messages are understood only by the disposable test child.
static bool signalChild(Process *p, HWND window, UINT message) {
    DWORD pid = 0;
    return p && live(p) && taskTestAllowed(identityOf(p)) && GetWindowThreadProcessId(window, &pid) &&
           pid == p->pid && PostMessageW(window, message, 0, 0);
}
static bool childEnabled(HWND window, bool enabled) {
    U limit = GetTickCount64() + 2000;
    while (IsWindow(window) && !!IsWindowEnabled(window) != enabled && GetTickCount64() < limit)
        Sleep(20);
    return IsWindow(window) && !!IsWindowEnabled(window) == enabled;
}
static void promptChecks(Process *p, HANDLE process) {
    HWND h = bindingFor(p)->window;
    beginTask(A_CLOSE, p);
    CHECK(childEnabled(h, false));
    pollTask(task.next);
    CHECK(!overlay && task.watching && task.items && task.items[0].state == T_PROMPT);
    // A save dialog outliving the previous timeout must not trigger force.
    U start = GetTickCount64();
    while (GetTickCount64() - start < 3200 && task.watching && !overlay) {
        Sleep(50);
        pollTask(GetTickCount64());
    }
    CHECK(!overlay && task.watching && live(p) && wcsstr(task.progress, L"response"));
    // Selecting End task again must leave the disabled owner alone.
    beginTask(A_CLOSE, p);
    CHECK(task.watching && !overlay && task.items && task.items[0].state == T_PROMPT);
    writeStatus();
    CHECK(wcsstr(statline, L"response") && !wcsstr(statline, L"seconds"));
    CHECK(signalChild(p, h, WM_APP + 1));
    CHECK(childEnabled(h, true));
    pollTask(task.next);
    CHECK(!overlay && !task.items && live(p) && IsWindow(h));
    writeStatus();
    CHECK(!wcsstr(statline, L"Waiting for your response"));
    // When a force review is already open, the appearance of the prompt
    // must withdraw it. Do not send WM_CLOSE a second time to the prompt.
    testHungPid = p->pid;
    beginTask(A_CLOSE, p);
    CHECK(childEnabled(h, false));
    testHungPid = 0;
    pollTask(task.next);
    CHECK(!overlay && task.watching && task.items && task.items[0].state == T_PROMPT);
    CHECK(signalChild(p, h, WM_APP + 2));
    CHECK(WaitForSingleObject(process, 2500) == WAIT_OBJECT_0);
    // Run the production message wait even though the next scan isn't due.
    task.next = GetTickCount64() + 60000;
    waitForInputOrExit(0);
    CHECK(!overlay && !task.items && wcsstr(notice, L"1 of 1 exited"));
}
static void groupChecks(bool forceBatch) {
    PROCESS_INFORMATION pi[3] = {0};
    Process *children[3] = {0};
    W path[640];
    fmt(path, L"%ls\\qa-child.exe", folder);
    each (i, 3) {
        STARTUPINFOW si = {sizeof(si)};
        W args[80];
        fmt(args, L"qa-child.exe %ls",
            i == 0                  ? L"--hold"
            : i == 2 && !forceBatch ? L"--dialog"
                                    : L"--quick");
        if (!CreateProcessW(path, args, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, folder, &si, &pi[i])) {
            CHECK(false);
            goto cleanup;
        }
        WaitForInputIdle(pi[i].hProcess, 2000);
        taskTestIds[i] = (TaskIdentity){pi[i].dwProcessId, created(pi[i].hProcess)};
    }
    Sleep(120);
    discover();
    each (i, 3) {
        Process *p = children[i] = resolveIdentity(taskTestIds[i]);
        ChildWindow child = {pi[i].dwProcessId, NULL};
        EnumWindows(findTestWindow, (LPARAM)&child);
        if (!p || !live(p) || !child.hwnd) {
            CHECK(false);
            goto cleanup;
        }
        // The test windows stay hidden. Model a family of two and an
        // independent same-name process in the QA inventory only.
        bindings[p - pr].window = child.hwnd;
        p->visible = true;
        p->ppid = i == 1 ? pi[0].dwProcessId : GetCurrentProcessId();
    }
    Process *root = children[0], *leaf = children[1], *other = children[2];
    if (!selectTestGroup(root)) {
        CHECK(false);
        goto cleanup;
    }
    if (forceBatch) {
        menuOpen(MENU, -1, -1);
        CHECK(pickTaskOption(12));
        CHECK(overlay == PALETTE && group_count() == 2);
        CHECK(pickTaskOption(A_GROUP_REDUCE));
        CHECK(overlay == REDUCE_REVIEW && reduction.count == 2);
        if (overlay != REDUCE_REVIEW || reduction.count != 2)
            goto cleanup;
        int before = reduceTestCalls;
        choice = 1;
        choose();
        U deadline = GetTickCount64() + 2500;
        while (overlay == REDUCE_RUNNING && GetTickCount64() < deadline) {
            now = GetTickCount64();
            advanceReduction();
            Sleep(20);
        }
        CHECK(overlay == REDUCE_RESULT && lastReduction.ok == 2 && reduceTestCalls == before + 2 &&
              live(other));
        clearPopup();
        // Window goes away, parent and a windowless helper stay alive.
        HWND leafWindow = bindingFor(leaf)->window;
        bindings[leaf - pr].window = NULL;
        inputKey(VK_F9);
        CHECK(!overlay && task.watching && task.count == 2);
        CHECK(signalChild(root, bindingFor(root)->window, WM_APP + 3));
        U until = GetTickCount64() + 2000;
        while (IsWindow(bindingFor(root)->window) && GetTickCount64() < until)
            Sleep(20);
        pollTask(task.next);
        CHECK(!overlay && !task.items && live(root) && live(leaf) && wcsstr(notice, L"2 still running"));
        bindings[leaf - pr].window = leafWindow;
        menuOpen(MENU, -1, -1);
        CHECK(pickTaskOption(A_GROUP_FORCE));
        CHECK(overlay == TASK_REVIEW && task.count == 2 && choice == 0);
        CHECK(pickTaskOption(A_TASK_KILL));
        CHECK(WaitForSingleObject(pi[0].hProcess, 2500) == WAIT_OBJECT_0 &&
              WaitForSingleObject(pi[1].hProcess, 2500) == WAIT_OBJECT_0);
        pollTask(GetTickCount64() + 5000);
        CHECK(!overlay && !task.items && wcsstr(notice, L"2 of 2 exited") && live(other));
        // The process can also exit while the no-window choice is open.
        HWND h = bindingFor(other)->window;
        bindings[other - pr].window = NULL;
        beginTask(A_CLOSE, other);
        CHECK(overlay == TASK_REVIEW && task.retry && task.watching && choice == 0);
        CHECK(signalChild(other, h, WM_CLOSE));
        CHECK(WaitForSingleObject(pi[2].hProcess, 2500) == WAIT_OBJECT_0);
        waitForInputOrExit(0);
        CHECK(!overlay && !task.items && wcsstr(notice, L"1 of 1 exited"));
        goto cleanup;
    }
    menuOpen(MENU, -1, -1);
    taskSnapshot("task-menu.bmp");
    CHECK(group_count() == 2 && groupIncludes(root) && groupIncludes(leaf) && !groupIncludes(other));
    CHECK(pickTaskOption(A_GROUP_MARK));
    CHECK(nm == 2 && has(marks, nm, root->key) >= 0 && has(marks, nm, leaf->key) >= 0);
    CHECK(!group_count() && has(marks, nm, other->key) < 0);
    menuOpen(MENU, -1, -1);
    CHECK(pickTaskOption(A_GROUP_MARK) && nm == 2);
    beginTask(A_MARKED_END, NULL);
    CHECK(overlay == TASK_REVIEW && task.count == 2 && !task.force && choice == 0);
    inputKey(VK_ESCAPE);
    CHECK(!overlay && !task.items && live(root) && live(leaf) && live(other));
    nm = 0;
    menuOpen(MENU, -1, -1);
    CHECK(pickTaskOption(A_GROUP_REDUCE));
    CHECK(overlay == REDUCE_REVIEW && reduction.count == 2 && reduction.result.selected == 2);
    each (j, reduction.count)
        CHECK(reduction.list[j].pid != other->pid);
    inputKey(VK_ESCAPE);
    CHECK(!reduction.list && !group_count());
    menuOpen(MENU, -1, -1);
    // The third process joins after the menu opens. Only the original
    // pair may enter review even after the model has been rebuilt.
    other->ppid = root->pid;
    buildRows();
    CHECK(pickTaskOption(A_GROUP_FORCE));
    CHECK(overlay == TASK_REVIEW && choice == 0 && task.count == 2 && task.force);
    each (i, task.count)
        CHECK(task.items[i].id.pid != other->pid);
    inputKey(VK_RETURN);
    CHECK(!task.items && live(root) && live(leaf) && live(other));
    other->ppid = GetCurrentProcessId();
    if (!selectTestGroup(root)) {
        CHECK(false);
        goto cleanup;
    }
    menuOpen(PALETTE, -1, -1);
    CHECK(pickTaskOption(A_GROUP_TREE));
    CHECK(task.kind == A_TREE && task.count == 2 && task.force);
    inputKey(VK_ESCAPE);
    // Model a child with a different image name in the QA inventory.
    other->ppid = root->pid;
    copy(other->name, L"qa-helper.exe");
    if (!selectTestGroup(root)) {
        CHECK(false);
        goto cleanup;
    }
    menuOpen(MENU, -1, -1);
    CHECK(group_count() == 2 && !groupIncludes(other));
    CHECK(pickTaskOption(A_GROUP_TREE));
    CHECK(task.kind == A_TREE && task.count == 3 && task.force && choice == 0);
    inputKey(VK_ESCAPE);
    CHECK(live(root) && live(leaf) && live(other));
    other->ppid = GetCurrentProcessId();
    copy(other->name, root->name);
    if (!selectTestGroup(root)) {
        CHECK(false);
        goto cleanup;
    }
    endSelection(true);
    CHECK(task.kind == A_GROUP_FORCE && task.count == 2 && task.force);
    inputKey(VK_ESCAPE);
    inputKey(VK_F9);
    CHECK(!overlay && task.watching && task.count == 2 && !task.force);
    CHECK(WaitForSingleObject(pi[1].hProcess, 2500) == WAIT_OBJECT_0);
    waitForInputOrExit(0);
    pollTask(GetTickCount64() + 60000);
    TaskCounts_g c = taskCounts();
    CHECK(!overlay && task.watching && !task.retry && c.closing_g == 1 && c.exited_g == 1);
    CHECK(live(root) && !live(leaf) && live(other));
    // Report a hung window deterministically without freezing a real application.
    testHungPid = root->pid;
    pollTask(task.next);
    CHECK(overlay == TASK_REVIEW && task.retry && choice == 0);
    taskSnapshot("task-fallback.bmp");
    CHECK(pickTaskOption(A_TASK_WAIT));
    CHECK(!overlay && task.watching && !task.force && live(root));
    pollTask(task.next + 60000);
    CHECK(!overlay && task.watching && live(root));
    inputKey(VK_ESCAPE);
    CHECK(!overlay && !task.items && live(root) && live(other));
    // A stale click on Force kill after a recovery must not take effect.
    beginTask(A_CLOSE, root);
    CHECK(overlay == TASK_REVIEW && task.retry);
    testHungPid = 0;
    CHECK(pickTaskOption(A_TASK_KILL));
    CHECK(!overlay && task.watching && live(root));
    menuOpen(MENU, -1, -1);
    CHECK(overlay == MENU && !task.items);
    clearPopup();
    testHungPid = root->pid;
    beginTask(A_CLOSE, root);
    CHECK(overlay == TASK_REVIEW && task.retry && live(root));
    CHECK(pickTaskOption(A_TASK_KILL));
    testHungPid = 0;
    CHECK(WaitForSingleObject(pi[0].hProcess, 2500) == WAIT_OBJECT_0);
    waitForInputOrExit(0);
    CHECK(!overlay && !task.items && live(other));
    promptChecks(other, pi[2].hProcess);
cleanup:
    testHungPid = 0;
    clearPopup();
    each (i, 3) {
        if (pi[i].hProcess) {
            if (WaitForSingleObject(pi[i].hProcess, 0) == WAIT_TIMEOUT)
                TerminateProcess(pi[i].hProcess, 1);
            CloseHandle(pi[i].hProcess);
            CloseHandle(pi[i].hThread);
        }
    }
    memset(taskTestIds, 0, sizeof(taskTestIds));
    discover();
    pageTo(0);
}
