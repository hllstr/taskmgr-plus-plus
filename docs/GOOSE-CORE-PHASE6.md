# Goose Core · Three-version comparison

This report covers the experimental Windows x64 build of Taskmgr++. The [stable release](https://github.com/hllstr/taskmgr-plus-plus/releases/tag/v1.0.0) is unchanged. [Methods and reproduction](GOOSE-CORE.md#reproduction) · [Measurement log](goose-core-phase6-results.txt) · [Earlier experiment](GOOSE-CORE.md#first-experiment-results)

| Version | Source | Goose lines | C and header lines | Goose share of source bytes | EXE |
| --- | --- | ---: | ---: | ---: | ---: |
| A · v1.0.0 | [4966d33](https://github.com/hllstr/taskmgr-plus-plus/tree/v1.0.0) | 702 | 8,395 | 9.14% | 365.5 KiB |
| B · First Goose Core | [526dc46](https://github.com/hllstr/taskmgr-plus-plus/tree/526dc46add4cc58e2783112be610d23fe72be5e8) | 1,835 | 7,850 | 21.06% | 370 KiB |
| C · Current Goose Core | [67c21ab](https://github.com/hllstr/taskmgr-plus-plus/tree/67c21abe4634db3c5a76573eb1d67936d57363a5) | 2,805 | 7,575 | 31.10% | 449 KiB |

The counts use tracked `.goose`, `.c` and `.h` files under `src/` at each revision, including comments and blank lines. They exclude compiler output and tests. The [test runner](https://github.com/hllstr/taskmgr-plus-plus/tree/fd44556ad9d9eaedd9cdd1e1edd63ec8a9dae447) changed after the application build. No production source changed between these two commits. Source share measures file size. It does not measure execution time or prove memory safety.

## Highlights

- Average idle private working set dropped from 2.559 to **2.198 MiB**. It stayed above the 2 MiB goal. The current executable is 449 KiB.
- The median 250-process replay took **0.432 ms**, down from 0.486 ms. At the 8,192-process cap it took 15.92 ms, compared with 78.82 ms in v1.0.0 and 16.02 ms in the first experiment.
- The offscreen scroll test used **0.703% CPU**, above the 0.5% target. Its mean of per-run p95 frame times fell from 2.68 to 2.58 ms. The build remains experimental.

## Implementation

| Area | Change | Verification |
| --- | --- | --- |
| Grid updates | Compare bounded Goose slices before scanning the first and last changed cells. Move overlapping rows with `move_from`. | Isolated grid benchmark and timed GDI draws |
| State transitions | Use typed outcomes for redraw, task progress and task results. Give metric columns names. | State checks, selection under churn and frozen order |
| Input and tables | Move gesture routing, dialog keys, row activation, range marking, column definitions and secondary rows into Goose. Match the original row identity on button release. | Hidden window tests, process signatures and test screenshots |
| Performance and Statistics | Build eight detail panels from typed snapshots. Count private and shareable pages, order modules and classify Other private pages in Goose after releasing native heap locks. | Panel fingerprints, reader comparisons and page-sum checks |
| Commands and scheduling | Plan frame work, target selection, review choices and trim batches in Goose. Invalidate stale force confirmations when a target state changes even if aggregate counts stay equal. | Disposable children, simulated review, cancellation and recovery |
| Memory and measurement | Load optional Windows adapters on demand. Store common image names inline and commit longer names separately. Start with a smaller growable text arena and reuse zero-percent cells. | Full-capacity name stress, sanitizer builds, paired profiles and stability runs |

The host retains Windows calls, buffer ownership, ETW callbacks, GDI, window dispatch, portions of dialogs and execution of side effects. [System libraries](../src/platform.h) use fixed names with [LOAD_LIBRARY_SEARCH_SYSTEM32](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw). Provider cadence, sensor fallbacks, 13 tabs, the process limit and both Carbon themes remain in place. Reducing the native surface is still work in progress.

## Test conditions

Windows 10 x64 build 19044, Intel Core i5-6300U, four logical processors, stock Carbon settings at 14 px. The toolchain was Goose v2026.4 and LLVM-MinGW 20261215 UCRT x64 with Clang 23.1.8. Power was online when checked. Battery drain was not isolated. There is no battery-life result.

Live and stability tests ran against the archived executables in separate portable directories. The first two one-hour runs began earlier than the third. All three primary live observers ran together, staggered by about two seconds. The machine was shared with the stability tests, development builds and other work. There is one extended live pass per version. Small differences on a busy laptop can change between runs. CPU is process time divided by elapsed time and four logical processors. It is sensitive to the resolution of the Windows CPU clock.

## Live executables

The hidden windows stayed open across the stages in the order shown. Each timed stage lasted five minutes except for two minutes of wheel input and a separate 1,000-tab test. The active stages use zero-delta wheel events to keep adaptive sampling awake. Background and minimized modes are simulated with window messages. The observer sampled memory roughly every half second. A sampled peak can miss short transients. Private working set counts resident private pages, total working set includes shareable pages, and commit can include pages outside RAM.

| Stage | A CPU % | B CPU % | C CPU % | A private MiB | B private MiB | C private MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Idle | 0.0352 | 0.0365 | 0.0482 | 2.559 | 2.495 | 2.198 |
| Active | 0.0065 | 0.0339 | 0.0299 | 2.606 | 2.508 | 2.222 |
| Scroll | 0.0814 | 0.1302 | 0.1107 | 2.698 | 2.518 | 2.252 |
| Performance | 0.0208 | 0.0104 | 0.0195 | 2.783 | 2.521 | 2.359 |
| Statistics | 0.0104 | 0.0247 | 0.0195 | 2.930 | 2.750 | 2.689 |
| Mini | 0.0052 | 0.0052 | 0.0039 | 2.918 | 2.746 | 2.664 |
| Tabs | 1.1967 | 1.2213 | 1.2721 | 3.057 | 2.969 | 2.872 |
| Background | 0.0781 | 0.0430 | 0.0378 | 2.996 | 2.917 | 2.790 |
| Minimized | 0.0156 | 0.0208 | 0.0208 | 2.988 | 2.904 | 2.768 |

| Memory in MiB | A | B | C |
| --- | ---: | ---: | ---: |
| Idle total working set | 11.514 | 11.472 | 10.653 |
| Idle commit | 5.775 | 5.683 | 5.402 |
| Idle sampled private peak | 2.953 | 2.590 | 2.586 |
| Statistics total working set | 13.067 | 12.903 | 12.715 |
| Statistics commit | 7.324 | 6.962 | 7.045 |
| Highest sampled private peak | 3.426 | 3.316 | 3.172 |

Each startup series used 30 sequential launches with ordinary filesystem caching. Time ends at the first successful window round trip. Wheel and tab measurements stop when the synchronous message returns. Later painting, desktop composition and physical display latency are excluded.

| Latency in ms | A p50 | B p50 | C p50 | A p95 | B p95 | C p95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Launch to responsive window | 72.957 | 73.945 | 69.556 | 132.687 | 104.214 | 85.085 |
| Wheel message | 0.202 | 0.282 | 0.255 | 0.632 | 0.654 | 0.592 |
| Tab message | 1.627 | 1.651 | 1.640 | 10.564 | 10.410 | 10.342 |

Average idle private memory fell by **14.1%** from A and **11.9%** from B. All nine stages showed a smaller average private working set for the current build. The 2 MiB idle target was missed. Idle CPU rose from 0.0352% to 0.0482%, just inside the 0.05% goal in this run. The current build used more CPU than v1.0.0 in the scroll and tab stages. Its median wheel time was higher and its p95 was lower. The small latency changes need repeated runs before treating them as durable improvements.

## Stability

Each cycle traversed the 13 tabs, switched Mini Mode twice and sent 40 wheel events. The observer recorded resource counters every five cycles. The observer flags a sample when its GDI count exceeds the first reading by more than two objects or its handle count rises by more than 48 from the first sample. Handle totals also depend on the live process list. The table reports observed ranges. Neither stable counts nor passing the time limit can rule out all leaks.

| Version | Seconds | Samples | GDI | Handles | Private MiB | Commit MiB | Flags |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| A | 3609.8 | 48 | 15 | 416–452 | 2.750–3.289 | 7.03–7.56 | 0 |
| B | 3610.09 | 48 | 15 | 416–452 | 2.676–3.246 | 6.88–7.48 | 0 |
| C | 3612.83 | 48 | 15 | 413–450 | 2.020–2.953 | 6.66–7.19 | 0 |

## Fixed-input replay

[The replay driver](../tests/replay.c) runs the same synthetic snapshots against all three source trees, without OS sampling or rendering. It exercises process families, pinned and collapsed rows, flat sorts, missing metrics, Unicode searches, partial PIDs, Details and returning to Name. The identity case replaces a key on each of 10,000 updates to a 100-process frozen view.

Each number is the median of **six per-pass mean times** per version. The three blocks use ABC CBA, BCA ACB and CAB BAC order. Negative differences indicate less time per update. All six sizes and the churn case produced matching fingerprints on every pass. Model signatures are computed over the ten initial workload variants before timing. Churn signatures include the intermediate views.

| Input | Loops per pass | A ms | B ms | C ms | C vs A | C vs B |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 100 | 10000 | 0.1912 | 0.1789 | 0.1719 | -10.1% | -3.9% |
| 250 | 4000 | 0.4860 | 0.4435 | 0.4319 | -11.1% | -2.6% |
| 300 | 3000 | 0.5913 | 0.5322 | 0.5330 | -9.9% | +0.2% |
| 1,000 | 500 | 2.2863 | 1.8379 | 1.7369 | -24.0% | -5.5% |
| 5,000 | 50 | 30.2911 | 9.9370 | 9.3720 | -69.1% | -5.7% |
| 8,192 | 30 | 78.8161 | 16.0208 | 15.9248 | -79.8% | -0.6% |
| Identity churn | 10000 | 0.2004 | 0.1843 | 0.1731 | -13.6% | -6.1% |

The biggest reduction came from the indexed grouping introduced in B. With 8,192 processes, that first experiment already cut the time from 78.82 ms to 16.02 ms. At 250 and 300 processes the current build was around 10% faster than v1.0.0. The 0.2% difference between the two experimental builds at 300 processes is too small to draw a conclusion. Algorithms, storage layouts and language changed together, so this test cannot separate the effect of each change.

### Grid updates

[The grid driver](../tests/grid_bench.c) isolates the two Goose Core versions using 122 × 30 cells. It intercepts invalidation requests before Windows and checks the changed spans and the final grid fingerprint. Each figure is the median of six per-pass means with 150,000 operations per phase. v1.0.0 did not expose the same grid functions.

| Grid operation | B µs | C µs |
| --- | ---: | ---: |
| Unchanged | 4.211 | 0.979 |
| Four cells on three lines | 4.085 | 1.215 |
| Row reuse | 0.664 | 0.641 |

The largest improvement is in detecting unchanged lines. A microsecond saved here affects one part of the frame. GDI and provider work remain separate costs.

## Offscreen rendering

All three source revisions used [the same timing code](../tests/bench.h) with a 122 × 30 grid in ABC CBA order. Each pass had a warmup, 60 seconds idle and 30 seconds of simulated scrolling. The live inventory at initialization ranged from 133 to 143 processes. Scroll timing includes input, state updates, drawing into a compatible bitmap and the GDI flush. It excludes desktop composition and physical display latency.

| Metric | A | B | C |
| --- | ---: | ---: | ---: |
| Idle CPU % | 0.0460 | 0.0360 | 0.0390 |
| Scrolling CPU % | 0.6185 | 0.5405 | 0.7030 |
| Scroll input and draw p95, ms | 2.6795 | 2.7050 | 2.5805 |
| Input dispatch, µs | 2.84 | 3.90 | 3.52 |
| Update, µs | 838.25 | 842.11 | 798.65 |
| Painting, µs | 585.21 | 569.08 | 568.67 |

Each entry is the arithmetic mean of two runs. The p95 entry averages two per-run percentiles. Dispatch, update and painting figures are means per scroll iteration. The two current-build scroll passes both recorded 0.703% CPU. This is above v1.0.0, above the first Goose Core build and above the 0.5% goal. Faster wall-clock times in individual parts of the frame did not translate into lower measured process CPU. The observations use different clocks and only two render passes per version. They do not identify a cause.

## Correctness and safety

- The version-specific test suites passed 665 assertions for A, 707 for B and 766 for C. Counts differ because coverage grew. A clean build of C also passed all 766 assertions, its standalone smoke test and resource checks for four embedded licenses.
- Six synthetic screens matched pixel for pixel across all three versions. The only changes on the thermal demo were within pixel rows 30–56 of the live header. The graph matched. Raw desktop and process captures are excluded from the report.
- [Panel fixtures](../tests/panels.c) matched all 24 fingerprints across the three revisions, including 122 × 30 and 74 × 17 layouts and unavailable data. They hash row text, types, load and color roles, panel headings and scroll bounds.
- [Name storage](../tests/names.c) was filled with 8,192 process names and 8,192 history names at 31, 32, 33 and 259 UTF-16 code units. Out-of-order removals immediately reused each vacated tail slot. The surviving process and history names were checked independently.
- Clang warning and static analysis checks for the production host reported no diagnostics. AddressSanitizer and UndefinedBehaviorSanitizer instrumented both the generated Goose C and the native host for the name, panel, grid and process fixtures. All four completed without a report. Native code, untested paths and manually committed buffers still require review.
- Three passes through all eight live detail panels, 60 manual refreshes of Other private and a tour of all 13 pages returned normally. A separate Performance capture recorded 76 frames. In all 65 live Statistics samples, the private categories added up to private bytes and private plus shareable bytes matched total RAM.
- Process-control and trimming tests used disposable children. Administrator launch and access denial were simulated. Real UAC approval, privileged tracing, production service changes and destructive actions against user programs were outside these tests.

### Sensor consistency

Two local probes used the current candidate’s sensor code. The [optional diagnostic build](../BUILD.md#sensor-comparison) provides `sensor_compare.exe 24` and `sensor_compare.exe 24 --control`. Each compared 24 pairs of non-simultaneous Windows counter snapshots, alternating reader order. The control queried the legacy path twice in a different time window. Frequency, GPU adapter memory and all 14 requested temperature pairs matched within each probe. All 115 GPU instances per pair matched by name. Neither probe saw unmatched instances.

| Maximum absolute difference | Legacy vs hybrid | Legacy vs legacy |
| --- | ---: | ---: |
| Processor utilization per core | 1.230 pp | 1.578 pp |
| GPU activity | 0.049 pp | 0.118 pp |
| Disk activity | 0.325 pp | 0.523 pp |
| Read rate | 0.0001 MiB/s | 0.0004 MiB/s |
| Write rate | 0.9827 MiB/s | 0.0027 MiB/s |

Activity differences are in percentage points. The largest write-rate difference occurred at sample 21. It reversed at sample 22. Across all 24 samples, the average rates were 2.7508 and 2.7546 MiB/s. This comparison cannot distinguish timing skew from a reader difference. Fixed input separately checks byte rates, utilization, clock units, thermal conversion, counter resets and missing values. ACPI remains a firmware estimate. No physical sensor was calibrated.

### Executable fingerprints

| File | SHA-256 |
| --- | --- |
| A | `8759095A1A6A7C49A1AE9F7F5F2947652EC7436CC8A418DD1B6118B72A02CAF0` |
| B | `0F8BEE4B3BAB8BB08A9FFD4F15AB620CA1CC12B4290CFCABE1B742BF2B4B2A50` |
| C | `D24E4F14BA7FD171961F992AFA5F3C16D5E8882C8BA57CC9F62AE706114384AD` |

Rebuilding with the same sources can change the PE timestamp. The live measurements identify the exact files above.
