// SPDX-License-Identifier: GPL-3.0-only
// Diagnostic executable only. Compare consecutive default-heap walks.
// The first appearance of a surviving (address,size) pair is evidence of
// an interval, not proof of an allocation stack. No addresses are logged.
#define LAB_N 16384
typedef struct {
    uintptr_t ptr;
    DWORD size;
    unsigned label;
} LabBlock;
typedef struct {
    const char *name;
    U bytes, all, lg;
    int count;
} LabStat;
static LabBlock labTable[2][LAB_N];
static LabStat labInfo[128] = {{"not matched"}};
static unsigned labSlots = 1, labLive, labErrors, labSteps;

static unsigned labLabel(const char *name) {
    for (unsigned i = 0; i < labSlots; i++)
        if (!strcmp(labInfo[i].name, name))
            return i;
    if (labSlots == N(labInfo)) {
        labErrors++;
        return 0;
    }
    labInfo[labSlots].name = name;
    return labSlots++;
}
static LabBlock *labFind(unsigned bank, uintptr_t p) {
    unsigned i = (unsigned)(((p >> 4) * 11400714819323198485ULL) >> 50);
    while (labTable[bank][i].ptr && labTable[bank][i].ptr != p)
        i = (i + 1) & (LAB_N - 1);
    return &labTable[bank][i];
}
static void labStep(const char *name) {
    DWORD saved = GetLastError();
    unsigned label = labLabel(name), next = 1 - labLive;
    memset(labTable[next], 0, sizeof(labTable[next]));
    HANDLE heap = GetProcessHeap();
    PROCESS_HEAP_ENTRY e = {0};
    int count = 0;
    bool complete = false;
    U start = GetTickCount64();
    if (heap && HeapLock(heap)) {
        for (int j = 0; j < 65536; j++) {
            if (!(j % 128) && GetTickCount64() - start >= 64)
                break;
            if (!HeapWalk(heap, &e)) {
                complete = GetLastError() == ERROR_NO_MORE_ITEMS;
                break;
            }
            if (!(e.wFlags & PROCESS_HEAP_ENTRY_BUSY) || !e.lpData)
                continue;
            if (++count >= LAB_N * 3 / 4)
                break;
            uintptr_t p = (uintptr_t)e.lpData;
            LabBlock *prior = labFind(labLive, p);
            unsigned id = prior->ptr && prior->size == e.cbData ? prior->label : label;
            *labFind(next, p) = (LabBlock){p, e.cbData, id};
        }
        if (!HeapUnlock(heap))
            complete = false;
    }
    if (complete) {
        labLive = next;
        labSteps++;
    } else
        labErrors++;
    SetLastError(saved);
}
static void labPortion(uintptr_t p, DWORD size, U bytes) {
    if (!bytes)
        return;
    LabBlock *e = labFind(labLive, p);
    LabStat *s = &labInfo[e->ptr && e->size == size ? e->label : 0];
    s->count++;
    s->bytes += bytes;
    s->lg = max(s->lg, bytes);
}
static void labBeginMeasure(void) {
    labStep("snapshot setup");
    for (unsigned i = 0; i < labSlots; i++) {
        labInfo[i].bytes = labInfo[i].all = labInfo[i].lg = 0;
        labInfo[i].count = 0;
    }
    each (i, LAB_N) {
        LabBlock *b = &labTable[labLive][i];
        if (b->ptr)
            labInfo[b->label].all += b->size;
    }
}
#define MEMSTEP(name) labStep(name)
