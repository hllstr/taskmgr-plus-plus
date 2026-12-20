// SPDX-License-Identifier: GPL-3.0-only
// Read the same Windows providers as PDH. Resolve counter IDs once, since
// counter IDs are installation-specific. Keep two time-adjacent snapshots.
// All offsets, sizes and text boundaries from providers are checked before use.
#include <winperf.h>
enum { R_GPU, R_VRAM, R_CPU, R_DISK, R_TEMP, R_SETS };
enum {
    R_FAMILY = R_SETS,
    R_LOAD = R_FAMILY,
    R_SHARED,
    R_DEDICATED,
    R_IDLE,
    R_MHZ,
    R_QUIET,
    R_BASE,
    R_READ,
    R_WRITE,
    R_KELVIN,
    R_FIELDS
};
static const W *const rawLabel[R_FIELDS] = {L"GPU Engine",
                                            L"GPU Adapter Memory",
                                            L"Processor Information",
                                            L"PhysicalDisk",
                                            L"Thermal Zone Information",
                                            L"Utilization Percentage",
                                            L"Shared Usage",
                                            L"Dedicated Usage",
                                            L"% Processor Time",
                                            L"Processor Frequency",
                                            L"% Idle Time",
                                            L"% Idle Time",
                                            L"Disk Read Bytes/sec",
                                            L"Disk Write Bytes/sec",
                                            L"Temperature"};
static const DWORD rawType[] = {PERF_100NSEC_TIMER,          PERF_COUNTER_LARGE_RAWCOUNT,
                                PERF_COUNTER_LARGE_RAWCOUNT, PERF_100NSEC_TIMER_INV,
                                PERF_COUNTER_RAWCOUNT,       PERF_PRECISION_100NS_TIMER,
                                PERF_PRECISION_TIMESTAMP,    PERF_COUNTER_BULK_COUNT,
                                PERF_COUNTER_BULK_COUNT,     PERF_COUNTER_RAWCOUNT};
static const int rawFirst[] = {R_LOAD, R_SHARED, R_IDLE, R_QUIET, R_KELVIN, R_FIELDS};
typedef struct {
    const W *name;
    U value[4];
    int next;
} RawRow;
typedef struct {
    RawRow *rows;
    int capacity, count;
    int bucket[256]; // one-based row indices
} RawTable;
typedef struct {
    BYTE *bytes;
    DWORD capacity;
    RawTable table[R_SETS];
    DiskRaw disk[ALL_DISKS + 1];
    U stamp, ticks, hz;
} RawFrame;
static RawFrame rawFrame[2];
static int rawLast;
static bool rawOn, rawLocal, v2Active;
static W rawQuery[2][96];
static struct {
    DWORD id[64];
    int count;
} rawKey[R_FIELDS];

static bool rawMatches(int key, DWORD id) {
    each (i, rawKey[key].count)
        if (rawKey[key].id[i] == id)
            return true;
    return false;
}
static bool rawFetch(HKEY source, const W *query, BYTE **buffer, DWORD *capacity, DWORD *size) {
    for (;;) {
        if (!*buffer) {
            *buffer = VirtualAlloc(NULL, *capacity, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            if (!*buffer)
                return false;
        }
        *size = *capacity;
        MEMSTEP("before raw query");
        LSTATUS rc = RegQueryValueExW(source, query, NULL, NULL, *buffer, size);
        MEMSTEP(source == HKEY_PERFORMANCE_TEXT ? "rawInit / Counter dictionary"
                : v2Active                      ? "PerfDisk / registry"
                : rawOn                         ? "rawRead / refresh"
                                                : "rawRead / first sample");
        if (rc != ERROR_MORE_DATA)
            return rc == ERROR_SUCCESS && *size <= *capacity;
        // For HKEY_PERFORMANCE_DATA the returned size is undefined on overflow.
        if (*capacity >= 16 * 1024 * 1024)
            return false;
        VirtualFree(*buffer, 0, MEM_RELEASE);
        *buffer = NULL;
        *capacity *= 2;
    }
}
static bool rawBuildQuery(void) {
    each (i, R_FIELDS)
        if (!rawKey[i].count)
            return false;
    each (t, 2) {
        int pos = 0;
        each (i, R_TEMP + t) {
            if (rawKey[i].count != 1)
                return false;
            int len =
                swprintf(rawQuery[t] + pos, N(rawQuery[t]) - pos, i ? L" %lu" : L"%lu", rawKey[i].id[0]);
            if (len <= 0 || len >= N(rawQuery[t]) - pos)
                return false;
            pos += len;
        }
    }
    return true;
}
static bool rawDictionary(const W *text, DWORD bytes) {
    if (!bytes || (bytes % sizeof(W)))
        return false;
    const W *end = text + bytes / sizeof(W);
    memset(rawKey, 0, sizeof(rawKey));
    while (text < end && *text) {
        const W *sep = wmemchr(text, 0, end - text);
        if (!sep || sep + 1 >= end || !iswdigit(*text))
            return false;
        W *tail;
        DWORD id = wcstoul(text, &tail, 10);
        if (tail != sep || id == MAXDWORD)
            return false;
        text = sep + 1;
        sep = wmemchr(text, 0, end - text);
        if (!sep)
            return false;
        each (i, R_FIELDS) {
            if (!_wcsicmp(text, rawLabel[i]) && !rawMatches(i, id)) {
                if (rawKey[i].count == N(rawKey[i].id))
                    return false;
                rawKey[i].id[rawKey[i].count++] = id;
            }
        }
        text = sep + 1;
    }
    return rawBuildQuery();
}

static RawRow *rawFind(const RawTable *table, const W *name) {
    int n = table->bucket[uid(name, 0) >> 56];
    while (n) {
        RawRow *row = &table->rows[n - 1];
        if (!wcscmp(row->name, name))
            return row;
        n = row->next;
    }
    return NULL;
}
static bool rawResetRows(RawTable *table, int n) {
    if (n > table->capacity) {
        int cap = n + 16;
        RawRow *rows = realloc(table->rows, cap * sizeof(*rows));
        if (!rows)
            return false;
        table->rows = rows;
        table->capacity = cap;
    }
    memset(table->bucket, 0, sizeof(table->bucket));
    table->count = n;
    return true;
}
static bool rawObject(RawTable *table, int set, const PERF_OBJECT_TYPE *o, DiskRaw *disk) {
    // Optional base PhysicalDisk counters on the verified build. Extra fields
    // never invalidate a legacy sample. Match title, type and width together.
    static const DWORD extra[][3] = {{198, PERF_COUNTER_RAWCOUNT, 4},
                                     {206, PERF_AVERAGE_TIMER, 8},
                                     {206, PERF_AVERAGE_BASE, 4},
                                     {214, PERF_COUNTER_COUNTER, 4},
                                     {216, PERF_COUNTER_COUNTER, 4}};
    DWORD aux[N(extra)] = {0};
    bool capture = set == R_DISK && o->ObjectNameTitleIndex == 234 && !wcscmp(osBuild, L"19044");
    if (set == R_DISK)
        memset(disk, 0, (ALL_DISKS + 1) * sizeof(*disk));
    const BYTE *base = (const BYTE *)o;
    if (o->HeaderLength < sizeof(*o) || o->HeaderLength > o->DefinitionLength ||
        o->DefinitionLength > o->TotalByteLength || o->NumInstances < 0 ||
        (DWORD)o->NumInstances >
            (o->TotalByteLength - o->DefinitionLength) / sizeof(PERF_INSTANCE_DEFINITION))
        return false;
    DWORD offset[4] = {0}, width[4] = {0};
    DWORD pos = o->HeaderLength;
    int start = rawFirst[set], fields = rawFirst[set + 1] - start;
    for (DWORD i = 0; i < o->NumCounters; i++) {
        if (pos % 4 || sizeof(PERF_COUNTER_DEFINITION) > o->DefinitionLength - pos)
            return false;
        const PERF_COUNTER_DEFINITION *c = (const void *)(base + pos);
        if (c->ByteLength < sizeof(*c) || c->ByteLength > o->DefinitionLength - pos)
            return false;
        if (capture)
            each (j, N(extra))
                if (c->CounterNameTitleIndex == extra[j][0] && c->CounterType == extra[j][1] &&
                    c->CounterSize == extra[j][2] && c->CounterOffset >= sizeof(PERF_COUNTER_BLOCK))
                    aux[j] = c->CounterOffset;
        each (j, fields) {
            int key = start + j;
            if (c->CounterType != rawType[key - R_FAMILY] || !rawMatches(key, c->CounterNameTitleIndex))
                continue;
            DWORD size = (key == R_MHZ || key == R_KELVIN) ? 4 : 8;
            if (c->CounterSize != size || c->CounterOffset < sizeof(PERF_COUNTER_BLOCK))
                return false;
            offset[j] = c->CounterOffset;
            width[j] = size;
        }
        pos += c->ByteLength;
    }
    each (j, fields)
        if (!width[j])
            return false;
    if (!rawResetRows(table, o->NumInstances))
        return false;
    pos = o->DefinitionLength;
    each (i, table->count) {
        if (pos % 4 || sizeof(PERF_INSTANCE_DEFINITION) > o->TotalByteLength - pos)
            return false;
        const PERF_INSTANCE_DEFINITION *ins = (const void *)(base + pos);
        if (ins->ByteLength > o->TotalByteLength - pos || ins->NameOffset < sizeof(*ins) ||
            ins->NameOffset > ins->ByteLength || ins->NameLength > ins->ByteLength - ins->NameOffset ||
            (ins->NameOffset | ins->NameLength) % sizeof(W) || ins->NameLength < sizeof(W))
            return false;
        RawRow *r = &table->rows[i];
        r->name = (const W *)(base + pos + ins->NameOffset);
        if (r->name[ins->NameLength / sizeof(W) - 1])
            return false;
        pos += ins->ByteLength;
        if (pos % 4 || sizeof(PERF_COUNTER_BLOCK) > o->TotalByteLength - pos)
            return false;
        const PERF_COUNTER_BLOCK *block = (const void *)(base + pos);
        if (block->ByteLength > o->TotalByteLength - pos)
            return false;
        each (j, fields) {
            if (offset[j] > block->ByteLength || width[j] > block->ByteLength - offset[j])
                return false;
            r->value[j] = 0;
            memcpy(&r->value[j], base + pos + offset[j], width[j]);
        }
        if (capture) {
            int no = diskIndex(r->name);
            if (no >= 0) {
                DiskRaw *d = disk + no;
                void *to[] = {&d->queue, &d->time, &d->ops, &d->reads, &d->writes};
                each (j, N(extra))
                    if (aux[j] && aux[j] <= block->ByteLength &&
                        extra[j][2] <= block->ByteLength - aux[j]) {
                        memcpy(to[j], base + pos + aux[j], extra[j][2]);
                        d->have |= 1u << j;
                    }
            }
        }
        unsigned b = uid(r->name, 0) >> 56;
        r->next = table->bucket[b];
        table->bucket[b] = i + 1;
        pos += block->ByteLength;
    }
    return true;
}

static bool rawDecode(RawFrame *frame, DWORD size, bool thermal, bool diskOnly) {
    const PERF_DATA_BLOCK *d = (const void *)frame->bytes;
    if (size < sizeof(*d) || memcmp(d->Signature, L"PERF", 8) || d->TotalByteLength > size ||
        d->HeaderLength < sizeof(*d) || d->HeaderLength > d->TotalByteLength ||
        d->PerfTime100nSec.QuadPart <= 0 || d->PerfTime.QuadPart <= 0 || d->PerfFreq.QuadPart <= 0)
        return false;
    frame->stamp = d->PerfTime100nSec.QuadPart;
    frame->ticks = d->PerfTime.QuadPart;
    frame->hz = d->PerfFreq.QuadPart;
    bool found[R_SETS] = {0};
    DWORD pos = d->HeaderLength;
    for (DWORD i = 0; i < d->NumObjectTypes; i++) {
        if (pos % 4 || sizeof(PERF_OBJECT_TYPE) > d->TotalByteLength - pos)
            return false;
        const PERF_OBJECT_TYPE *o = (const void *)(frame->bytes + pos);
        if (o->TotalByteLength < sizeof(*o) || o->TotalByteLength > d->TotalByteLength - pos)
            return false;
        each (k, R_TEMP + thermal) {
            if (diskOnly && k != R_DISK)
                continue;
            if (!rawMatches(k, o->ObjectNameTitleIndex))
                continue;
            if (found[k] || !rawObject(&frame->table[k], k, o, frame->disk))
                return false;
            found[k] = true;
        }
        pos += o->TotalByteLength;
    }
    each (k, R_TEMP + thermal)
        if ((!diskOnly || k == R_DISK) && !found[k])
            return false;
    return true;
}
static bool rawRead(RawFrame *frame, bool thermal) {
    DWORD size;
    if (!frame->capacity)
        frame->capacity = 64 * 1024;
    return rawFetch(HKEY_PERFORMANCE_DATA, rawQuery[thermal], &frame->bytes, &frame->capacity, &size) &&
           rawDecode(frame, size, thermal, false);
}
#include "perf_v2.h"
static void rawClose(void) {
    v2Stop();
    each (i, 2) {
        if (rawFrame[i].bytes)
            VirtualFree(rawFrame[i].bytes, 0, MEM_RELEASE);
        each (k, R_SETS)
            free(rawFrame[i].table[k].rows);
    }
    memset(rawFrame, 0, sizeof(rawFrame));
    RegCloseKey(HKEY_PERFORMANCE_DATA);
    rawOn = rawLocal = false;
}
static bool rawEnglishInit(void) {
    DWORD capacity = 512 * 1024, size;
    BYTE *data = NULL;
    bool ok = rawFetch(HKEY_PERFORMANCE_TEXT, L"Counter", &data, &capacity, &size) &&
              rawDictionary((const W *)data, size);
    if (data)
        VirtualFree(data, 0, MEM_RELEASE);
    RegCloseKey(HKEY_PERFORMANCE_TEXT);
    MEMSTEP("rawInit / parse and close dictionary");
    rawLast = 0;
    rawOn = ok && rawRead(&rawFrame[0], true);
    MEMSTEP("rawRead / decode");
    if (!rawOn)
        rawClose();
    return rawOn;
}

#ifndef HEAP_FORCE_ENGLISH
#include "counter_ids.h"
#endif
static bool rawInit(void) {
#ifndef HEAP_FORCE_ENGLISH
    bool ok = rawLocalIds();
    MEMSTEP("rawInit / local IDs");
    if (ok) {
        rawLast = 0;
#ifndef HEAP_LEGACY_QUERY
        if (v2Start() && v2Read(&rawFrame[0], true)) {
            rawOn = rawLocal = true;
            return true;
        }
        v2Stop();
#endif
        rawOn = rawRead(&rawFrame[0], true);
        MEMSTEP("rawRead / decode");
        if (rawOn) {
            rawLocal = true;
            return true;
        }
        rawClose();
    }
#endif
    return rawEnglishInit();
}

// Match consecutive instances by their full names, even if the provider has
// reordered them. A new instance needs a baseline before its first rate.
static void rawPublish(const RawFrame *a, const RawFrame *b, bool thermal) {
    double dt = b->stamp > a->stamp ? (double)(b->stamp - a->stamp) : 0.;
    double seconds = b->ticks > a->ticks && b->hz == a->hz ? (double)(b->ticks - a->ticks) / b->hz : 0.;
    each (k, R_TEMP + thermal) {
        const RawTable *table = &b->table[k];
        each (i, table->count) {
            const RawRow *r = &table->rows[i];
            const W *name = r->name;
            const U *v = r->value;
            if (k == R_TEMP) {
                sensorValue(10, name, v[0]);
                continue;
            }
            if (k == R_VRAM) {
                sensorValue(3, name, v[0]);
                sensorValue(4, name, v[1]);
                continue;
            }
            if (k == R_CPU && !_wcsicmp(name, L"_Total"))
                frequency = v[1];
            const RawRow *prev = rawFind(&a->table[k], name);
            if (k == R_DISK) {
                int no = diskIndex(name);
                if (no >= 0)
                    diskCounters(no, &a->disk[no], &b->disk[no], b->hz, seconds, prev != NULL);
            }
            if (!prev)
                continue;
            const U *u = prev->value;
            if (k == R_DISK) {
                if (v[1] <= u[1] || v[0] < u[0] || v[2] < u[2] || v[3] < u[3] || !seconds)
                    continue;
                sensorValue(7, name, 100. * (v[0] - u[0]) / (v[1] - u[1]));
                sensorValue(8, name, (v[2] - u[2]) / seconds);
                sensorValue(9, name, (v[3] - u[3]) / seconds);
            } else if (dt && v[0] >= u[0]) {
                double pct = 100. * (v[0] - u[0]) / dt;
                if (k == R_CPU)
                    sensorValue(5, name, 100. - pct);
                else
                    sensorValue(2, name, pct);
            }
        }
    }
}
