// SPDX-License-Identifier: GPL-3.0-only
// Shared snapshots are borrowed synchronously on the UI thread. Goose never
// owns a Win32 handle. Fail compilation if a native field moves or changes size.
#define ABI_SIZE(T, G) _Static_assert(sizeof(T) == sizeof(G##_g), #T " layout")
#define ABI_FIELD(T, G, F) \
    _Static_assert(offsetof(T, F) == offsetof(G##_g, F##_g) && \
                   sizeof(((T *)0)->F) == sizeof(((G##_g *)0)->F##_g), #T "." #F " layout")
#define SLICE(T, ptr, n) ((sl_##T##_g){(T##_g *)(ptr), (n)})
#define INTS(ptr, n) ((sl_i32){(gs_i32 *)(ptr), (n)})
#define KEYS(ptr, n) ((sl_u64){(gs_u64 *)(ptr), (n)})
static sl_u16 wideSpan(const W *s) {
    return (sl_u16){(gs_u16 *)s, s ? wcslen(s) : 0};
}
#define SAMPLES SLICE(Sample, pr, count)
#define RECORDS SLICE(Record, rows, nrows)
#define DEPARTED SLICE(Departed, exits, N(exits))

ABI_SIZE(Process, Sample);
ABI_FIELD(Process, Sample, pid);
ABI_FIELD(Process, Sample, ppid);
ABI_FIELD(Process, Sample, threads);
ABI_FIELD(Process, Sample, key);
ABI_FIELD(Process, Sample, start);
ABI_FIELD(Process, Sample, time);
ABI_FIELD(Process, Sample, arrivedUntil);
ABI_FIELD(Process, Sample, burstUntil);
ABI_FIELD(Process, Sample, handle);
ABI_FIELD(Process, Sample, window);
ABI_FIELD(Process, Sample, group);
ABI_FIELD(Process, Sample, active);
ABI_FIELD(Process, Sample, history);
ABI_FIELD(Process, Sample, name);
ABI_FIELD(Process, Sample, longSlot);
ABI_FIELD(Process, Sample, cpu);
ABI_FIELD(Process, Sample, mem);
ABI_FIELD(Process, Sample, gpu);
ABI_FIELD(Process, Sample, read);
ABI_FIELD(Process, Sample, write);
ABI_FIELD(Process, Sample, rb);
ABI_FIELD(Process, Sample, wb);
ABI_FIELD(Process, Sample, capturedAt);
ABI_FIELD(Process, Sample, capturedTime);
ABI_FIELD(Process, Sample, capturedRead);
ABI_FIELD(Process, Sample, capturedWrite);
ABI_FIELD(Process, Sample, engine);
ABI_FIELD(Process, Sample, hung);
ABI_FIELD(Process, Sample, fresh);
ABI_FIELD(Process, Sample, priv);

ABI_SIZE(Usage, Totals);
ABI_FIELD(Usage, Totals, name);
ABI_FIELD(Usage, Totals, longSlot);
ABI_FIELD(Usage, Totals, ticks);
ABI_FIELD(Usage, Totals, rd);
ABI_FIELD(Usage, Totals, wr);
ABI_FIELD(Usage, Totals, peak);
ABI_FIELD(Usage, Totals, running);

ABI_SIZE(Row, Record);
ABI_FIELD(Row, Record, key);
ABI_FIELD(Row, Record, pid);
ABI_FIELD(Row, Record, group);
ABI_FIELD(Row, Record, family);
ABI_FIELD(Row, Record, child);
ABI_FIELD(Row, Record, ref);
ABI_FIELD(Row, Record, show);
ABI_FIELD(Row, Record, pin);
ABI_FIELD(Row, Record, flash);
ABI_FIELD(Row, Record, valueTone);
ABI_FIELD(Row, Record, text);
ABI_FIELD(Row, Record, val);

ABI_SIZE(ExitRow, Departed);
ABI_FIELD(ExitRow, Departed, key);
ABI_FIELD(ExitRow, Departed, until);
ABI_FIELD(ExitRow, Departed, pid);
ABI_FIELD(ExitRow, Departed, position);
ABI_FIELD(ExitRow, Departed, name);

ABI_SIZE(Rates, Traffic);
ABI_FIELD(Rates, Traffic, key);
ABI_FIELD(Rates, Traffic, net);
ABI_FIELD(Rates, Traffic, io);
ABI_FIELD(Rates, Traffic, netRate);
ABI_FIELD(Rates, Traffic, diskRate);
