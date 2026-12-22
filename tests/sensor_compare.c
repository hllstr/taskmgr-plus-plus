// SPDX-License-Identifier: GPL-3.0-only
// Console comparison of the two production decoders and the shared publisher.
// Emit only aggregates. No process names, PIDs or provider strings in the log.
#include "../src/host.c"
enum { GPU, SHARED, DEDICATED, MHZ, TEMP, ACTIVE, READ_MB, WRITE_MB, VALUES };
typedef struct {
    double v[VALUES], core[256];
} Sample;
static Sample publish(RawFrame *a, RawFrame *b, bool thermal) {
    clearDiskDetails();
    memset(engineLoad, 0, sizeof(engineLoad));
    each (i, 256)
        cores[i] = -1;
    sysGpu = frequency = shared = dedicated = temp = diskPct = drate = dwrite = -1;
    if (thermal)
        beginThermalSample();
    rawPublish(a, b, thermal);
    Sample v = {
        {sysGpu, shared / MIB, dedicated / MIB, frequency, temp, diskPct, drate / MIB, dwrite / MIB}};
    memcpy(v.core, cores, sizeof(cores));
    return v;
}
static double ms(LARGE_INTEGER a, LARGE_INTEGER b, LARGE_INTEGER f) {
    return (b.QuadPart - a.QuadPart) * 1000. / f.QuadPart;
}
int main(int argc, char **argv) {
    bool control = argc == 3 && !strcmp(argv[2], "--control");
    if (argc > 3 || (argc == 3 && !control))
        return 1;
    int n = argc >= 2 ? atoi(argv[1]) : 60;
    if (n < 1 || n > 3600)
        return 1;
    DWORD len = sizeof(osBuild);
    RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                 L"CurrentBuildNumber", RRF_RT_REG_SZ, NULL, osBuild, &len);
    bool (*otherReader)(RawFrame *, bool) = control ? rawRead : v2Read;
    // Counter query construction uses Goose even during provider setup.
    goose_init(argc, argv);
    atexit(goose_exit);
    if (!rawLocalIds() || (!control && !v2Start()))
        return 2;
    RawFrame ref[2] = {0};
    LARGE_INTEGER f, t0, t1, t2;
    QueryPerformanceFrequency(&f);
    int missed = 0;
    puts("tick,temp_requested,second_reader_first,old_ms,new_ms,stamp_diff_ms,old_gpu,new_gpu,old_shared_"
         "MiB,new_"
         "shared_MiB,old_dedicated_MiB,new_dedicated_MiB,old_MHz,new_MHz,old_temp_C,new_temp_C,old_disk,"
         "new_disk,old_read_MiBs,new_read_MiBs,old_write_MiBs,new_write_MiBs,cores,mean_core_diff,max_core_"
         "diff,gpu_matches,gpu_unmatched,active_engines,max_engine_diff,other_unmatched");
    for (int i = 0; i <= n; i++) {
        if (i)
            Sleep(1000);
        bool heat = i % 5 == 0 || i > n / 2, rev = i % 2;
        int ix = i % 2;
        RawFrame *a = ref + ix, *b = rawFrame + ix;
        QueryPerformanceCounter(&t0);
        if (!(rev ? otherReader(b, heat) : rawRead(a, heat)))
            return 3;
        QueryPerformanceCounter(&t1);
        if (!(rev ? rawRead(a, heat) : otherReader(b, heat)))
            return 4;
        QueryPerformanceCounter(&t2);
        if (!i)
            continue;
        RawFrame *pa = ref + (1 - ix), *pb = rawFrame + (1 - ix);
        if (a->stamp <= pa->stamp || b->stamp <= pb->stamp || a->ticks <= pa->ticks ||
            b->ticks <= pb->ticks)
            return 5;
        Sample x = publish(pa, a, heat), y = publish(pb, b, heat);
        double mt1 = ms(t0, t1, f), mt2 = ms(t1, t2, f);
        printf("%d,%d,%d,%.4f,%.4f,%.4f", i, heat, rev, rev ? mt2 : mt1, rev ? mt1 : mt2,
               ((I)b->stamp - (I)a->stamp) / 10000.);
        each (j, VALUES) {
            if (j == TEMP && !heat) {
                printf(",,");
                continue;
            }
            if (j != TEMP && (x.v[j] < 0 || y.v[j] < 0))
                missed++;
            if (j == TEMP && (x.v[j] == -1 || y.v[j] == -1))
                missed++;
            printf(",%.7f,%.7f", x.v[j], y.v[j]);
        }
        double sum = 0, peak = 0, maxDiff = 0;
        int coresSeen = 0, matched = 0, unmatched = 0, active = 0, other = 0;
        each (j, 256) {
            if (x.core[j] < 0 && y.core[j] < 0)
                continue;
            if (x.core[j] < 0 || y.core[j] < 0)
                missed++;
            coresSeen++;
            double d = fabs(x.core[j] - y.core[j]);
            sum += d;
            peak = max(peak, d);
        }
        each (j, R_TEMP + heat) {
            RawTable *p = a->table + j, *q = b->table + j;
            int match = 0;
            each (k, p->count) {
                RawRow *r = p->rows + k, *s = rawFind(q, r->name);
                if (!s)
                    continue;
                match++;
                if (j != R_GPU)
                    continue;
                RawRow *r0 = rawFind(&pa->table[j], r->name), *s0 = rawFind(&pb->table[j], r->name);
                if (!r0 || !s0 || r->value[0] < r0->value[0] || s->value[0] < s0->value[0])
                    continue;
                double va = 100. * (r->value[0] - r0->value[0]) / (a->stamp - pa->stamp);
                double vb = 100. * (s->value[0] - s0->value[0]) / (b->stamp - pb->stamp);
                if (va || vb)
                    active++;
                maxDiff = max(maxDiff, fabs(va - vb));
            }
            if (j == R_GPU) {
                matched = match;
                unmatched = p->count + q->count - 2 * match;
            } else
                other += p->count + q->count - 2 * match;
        }
        if (!coresSeen || !matched || other)
            missed++;
        printf(",%d,%.6f,%.6f,%d,%d,%d,%.6f,%d\n", coresSeen, sum / max(1, coresSeen), peak, matched,
               unmatched, active, maxDiff, other);
        fflush(stdout);
    }
    rawClose();
    each (i, 2) {
        if (ref[i].bytes)
            VirtualFree(ref[i].bytes, 0, MEM_RELEASE);
        each (k, R_SETS)
            free(ref[i].table[k].rows);
    }
    return missed ? 6 : 0;
}
