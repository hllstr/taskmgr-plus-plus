// SPDX-License-Identifier: GPL-3.0-only
// A header is a view, not a PID. Keep its original members across refreshes.
typedef struct {
    DWORD pid;
    U start;
} TaskIdentity;
ABI_SIZE(TaskIdentity, Identity);
ABI_FIELD(TaskIdentity, Identity, pid);
_Static_assert(offsetof(TaskIdentity, start) == offsetof(Identity_g, birth_g), "Creation time");
#ifdef QA
static TaskIdentity identityOf(Process *p) {
    return (TaskIdentity){p->pid, p->start};
}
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
    int i = resolve_identity(SAMPLES, id.pid, id.start);
    return (unsigned)i < (unsigned)count ? pr + i : NULL;
}
static bool captureGroup(Row *r) {
    return capture_group(desk.page_g, SAMPLES, RECORDS, r ? (int)(r - rows) : -1);
}
#ifdef QA
static bool groupIncludes(Process *p) { return group_has(p->pid, p->start); }
#endif
static void markGroup(void) {
    Marked_g result = mark_group(SAMPLES, KEYS(marks, N(marks)), nm);
    nm = result.count_g;
    toast(L"Group    %d marked    %d skipped", result.matched_g, result.skipped_g);
    changed = true;
}
