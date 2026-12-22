// SPDX-License-Identifier: GPL-3.0-only
// Only the disposable process launched by dummyTest can pass the QA gate.
static void reductionChecks(Process *p, HANDLE child) {
    reduceTestPid = p->pid;
    reduceTestStart = created(child);
    reduceTestCalls = 0;
    pageTo(1);
    hit(51, false);
    paintGrid();
    int buttonX = Wd - 38;
    int savedWidth = Wd, savedHeight = Ht;
    Wd = 74;
    Ht = 17;
    paintGrid();
    CHECK(hitAt(Wd - 38, 4) == 60);
    Wd = savedWidth;
    Ht = savedHeight;
    paintGrid();
    CHECK(hitAt(buttonX, 4) == 60);
    hit(60, false);
    paintGrid();
    CHECK(overlay == REDUCE_REVIEW && choice == 0 && reduction.count == 1 &&
          reduction.result.selected == 1);
    if (overlay != REDUCE_REVIEW || reduction.count != 1)
        goto done;
    CHECK(reduction.list[0].pid == p->pid && reduction.list[0].start == reduceTestStart);
    snapshot("reduce-review.bmp");
    choice = REDUCE_ROWS;
    inputKey(VK_SPACE);
    CHECK(!reduction.result.selected && opts[choice].text[1] == L' ');
    choice = 1;
    choose();
    CHECK(overlay == REDUCE_REVIEW && !reduceTestCalls);
    choice = 2;
    choose();
    CHECK(reduction.result.selected == 1 && opts[REDUCE_ROWS].text[1] == L'x');
    inputKey(VK_ESCAPE);
    CHECK(!overlay && !reduction.list && !reduceTestCalls);
    menuOpen(PALETTE, -1, -1);
    copy(entry, L"reduce memory");
    findOptions();
    CHECK(shownOpts == 1 && opts[mapOpts[0]].id == A_REDUCE);
    choose();
    CHECK(overlay == REDUCE_REVIEW && reduction.count == 1);
    inputKey(VK_ESCAPE);
    targetKey = p->key;
    action(A_REDUCE_ONE);
    CHECK(overlay == REDUCE_REVIEW && reduction.count == 1);
    if (overlay != REDUCE_REVIEW)
        goto done;
    // A reused PID, a different session, and Windows processes are rejected.
    reduction.owner.session++;
    CHECK(!canReduce(p, bindingFor(p)->handle));
    reduction.owner.session--;
    int g = p->group;
    p->group = 2;
    CHECK(!canReduce(p, bindingFor(p)->handle));
    p->group = g;
    reduction.list[0].start++;
    choice = 1;
    choose();
    CHECK(overlay == REDUCE_RUNNING && !reduceTestCalls);
    now = GetTickCount64();
    advanceReduction();
    CHECK(!reduction.result.ok && reduction.result.skipped == 1 && !reduceTestCalls);
    finishReduction(false);
    CHECK(overlay == REDUCE_RESULT && !reduction.list);
    clearPopup();
    marks[0] = p->key;
    nm = 1;
    action(A_REDUCE_MARKED);
    CHECK(reduction.count == 1 && overlay == REDUCE_REVIEW);
    if (overlay != REDUCE_REVIEW)
        goto done;
    choice = 1;
    choose();
    inputKey(VK_ESCAPE);
    CHECK(overlay == REDUCE_RESULT && lastReduction.stopped && lastReduction.attempted == 0 &&
          !reduceTestCalls);
    clearPopup();
    nm = 0;
    memset(&lastReduction, 0, sizeof(lastReduction));
    action(A_REDUCE);
    if (overlay != REDUCE_REVIEW) {
        CHECK(false);
        goto done;
    }
    // Multi-batch scheduling with deliberately invalid identities. No trim permitted.
    ReduceTarget *extra = calloc(8, sizeof(*extra));
    if (!extra) {
        CHECK(false);
        goto done;
    }
    each (k, 8) {
        extra[k] = reduction.list[0];
        extra[k].start++;
    }
    free(reduction.list);
    reduction.list = extra;
    reduction.count = reduction.result.selected = 8;
    choice = 1;
    choose();
    now = GetTickCount64();
    advanceReduction();
    CHECK(reduction.result.attempted > 0 && reduction.result.attempted <= 3 && reduceTestCalls == 0);
    inputKey(VK_ESCAPE);
    CHECK(lastReduction.stopped && !reduction.list && lastReduction.skipped == lastReduction.attempted);
    clearPopup();
    memset(&lastReduction, 0, sizeof(lastReduction));
    action(A_REDUCE);
    if (overlay != REDUCE_REVIEW) {
        CHECK(false);
        goto done;
    }
    choice = 1;
    choose();
    CHECK(overlay == REDUCE_RUNNING);
    U deadline = GetTickCount64() + 2500;
    while (overlay == REDUCE_RUNNING && GetTickCount64() < deadline) {
        now = GetTickCount64();
        advanceReduction();
        paintGrid();
        Sleep(20);
    }
    CHECK(overlay == REDUCE_RESULT && reduceTestCalls == 1 && !reduction.list);
    CHECK(lastReduction.ok == 1 && lastReduction.measured == 1 && !lastReduction.failed &&
          !lastReduction.skipped);
    CHECK(lastReduction.beforeValid && lastReduction.afterValid);
    CHECK(lastReduction.wsBefore >= 24ULL * 1024 * 1024 && lastReduction.wsAfter < lastReduction.wsBefore);
    CHECK(WaitForSingleObject(child, 0) == WAIT_TIMEOUT);
    fprintf(report, "Reduce dummy ok=%d attempts=%d WS %.2f -> %.2f MiB, available %.2f -> %.2f MiB\n",
            lastReduction.ok, reduceTestCalls, lastReduction.wsBefore / 1048576.,
            lastReduction.wsAfter / 1048576., lastReduction.ramBefore / 1048576.,
            lastReduction.ramAfter / 1048576.);
    snapshot("reduce-result.bmp");
    clearPopup();
    paintGrid();
    snapshot("reduce-memory.bmp");
    CHECK(lead[1].key[0] && hwCount >= 3 &&
          !wcscmp(hwRows[hwCount - 3].side[0].value, L"Last memory trim"));
    CHECK(hwCount >= 3 && wcsstr(hwRows[hwCount - 1].side[0].value, L"MiB") &&
          hwRows[hwCount - 1].side[1].value[0] == L'-');
    startPopup(MENU, L"Menu test", -1, -1);
    nm = 1;
    marks[0] = p->key;
    build_menu(DIALOG_OUTPUT, 0, false, true, false, false, nm != 0, true, 0, 0);
    bool haveOne = false, haveMarked = false;
    each (j, book.count_g) {
        if (opts[j].id == A_REDUCE_ONE)
            haveOne = true;
        if (opts[j].id == A_REDUCE_MARKED)
            haveMarked = true;
    }
    CHECK(haveOne && haveMarked);
    nm = 0;
    clearPopup();
    targetKey = 0;
    action(A_REDUCE_ONE);
    CHECK(!overlay && !reduction.list && reduceTestCalls == 1);
done:
    reduceTestPid = 0;
    reduceTestStart = 0;
    if (overlay)
        clearPopup();
    if (overlay)
        clearPopup();
    nm = 0;
    pageTo(0);
}
