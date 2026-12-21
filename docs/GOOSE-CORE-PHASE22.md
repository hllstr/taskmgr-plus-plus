# Goose Core · Phase 22

[Design](GOOSE-CORE.md) · [Phase 14](GOOSE-CORE-PHASE14.md) · [Measurements](goose-core-phase22-results.txt) · [Stable release](https://github.com/hllstr/taskmgr-plus-plus/releases/tag/v1.0.0)

On the test ThinkPad, **Phase 22 averaged 1.9736 MiB of idle private working set** over five minutes. That was 23.5% below v1.0.0 and 5.8 KiB above Phase 14. The peak was 2.3750 MiB. The average met the 2 MiB target in this window. The clearest memory improvement over Phase 14 was a **1,044 KiB drop in private commit** after visiting all tabs in the instrumented probe.

The rewrite preserved the tested outputs. It also has costs. Idle CPU reached 0.1393%, above the 0.05% goal. Offscreen scroll CPU rose to 0.879% on average, inside the relaxed 1% goal. This remains an experimental build.

## Builds

| Version | Goose bytes | C and header bytes | Goose share | EXE |
| --- | ---: | ---: | ---: | ---: |
| [v1.0.0](https://github.com/hllstr/taskmgr-plus-plus/tree/v1.0.0) | 30,181 | 299,966 | 9.14% | 365.5 KiB |
| [Phase 14](https://github.com/hllstr/taskmgr-plus-plus/tree/a16d84412d0635a58debcfe91a0280140b673cf9) | 195,959 | 247,457 | 44.19% | 585 KiB |
| [Phase 22 candidate](https://github.com/hllstr/taskmgr-plus-plus/tree/02668e31f831b5ee17cadc892d430cd5fe8ed00b) | 237,386 | 237,111 | 50.03% | 714.5 KiB |

Git blob sizes cover tracked `.goose`, `.c` and `.h` under `src/`, including comments. The candidate contains 5,192 Goose lines and 6,414 native lines. Some of the change comes from moving test-only row helpers to [fixtures.h](../tests/fixtures.h). The 275-byte lead is small. Source size cannot measure ownership of execution time or prove memory safety. The EXE hashes are in the [log](goose-core-phase22-results.txt).

## What moved

| Phase | Responsibilities |
| --- | --- |
| 15 | [Composition](../src/composition.goose) draws tables, hardware views, reports and popups into a bounded borrowed grid. |
| 16 | [Text storage](../src/text.goose) and [row construction](../src/tables.goose) select UTF-16 offsets, growth and formatting. The native host owns the virtual address reservation. |
| 17 | [Sensor decisions](../src/sensors.goose) cover provider transitions, fresh baselines, aggregates and device refresh. Native code fetches samples before a view consumes them. |
| 18 | [Session transitions](../src/session.goose) unify keyboard and pointer input. Goose maps configuration fields and the host calls Windows profile APIs. |
| 19 | [Action planning](../src/actions.goose) covers target selection, memory reduction, review and restart polling deadlines. The message loop polls a pending restart. Individual Service Control Manager calls remain synchronous. |
| 20 | Goose decides [adapter continuity](../src/inventory.goose) and [page attribution](../src/statistics.goose). Windows collects working set and heap information in bounded batches. |
| 21 | [Rasterization](../src/raster.goose) combines text runs and places graph symbols. The grid receives chart cells directly. Large tables release surplus pages, GPU resets skip unused slots, and Goose resolves theme overrides, secondary rows and transient status. |
| 22 | [Benchmark runner](../scripts/benchmark.ps1) accepts a verified Phase 14 EXE or rebuilds its reference. A [fixed sensor replay](../tests/sensor_replay.c) checks each revision independently. |

The [Goose reference](https://github.com/aardappel/goose/blob/master/docs/reference.md) and the installed v2026.4 manual guided the borrow, slice and export boundaries. Calls to exported functions stay on the initialization thread. The [Clang call graph check](../scripts/check-boundary.ps1) found **zero** reachable import-to-export pairs across 56 imports and 216 exports. The Phase 14 audit found 42 such pairs from 20 imports. The check covers direct calls in the production host. Indirect callbacks, OS reentry, pointer validity and lifetime management still require review.

C still owns the Windows message loop, handles, GDI calls, native storage, ETW callbacks, provider decoding, some collection loops, action execution and dialog orchestration. A fully WinAPI-only host remains a direction for further work.

## Live measurements

Windows 10 x64 build 19044, ThinkPad X270, Core i5-6300U, four logical processors, stock Carbon configuration and adaptive refresh. Three hidden copies ran concurrently with separate settings directories. The first run started v1.0.0, Phase 14 and Phase 22 two seconds apart. A fresh five-minute idle run reversed that order. The observers measured private resident pages every 500 ms. Total working set includes shared pages. Private commit counts committed private memory, including pages outside the working set.

### Five-minute idle window

| Version | Mean private MiB | Peak private MiB | Total working set MiB | Private commit MiB | CPU |
| --- | ---: | ---: | ---: | ---: | ---: |
| v1.0.0 | 2.5786 | 2.9688 | 11.4094 | 5.8537 | 0.0781% |
| Phase 14 | 1.9679 | 2.3555 | 9.7825 | 5.1881 | 0.1341% |
| Phase 22 | 1.9736 | 2.3750 | 9.8483 | 5.1999 | 0.1393% |

This window is the main idle comparison. The short idle stage below was measured separately. Background load, process count and timer granularity affect results. The 2 MiB goal refers only to the mean private working set while idle.

### Short live comparison

Each stage ran for 20 seconds except the 1,000 tab switches. All memory columns are average private working set in MiB. CPU is process time divided by elapsed time and logical processor count. A zero in a short window means the observer recorded no change in process CPU time at the available resolution. Background and minimized states use window messages.

| Stage | v1.0.0 MiB | Phase 14 MiB | Phase 22 MiB | v1.0.0 CPU | Phase 14 CPU | Phase 22 CPU |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Idle | 2.5729 | 1.9780 | 1.9992 | 0.0195% | 0.0000% | 0.0000% |
| Active | 2.6200 | 1.9952 | 2.0129 | 0.0390% | 0.0390% | 0.0780% |
| Wheel input | 2.8310 | 2.0092 | 2.0003 | 0.1365% | 0.3318% | 0.1365% |
| Performance | 2.5662 | 2.1686 | 2.1744 | 0.2535% | 0.5265% | 0.4485% |
| Statistics | 2.7922 | 2.3332 | 2.3472 | 0.5845% | 0.2728% | 0.0779% |
| Mini | 2.7596 | 2.3208 | 2.3003 | 0.1364% | 0.1756% | 0.2342% |
| 1,000 tab switches | 2.9535 | 2.4155 | 2.4045 | 1.3648% | 1.0914% | 1.1672% |
| Background | 2.9174 | 2.3518 | 2.3476 | 0.0195% | 0.0000% | 0.0195% |
| Minimized | 2.8191 | 2.3438 | 2.3320 | 0.0000% | 0.0000% | 0.0390% |

Phase 22 used less private working set than v1.0.0 in all nine stages. Against Phase 14 the differences were small and went in both directions. The largest absolute difference was 0.0212 MiB. Average commit during tab switching fell from 6.6689 MiB in Phase 14 to 5.6825 MiB. The 95th percentile response time was 5.1502 ms in Phase 22 and 5.0516 ms in Phase 14.

Thirty sequential starts per version gave median startup times of 40.84 ms for v1.0.0, 36.96 ms for Phase 14 and 37.46 ms for Phase 22. The programs shared a machine with normal desktop activity. The earliest offscreen run overlapped a short QA pass on the reference build. The replay and provider checks also had background activity. Treat small differences as observations on this machine.

## Allocation and stack checks

The isolated [memory probe](../tests/memory_bench.h) measured the warm process list, visited all 13 tabs, then sampled the process list again. Each column is one instrumented run. The process counts were 133, 131 and 131 respectively.

| Measurement, KiB | v1.0.0 | Phase 14 | Phase 22 |
| --- | ---: | ---: | ---: |
| Initial private working set | 2,612 | 2,080 | 2,124 |
| Return private working set | 2,788 | 2,404 | 2,408 |
| Initial private commit | 5,940 | 5,404 | 5,440 |
| Return private commit | 7,372 | 6,732 | 5,688 |
| Initial Goose data stack commit | 1,024 | 1,024 | 1,028 |
| Return Goose data stack commit | 2,048 | 2,048 | 1,028 |

All builds recorded zero direct calls to the instrumented `malloc`, `calloc` and `realloc` functions during 100 view refreshes and 20 sampling plus view refreshes. The instrumentation excludes Windows and library internals, virtual memory operations and storage already allocated. The runtime data stack is part of private commit. The [probe](../tests/probe_stack.c) depends on Goose v2026.4 internals and stays out of the portable build.

An intermediate probe exposed an extra stack commitment on opening Statistics. At 131 processes, the committed Goose data stack grew from 1,028 to 2,052 KiB during paint. After replacing chart scratch arrays with direct cell writes it stayed at 1,028 KiB throughout the same tour. On return, process commit changed from 6,676 to 5,628 KiB, while the private working set changed from 2,368 to 2,372 KiB. The intermediate result motivated the change. The three-way probe above independently confirms that Phase 14 also committed a second block, with little impact on resident memory.

## Fixed-input replay

Four runs per build in rotated forward and reverse order. Each figure is the median of the four reported means. The 8,192-row scenario reaches the application's process limit. The churn value covers a separate identity workload.

| Rows or scenario | v1.0.0 ms | Phase 14 ms | Phase 22 ms |
| --- | ---: | ---: | ---: |
| 100 | 0.2558 | 0.1034 | 0.0950 |
| 250 | 0.6944 | 0.2455 | 0.2382 |
| 300 | 0.6556 | 0.2900 | 0.2924 |
| 1,000 | 2.6195 | 1.0268 | 0.9580 |
| 5,000 | 32.6910 | 6.2135 | 5.1999 |
| 8,192 | 99.8910 | 12.6936 | 8.7853 |
| 10,000 identity changes | 0.2525 | 0.0812 | 0.0667 |

All seven output signatures matched across versions. At 250 rows the candidate took about 66% less time than v1.0.0 and 3% less than Phase 14. The 300-row result slightly favored Phase 14. Individual timings varied considerably on the shared machine. The implementations also differ in algorithm and data layout, so the table cannot isolate the effect of the language.

## Rendering and navigation

The GDI driver rendered to an offscreen bitmap with a 122 × 30 grid. Each build ran twice, in forward and reverse order, with 60 seconds of idle time followed by 30 seconds of wheel input. These trials include the paint path. The hidden-window live observer above uses a different workload.

| Offscreen metric | v1.0.0 | Phase 14 | Phase 22 |
| --- | ---: | ---: | ---: |
| Mean idle CPU | 0.036% | 0.049% | 0.040% |
| Scroll CPU, first pass | 0.716% | 0.755% | 0.938% |
| Scroll CPU, reverse pass | 0.807% | 0.716% | 0.819% |
| Mean scroll CPU | 0.762% | 0.736% | 0.879% |

Phase 22 stayed below the relaxed 1% scroll target in both runs, with higher CPU use than either reference. Offscreen figures do not measure desktop composition. The separate grid microbenchmark matched Phase 14's signature across four runs per version. Median clean, changed and reuse times were 1.179, 1.452 and 0.792 µs in Phase 22 versus 1.351, 1.718 and 0.778 µs in Phase 14.

All 24 Performance panel signatures matched across builds. Six demo bitmaps were byte-identical between Phase 14 and Phase 22. The seventh, the thermal demo, differed only at live header cells in columns 31, 62 and 82–90 (zero-based). Its chart and thermal colors were identical. Private desktop and device captures are excluded from source control.

A separate stability run completed 40 cycles per EXE. Each cycle visited all 13 pages, toggled Mini twice and sent 40 wheel messages. All three closed normally with zero resource flags. Phase 22 finished with 15 GDI objects, 306 handles, 5.59 MiB private commit and 2.406 MiB private working set. This was a 37-second stress test. It cannot rule out slow leaks.

## Sensor checks

The synthetic test ran the real publisher in each build on nine pairs of frames. An independent oracle checked ten fields per pair within 1e-8. The cases cover normal and reordered input, counter reset, stale time, clock change, missing baseline, thermal sampling disabled, invalid temperature and GPU saturation. All **90 values per build** passed and all three digests matched. These checks cover CPU cores and frequency, GPU engine totals and memory, disk activity and throughput, and the selected ACPI temperature.

The [live comparison](../tests/sensor_compare.c) collected 30 pairs in alternating order, followed by 30 control pairs with the original reader on both sides. Both readers use the candidate's publisher. All four logical processors were present and both comparisons had zero unmatched instances. Times and activity can change between reads.

| Mean absolute difference | Registry vs Perflib | Registry vs registry |
| --- | ---: | ---: |
| Sampling time, ms | 0.813 | 1.029 |
| CPU core activity, percentage points | 0.044 | 0.059 |
| GPU activity, percentage points | 0.039 | 0.030 |
| Disk activity, percentage points | 0.378 | 0.149 |
| Disk read, MiB/s | 0.0095 | 0.0030 |
| Disk write, MiB/s | 0.0447 | 0.0245 |

The two different readers agreed on 30/30 CPU frequency and GPU memory values and 18/18 requested temperature readings. One of the 18 control temperatures differed by 1 °C. The largest cross-provider disk activity difference was 2.849 percentage points. The ACPI value remains a firmware estimate on this laptop. This experiment cannot calibrate physical temperature, validate every driver or establish identical readings on different hardware.

## QA and reproduction

Release smoke, long names, four embedded licenses and **906 assertions** passed. AddressSanitizer and UndefinedBehaviorSanitizer reported no failures for names, panels, sensor replay, grid and process replay. QA exercised disposable process targets and simulated administrator review. No real service restart, administrator consent, system-wide trim or termination of unrelated processes was performed.

Start from the [build instructions](../BUILD.md) with Goose v2026.4, LLVM-MinGW 20261215 UCRT x64, a checkout with history and the v1.0.0 tag. Set the two EXE variables to local copies with the fingerprints in the log. To rebuild the Phase 14 reference, replace `-Phase14Exe $phase14` with `-IncludePhase14`. A re-link may change the binary fingerprint.

```powershell
.\build.ps1 -Tests -HeapProfile
.\scripts\verify.ps1 -Full
.\scripts\check-boundary.ps1
.\scripts\check-memory.ps1
.\build\sensor_compare.exe 30
.\build\sensor_compare.exe 30 --control
.\scripts\benchmark.ps1 -BaselineExe $stable -Phase14Exe $phase14 -Suite replay,render,memory -ReplayRounds 2
.\scripts\benchmark.ps1 -BaselineExe $stable -Phase14Exe $phase14 -Suite live,stability -Seconds 20 -Concurrent
.\scripts\benchmark.ps1 -BaselineExe $stable -Phase14Exe $phase14 -Suite idle -Seconds 300 -Concurrent
```

The sensor replay was compiled and run separately against the same reference objects and sanitized core during this comparison. The updated scripts include it automatically. The [earlier report](GOOSE-CORE-PHASE14.md) used longer live stages. Compare builds within a run because system activity changes between experiments.
