// SPDX-License-Identifier: GPL-3.0-only
// Stress the two independent UTF-16 stores without opening process handles.
#include "host.c"

static void makeName(W *out, int id) {
    int size = (int[]){31, 32, 33, 259}[id % 4];
    int pos = swprintf(out, 260, L"\u7a97-%04d-", id);
    while (pos < size - 6)
        out[pos++] = L'\u03a9';
    out[pos++] = 0xd83d;
    out[pos++] = 0xde80;
    lstrcpynW(out + pos, L".exe", 5);
}
static int validName(int i) {
    Process *p = pr + i;
    W expected[260];
    makeName(expected, p->history);
    return p->pid == (DWORD)p->history + 1 && p->longSlot == (wcslen(expected) >= 32 ? i + 1u : 0) &&
           !wcscmp(expected, processName(p)) && !wcscmp(expected, historyName(usage + p->history));
}
int main(int argc, char **argv) {
    goose_init(argc, argv);
    pr = tableMemory(MAXR * sizeof(*pr));
    usage = tableMemory(MAXR * sizeof(*usage));
    processNames = tableMemory(MAXR * sizeof(LongName));
    historyNames = tableMemory(MAXR * sizeof(LongName));
    if (!pr || !usage || !processNames || !historyNames)
        return 2;

    W name[260];
    each (i, MAXR) {
        makeName(name, i);
        growTable(pr, i, sizeof(*pr));
        growTable(usage, i, sizeof(*usage));
        pr[i] = (Process){.pid = i + 1, .history = i};
        bindings[i].window = (HWND)(uintptr_t)pr[i].pid;
        pr[i].longSlot = storeName(pr[i].name, processNames, i, name);
        usage[i].longSlot = storeName(usage[i].name, historyNames, i, name);
        count++;
        nu++;
        if (!validName(i))
            return 3;
    }
    makeName(name, MAXR - 1);
    if (usageOf(name) != MAXR - 1 || usageOf(L"new.exe") != -1)
        return 4;
    // Retire out of order. Immediately reuse the vacated slot to expose any
    // reference to the previous tail, including a name that straddles pages.
    unsigned seed = 17;
    while (count) {
        seed = seed * 1664525u + 1013904223u;
        int i = seed % count;
        if (!validName(i))
            return 5;
        removeProcess(i);
        if (bindings[count].window || (i < count && (uintptr_t)bindings[i].window != pr[i].pid))
            return 8;
        makeName(name, MAXR + 3);
        pr[count].longSlot = storeName(pr[count].name, processNames, count, name);
        if (i < count && !validName(i))
            return 6;
    }
    each (i, MAXR) {
        makeName(name, i);
        if (wcscmp(name, historyName(usage + i)))
            return 7;
    }
    VirtualFree(pr, 0, MEM_RELEASE);
    VirtualFree(usage, 0, MEM_RELEASE);
    VirtualFree(processNames, 0, MEM_RELEASE);
    VirtualFree(historyNames, 0, MEM_RELEASE);
    goose_exit();
    printf("names=%d history=%d removals=%d\n", MAXR, nu, MAXR);
    return 0;
}
