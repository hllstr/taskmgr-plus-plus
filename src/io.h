// SPDX-License-Identifier: GPL-3.0-only
// Optional real-time native I/O accounting. No file names, network addresses
// or payloads are retained. Never attach to, restart, or stop another session.
#include <evntrace.h>
#include <evntcons.h>
typedef struct {
    EVENT_TRACE_PROPERTIES p;
    W name[128];
} TraceProps;
static TraceProps traceProps;
static TRACEHANDLE ownedSession, reader = (TRACEHANDLE)INVALID_PROCESSTRACE_HANDLE;
static HANDLE readerThread;
static SRWLOCK ioLock = SRWLOCK_INIT;
typedef struct {
    DWORD key;
    int index;
} Link;
static Link threadMap[32768], pidMap[16384];
typedef struct {
    U key, net, io;
    double netRate, diskRate;
} Rates;
static Rates rates[MAXR];
static U lastIO;
static void rememberId(Link *arr, int n, DWORD id, int index) {
    if (!id)
        return;
    int i = (id * 2654435761u >> 8) % n;
    for (int j = 0; j < n; j++, i = (i + 1) % n)
        if (!arr[i].key || arr[i].key == id) {
            arr[i] = (Link){id, index};
            return;
        }
}
static int lookupId(Link *arr, int n, DWORD id) {
    if (!id)
        return -1;
    int i = (id * 2654435761u >> 8) % n;
    for (int j = 0; j < n && arr[i].key; j++, i = (i + 1) % n)
        if (arr[i].key == id)
            return arr[i].index;
    return -1;
}
static void WINAPI accountEvent(EVENT_RECORD *e) {
    const DWORD provider = e->EventHeader.ProviderId.Data1;
    int op = e->EventHeader.EventDescriptor.Opcode;
    DWORD bytes = 0, id = 0;
    BYTE *data = (BYTE *)e->UserData;
    bool disk = provider == 0x3d6fa8d4;
    if (!data)
        return;
    if (disk && (op == 10 || op == 11) && e->EventHeader.EventDescriptor.Version >= 3) {
        int offset = e->EventHeader.Flags & EVENT_HEADER_FLAG_32_BIT_HEADER ? 40 : 48;
        if (e->UserDataLength < offset + 4)
            return;
        memcpy(&bytes, data + 8, 4);
        memcpy(&id, data + offset, 4);
    } else if ((provider == 0x9a280ac0 || provider == 0xbf3a50c5) &&
               (op == 10 || op == 11 || op == 26 || op == 27) && e->UserDataLength >= 8) {
        memcpy(&id, data, 4);
        memcpy(&bytes, data + 4, 4);
    } else
        return;
    AcquireSRWLockExclusive(&ioLock);
    int j = disk ? lookupId(threadMap, N(threadMap), id) : lookupId(pidMap, N(pidMap), id);
    if (j >= 0) {
        if (disk)
            rates[j].io += bytes;
        else
            rates[j].net += bytes;
    }
    ReleaseSRWLockExclusive(&ioLock);
}
static DWORD WINAPI consumeTrace(LPVOID ctx) {
    (void)ctx;
    TRACEHANDLE h = reader;
    return ProcessTrace(&h, 1, NULL, NULL);
}
static void stopIO(void) {
    if (ownedSession) {
        ControlTraceW(ownedSession, NULL, &traceProps.p, EVENT_TRACE_CONTROL_STOP);
        ownedSession = 0;
    }
    if (reader != (TRACEHANDLE)INVALID_PROCESSTRACE_HANDLE) {
        CloseTrace(reader);
        reader = (TRACEHANDLE)INVALID_PROCESSTRACE_HANDLE;
    }
    if (readerThread) {
        WaitForSingleObject(readerThread, INFINITE);
        CloseHandle(readerThread);
        readerThread = NULL;
    }
    lastIO = 0;
}
static void updateIO(void) {
    if (!ownedSession)
        return;
    HANDLE threads = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 t = {sizeof(t)};
    AcquireSRWLockExclusive(&ioLock);
    double dt = (now - lastIO) / 1000.;
    memset(pidMap, 0, sizeof(pidMap));
    memset(threadMap, 0, sizeof(threadMap));
    each (i, count) {
        Rates v = rates[i];
        bool valid = lastIO && dt > 0 && v.key == pr[i].key;
        rates[i] = (Rates){pr[i].key, 0, 0, valid ? v.net / dt : -1, valid ? v.io / dt : -1};
        rememberId(pidMap, N(pidMap), pr[i].pid, i);
    }
    if (threads != INVALID_HANDLE_VALUE) {
        if (Thread32First(threads, &t)) {
            do {
                int p = lookupId(pidMap, N(pidMap), t.th32OwnerProcessID);
                if (p >= 0)
                    rememberId(threadMap, N(threadMap), t.th32ThreadID, p);
            } while (Thread32Next(threads, &t));
        }
        CloseHandle(threads);
    }
    lastIO = now;
    ReleaseSRWLockExclusive(&ioLock);
}
static ULONG startIO(void) {
    if (ownedSession)
        return 0;
    memset(&traceProps, 0, sizeof(traceProps));
    EVENT_TRACE_PROPERTIES *p = &traceProps.p;
    p->Wnode.BufferSize = sizeof(traceProps);
    p->Wnode.ClientContext = 1;
    p->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    p->BufferSize = 32;
    p->MinimumBuffers = 4;
    p->MaximumBuffers = 32;
    p->FlushTimer = 1;
    p->LogFileMode = EVENT_TRACE_SYSTEM_LOGGER_MODE | EVENT_TRACE_REAL_TIME_MODE;
    p->EnableFlags = EVENT_TRACE_FLAG_DISK_IO | EVENT_TRACE_FLAG_NETWORK_TCPIP;
    p->LoggerNameOffset = offsetof(TraceProps, name);
    W session[80];
    fmt(session, L"TaskmgrPP-Session-%lu", GetCurrentProcessId());
    TRACEHANDLE sessionHandle = 0;
    ULONG err = StartTraceW(&sessionHandle, session, p);
    if (err)
        return err;
    ownedSession = sessionHandle;
    EVENT_TRACE_LOGFILEW log = {0};
    log.LoggerName = session;
    log.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
    log.EventRecordCallback = accountEvent;
    reader = OpenTraceW(&log);
    if (reader == (TRACEHANDLE)INVALID_PROCESSTRACE_HANDLE) {
        err = GetLastError();
        stopIO();
        return err;
    }
    updateIO();
    readerThread = CreateThread(NULL, 0, consumeTrace, NULL, 0, NULL);
    if (!readerThread) {
        err = GetLastError();
        stopIO();
        return err;
    }
    return ERROR_SUCCESS;
}
