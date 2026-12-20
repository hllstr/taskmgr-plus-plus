// SPDX-License-Identifier: GPL-3.0-only
// A header is a view, not a PID. Keep its original members across refreshes.
typedef struct {
    DWORD pid;
    U start;
} TaskIdentity;
typedef struct {
    U header;
    TaskIdentity root, *members;
    int count;
} GroupSelection;
static GroupSelection groupSelection;

static TaskIdentity identityOf(Process *p) {
    return (TaskIdentity){p->pid, p->start};
}
#ifdef QA
// QA can send window messages or terminate only its disposable children.
static TaskIdentity taskTestIds[8];
static bool taskTestAllowed(TaskIdentity id) {
    each (i, N(taskTestIds))
        if (id.pid == taskTestIds[i].pid && id.start == taskTestIds[i].start && id.start)
            return true;
    return false;
}
#endif
static Process *resolveIdentity(TaskIdentity id) {
    int i = findProc(id.pid);
    return i >= 0 && id.start && pr[i].start == id.start ? pr + i : NULL;
}
static void releaseGroup(void) {
    free(groupSelection.members);
    groupSelection = (GroupSelection){0};
}
static bool captureGroup(Row *r) {
    releaseGroup();
    if (page != 0 || !r || r->child >= 0)
        return false;
    Process *root = procByKey(r->key ^ 0x8000000000000000ULL);
    if (!root || root->pid != r->pid)
        return false;
    int index = (int)(r - rows), n = 0;
    each (i, nrows)
        if (rows[i].child > 0 && rows[i].family == index)
            n++;
    if (!n || n > MAXR)
        return false;
    TaskIdentity *ids = calloc(n, sizeof(*ids));
    if (!ids)
        return false;
    groupSelection = (GroupSelection){r->key, identityOf(root), ids, 0};
    each (i, nrows) {
        Row *member = &rows[i];
        if (member->child <= 0 || member->family != index)
            continue;
        int j = findProc(member->pid);
        if (j < 0 || pr[j].key != member->key) {
            releaseGroup();
            return false;
        }
        ids[groupSelection.count++] = identityOf(&pr[j]);
    }
    return true;
}
static bool groupIncludes(Process *p) {
    each (i, groupSelection.count) {
        TaskIdentity id = groupSelection.members[i];
        if (id.pid == p->pid && id.start && id.start == p->start)
            return true;
    }
    return false;
}
static void markGroup(void) {
    int marked = 0, skipped = 0;
    each (i, groupSelection.count) {
        Process *p = resolveIdentity(groupSelection.members[i]);
        if (!p || (nm == MAXR && has(marks, nm, p->key) < 0)) {
            skipped++;
            continue;
        }
        if (has(marks, nm, p->key) < 0)
            marks[nm++] = p->key;
        marked++;
    }
    toast(L"Group    %d marked    %d skipped", marked, skipped);
    changed = true;
}
