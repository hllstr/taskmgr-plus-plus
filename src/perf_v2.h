// SPDX-License-Identifier: GPL-3.0-only
// PerfLib V2 consumer ABI. This MinGW version only declares the provider API.
// The registry path is still needed for PhysicalDisk (a V1 provider).
// Resolve dynamically so machines without these exports can still start.
typedef struct {
    GUID guid;
    DWORD status, size, id, instance, index, reserved;
    W name[4]; // '*' and NUL, padded to 8 bytes
} V2Id;
typedef struct {
    DWORD size, count;
    LONGLONG ticks, time100, hz;
    SYSTEMTIME time;
} V2Header;
typedef struct {
    DWORD status, type, size, reserved;
} V2Counter;
typedef struct {
    DWORD size, count;
} V2Instances;
typedef struct {
    DWORD size, id;
} V2Instance;
typedef struct {
    DWORD bytes, size;
} V2Data;
_Static_assert(sizeof(V2Id) == 48 && sizeof(V2Header) == 48 && sizeof(V2Counter) == 16, "PerfLib ABI");

static const GUID v2Guid[R_SETS] = {
    [R_GPU] = {0x978c167d, 0x4764, 0x4d9c, {0x98, 0x24, 0x14, 0x74, 0x73, 0x51, 0xdc, 0x81}},
    [R_VRAM] = {0xbe2139c7, 0xab81, 0x424d, {0xb1, 0x07, 0xd8, 0x7f, 0x7c, 0x93, 0x22, 0xac}},
    [R_CPU] = {0xb4fc721a, 0x0378, 0x476f, {0x89, 0xba, 0xa5, 0xa7, 0x9f, 0x81, 0x0b, 0x36}},
    [R_TEMP] = {0x52bc5412, 0xdac2, 0x449c, {0x8b, 0xc2, 0x96, 0x44, 0x38, 0x88, 0xfe, 0x6b}}};
typedef struct {
    int set, field;
    DWORD id;
} V2Field;
static const V2Field v2Wanted[] = {{R_GPU, R_LOAD, 2}, {R_VRAM, R_SHARED, 3}, {R_VRAM, R_DEDICATED, 2},
                                   {R_CPU, R_IDLE, 0}, {R_CPU, R_MHZ, 17},    {R_TEMP, R_KELVIN, 0}};
typedef struct {
    HANDLE handle;
    int n;
    V2Field order[N(v2Wanted)];
} V2Query;
static V2Query v2Queries[2];
static DWORD(WINAPI *v2QueryData)(HANDLE, void *, DWORD, DWORD *);
static DWORD(WINAPI *v2Close)(HANDLE);
static W v2DiskName[16];

static void v2Stop(void) {
    each (i, 2) {
        if (v2Queries[i].handle)
            v2Close(v2Queries[i].handle);
        v2Queries[i] = (V2Query){0};
    }
    v2Active = false;
}

#if !defined(HEAP_LEGACY_QUERY) && !defined(HEAP_FORCE_ENGLISH)
static bool v2Start(void) {
    HMODULE adv = GetModuleHandleW(L"advapi32.dll");
    if (!adv || fmt(v2DiskName, L"%lu", rawKey[R_DISK].id[0]) <= 0)
        return false;
    DWORD(WINAPI * openQuery)(LPCWSTR, HANDLE *) = (void *)GetProcAddress(adv, "PerfOpenQueryHandle");
    DWORD(WINAPI * add)(HANDLE, V2Id *, DWORD) = (void *)GetProcAddress(adv, "PerfAddCounters");
    DWORD(WINAPI * info)(HANDLE, void *, DWORD, DWORD *) =
        (void *)GetProcAddress(adv, "PerfQueryCounterInfo");
    v2QueryData = (void *)GetProcAddress(adv, "PerfQueryCounterData");
    v2Close = (void *)GetProcAddress(adv, "PerfCloseQueryHandle");
    if (!openQuery || !add || !info || !v2QueryData || !v2Close)
        return false;
    each (t, 2) {
        V2Query *q = &v2Queries[t];
        HANDLE handle = NULL;
        if (openQuery(NULL, &handle) || !handle)
            return false;
        q->handle = handle;
        MEMSTEP("PerfLib / open");
        _Alignas(8) V2Id ids[N(v2Wanted)] = {0};
        each (i, N(v2Wanted)) {
            V2Field a = v2Wanted[i];
            if ((a.set == R_TEMP) != t)
                continue;
            ids[q->n++] = (V2Id){v2Guid[a.set], 0, sizeof(V2Id), a.id, MAXDWORD, 0, 0, L"*"};
        }
        DWORD bytes = q->n * sizeof(V2Id), out = 0;
        if (add(q->handle, ids, bytes))
            return false;
        MEMSTEP(t ? "PerfLib / add thermal" : "PerfLib / add CPU GPU VRAM");
        each (i, q->n)
            if (ids[i].status)
                return false;
        // Index is assigned by Windows. Verify both the returned keys and the
        // permutation, including duplicate index and missing key detection.
        memset(ids, 0, sizeof(ids));
        if (info(q->handle, ids, sizeof(ids), &out) || out != bytes)
            return false;
        MEMSTEP("PerfLib / order");
        bool seen[N(v2Wanted)] = {0};
        each (i, q->n) {
            V2Id *r = &ids[i];
            if (r->size != sizeof(*r) || r->status || r->index >= (DWORD)q->n || r->instance != MAXDWORD ||
                r->name[0] != L'*' || r->name[1] || q->order[r->index].field)
                return false;
            each (j, N(v2Wanted)) {
                V2Field a = v2Wanted[j];
                if (!seen[j] && (a.set == R_TEMP) == t && a.id == r->id &&
                    !memcmp(&r->guid, &v2Guid[a.set], sizeof(GUID))) {
                    q->order[r->index] = a;
                    seen[j] = true;
                    break;
                }
            }
            if (!q->order[r->index].field)
                return false;
        }
    }
    v2Active = true;
    return true;
}
#endif

// One PERF_MULTIPLE_INSTANCES result per selected field. The second column of
// CPU and adapter memory must match the first by full name at every row.
// Reject reordered pairs instead of merging values across instances.
static bool v2Column(RawTable *table, const BYTE *p, DWORD size, V2Field field, bool first) {
    if (size < sizeof(V2Instances))
        return false;
    const V2Instances *m = (const void *)p;
    if (m->size != size || m->count > (size - sizeof(*m)) / 32)
        return false;
    if (first) {
        if (!rawResetRows(table, (int)m->count))
            return false;
    } else if ((DWORD)table->count != m->count)
        return false;
    int slot = field.field - rawFirst[field.set];
    DWORD width = field.field == R_MHZ || field.field == R_KELVIN ? 4 : 8;
    DWORD pos = sizeof(*m);
    each (i, table->count) {
        if (size - pos < sizeof(V2Instance))
            return false;
        const V2Instance *ins = (const void *)(p + pos);
        if (ins->size < 16 || ins->size % 8 || ins->size > size - pos)
            return false;
        const W *name = (const void *)(ins + 1);
        if (!wmemchr(name, 0, (ins->size - sizeof(*ins)) / sizeof(W)))
            return false;
        pos += ins->size;
        if (size - pos < sizeof(V2Data))
            return false;
        const V2Data *d = (const void *)(p + pos);
        if (d->bytes != width || d->size != 16 || d->size > size - pos)
            return false;
        RawRow *row = &table->rows[i];
        if (first) {
            row->name = name;
            unsigned b = uid(name, 0) >> 56;
            row->next = table->bucket[b];
            table->bucket[b] = i + 1;
        } else if (wcscmp(name, row->name))
            return false;
        row->value[slot] = 0;
        memcpy(&row->value[slot], d + 1, width);
        pos += d->size;
    }
    return pos == size;
}
static bool v2Decode(RawFrame *frame, int mode, const BYTE *data, DWORD bytes) {
    const V2Query *q = &v2Queries[mode];
    if (bytes < sizeof(V2Header) || bytes % 8)
        return false;
    const V2Header *h = (const void *)data;
    if (h->size != bytes || h->count != (DWORD)q->n || h->time100 <= 0 || h->hz <= 0)
        return false;
    bool seen[R_SETS] = {0};
    DWORD pos = sizeof(*h);
    each (i, q->n) {
        if (bytes - pos < sizeof(V2Counter))
            return false;
        const V2Counter *c = (const void *)(data + pos);
        V2Field f = q->order[i];
        if (c->status || c->type != 4 || c->size % 8 || c->size < sizeof(*c) || c->size > bytes - pos ||
            !v2Column(&frame->table[f.set], data + pos + sizeof(*c), c->size - sizeof(*c), f, !seen[f.set]))
            return false;
        seen[f.set] = true;
        pos += c->size;
    }
    // Keep the disk's own high-resolution ticks for bytes/sec. Only CPU and
    // engine timers use the V2 clock. Never use the later thermal timestamp.
    if (!mode)
        frame->stamp = h->time100;
    return pos == bytes;
}
static bool v2Read(RawFrame *frame, bool thermal) {
    // Store all replies in the frame's existing buffer. Do not retain pointers
    // until the entire frame fits. Retry on growth without publishing partial data.
    if (!frame->capacity)
        frame->capacity = 64 * 1024;
    if (frame->capacity % 8 || frame->capacity > 16 * 1024 * 1024)
        return false;
    for (;;) {
        DWORD diskBytes, offset[2], size[2] = {0};
        if (!rawFetch(HKEY_PERFORMANCE_DATA, v2DiskName, &frame->bytes, &frame->capacity, &diskBytes))
            return false;
        DWORD pos = (diskBytes + 7u) & ~7u;
        bool grow = false;
        each (t, 1 + thermal) {
            offset[t] = pos;
            DWORD avail = frame->capacity - pos;
            DWORD rc = avail ? v2QueryData(v2Queries[t].handle, frame->bytes + pos, avail, &size[t])
                             : ERROR_MORE_DATA;
            MEMSTEP(t ? "PerfLib / thermal data" : "PerfLib / CPU GPU VRAM data");
            if (rc == ERROR_NOT_ENOUGH_MEMORY || rc == ERROR_MORE_DATA || rc == ERROR_INSUFFICIENT_BUFFER) {
                grow = true;
                break;
            }
            if (rc || size[t] > avail || size[t] % 8)
                return false;
            pos += size[t];
        }
        if (!grow) {
            if (!rawDecode(frame, diskBytes, false, true))
                return false;
            each (t, 1 + thermal)
                if (!v2Decode(frame, t, frame->bytes + offset[t], size[t]))
                    return false;
            MEMSTEP("PerfLib / decode");
            return true;
        }
        if (frame->capacity >= 16 * 1024 * 1024)
            return false;
        VirtualFree(frame->bytes, 0, MEM_RELEASE);
        frame->bytes = NULL;
        frame->capacity *= 2;
    }
}
