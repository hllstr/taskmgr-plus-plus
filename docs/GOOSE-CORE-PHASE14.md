# Goose Core · Phase 14

[Reproduce the comparison](GOOSE-CORE.md#reproduction) · [Measurement log](goose-core-phase14-results.txt) · [Previous report](GOOSE-CORE-PHASE6.md) · [Stable release](https://github.com/hllstr/taskmgr-plus-plus/releases/tag/v1.0.0)

## Findings

- The private working set of the latest build averaged **1.9200 MiB** during the first five-minute idle window and **1.7784 MiB** with launch order reversed. The two-run mean was **1.8492 MiB**. The highest sampled idle value was **2.3359 MiB**. The 2 MiB goal applies to the mean.
- In the primary run, D had the lowest average private working set in all nine scenarios. Its total idle working set was 9.8341 MiB and its private commit was 5.0729 MiB. These measurements describe different kinds of memory usage.
- The 250-process fixture took **0.2043 ms** per update at the median, down from 0.3914 ms in Phase 6 and 0.4375 ms in v1.0.0. At 8,192 processes the medians were 8.05, 14.23 and 77.38 ms respectively.
- CPU results were mixed. Offscreen scrolling averaged **0.703%** CPU, within the revised 1% goal. Idle CPU of **0.0820%** and **0.0677%** missed the 0.05% goal in both live trials. The build remains experimental.

## Builds

| ID | Source | Goose lines | C and header lines | Goose source bytes | C and header bytes | Goose share | EXE |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| A | [v1.0.0](https://github.com/hllstr/taskmgr-plus-plus/tree/v1.0.0) | 702 | 8,395 | 30,181 | 299,966 | 9.14% | 365.5 KiB |
| B | [First Goose Core](https://github.com/hllstr/taskmgr-plus-plus/tree/526dc46add4cc58e2783112be610d23fe72be5e8) | 1,835 | 7,850 | 75,528 | 283,131 | 21.06% | 370 KiB |
| C | [Phase 6](https://github.com/hllstr/taskmgr-plus-plus/tree/7801743354d9321f4462d927e17333f44c900acd) | 2,805 | 7,575 | 123,083 | 272,668 | 31.10% | 449 KiB |
| D | [Phase 14 candidate](https://github.com/hllstr/taskmgr-plus-plus/tree/64026b686b71f87c0e4a9487ecaaebd3a118aa4e) | 4,372 | 6,773 | 195,959 | 247,457 | 44.19% | 585 KiB |

The source counts cover tracked `.goose`, `.c` and `.h` files in `src/`, including comments and blank lines. The share uses Git blob sizes. Tests, generated C, resources and documentation are excluded. The [benchmark runner revision](https://github.com/hllstr/taskmgr-plus-plus/tree/72fb3decc2182ffe6179789e13fd274b952619aa) added instrumentation after D was built. Its production sources are identical to D. The Phase 6 source tree at `7801743` contains the same production sources as `67c21ab`. Each live EXE is identified by its SHA-256 below.

## What changed

| Phase | Responsibility |
| --- | --- |
| 7 · Session | Goose decides how page, sort, freeze, click and dialog events affect the session. Windows performs side effects after the decision. |
| 8 · Storage | Each of the 4,800 graph readings now occupies one signed byte. The missing value and the full 0–100 range are preserved. The model reuses sort storage and keeps a prior GPU reading in each live record. Battery discovery uses the [Configuration Manager device list](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_device_interface_listw) with a [size retry](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_device_interface_list_sizew) and a SetupAPI fallback. |
| 9 · Drawing | Goose composes palette roles, status colors, grid cells, dashboard, footer, menus, dialogs and wrapping. Native GDI draws the dirty regions. |
| 10 · Reports | Goose builds System info, Settings, Statistics, About, memory inspectors and the clipboard report. A short destination rejects the report instead of silently truncating it. |
| 11 · Operations | Goose plans commands, validates numeric review lists, checks state transitions and selects available actions. Windows rechecks process identity, protection and permissions at the point of use. |
| 12 · Sensors | Goose parses CPU, disk and GPU instances, tracks thermal identity and extrema, filters battery samples and handles fallback between Windows counter providers. A change of provider starts a fresh baseline. |
| 13 · Native boundary | Goose owns ordinary number formatting, text editing, process labels, grouping actions and page text capacity. The adapter retains a decimal fallback for ties, signs, non-ASCII units and exceptional inputs. Unused text pages can be decommitted when changing views. |
| 14 · Verification | The same fixture drivers compare all four source revisions. Separate observers measure the archived executables. |

The app is still a mixed implementation. C retains the message loop, Windows queries, provider decoders, ETW callbacks, GDI calls, resource lifetimes and parts of the dialog, field and operation logic. Goose exports run on the UI thread under the [Goose host interface](https://github.com/aardappel/goose/blob/master/docs/reference.md). Native lengths, alignment, ownership and handle validity remain part of the safety boundary. The source share is a measure of file size. It cannot establish the fraction of time spent in Goose or the safety of every execution path.

## Test environment

Windows 10 x64 build 19044 on a ThinkPad X270 with an Intel Core i5-6300U and four logical processors. The stock Carbon configuration uses a 14 px font and adaptive refresh. The toolchain uses Goose v2026.4 and LLVM-MinGW 20261215 UCRT x64 with Clang 23.1.8. All copies have separate settings directories.

The four primary observers started two seconds apart. They share the process list and background load. D's stability run overlapped the live pass, as did the end of a separate soak of the earlier candidate. The first candidate was tested across a power change. The primary comparison below uses a fresh run of all four versions after the GPU storage change, with AC power at the start. Other work included builds, QA and offscreen tests. This is a shared-machine comparison. It provides no battery-life measurement.

## Live executables

The same hidden child window ran all nine stages for each version. Durations were five minutes per stage except for two minutes of wheel input and 1,000 tab changes. Zero-delta wheel messages kept active modes awake. Background and minimized states were simulated with window messages. CPU is process CPU time divided by elapsed time and the four logical processors, expressed as a percentage. Timing resolution, process churn and power management affect these small numbers.

### Private working set and CPU

The observer used QueryWorkingSet roughly every half second. Values below are averages in MiB and percentages of machine capacity. A sample can miss a brief peak.

| Stage | A MiB | B MiB | C MiB | D MiB | A CPU % | B CPU % | C CPU % | D CPU % |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Idle | 2.5776 | 2.4955 | 2.1868 | 1.9200 | 0.0534 | 0.1146 | 0.0924 | 0.0820 |
| Active | 2.6057 | 2.5137 | 2.1950 | 1.9171 | 0.0260 | 0.0312 | 0.0325 | 0.0221 |
| Scroll | 2.3819 | 2.2603 | 1.9725 | 1.7121 | 0.1660 | 0.1335 | 0.1172 | 0.1465 |
| Performance | 1.9063 | 1.8068 | 1.7083 | 1.4710 | 0.0195 | 0.0273 | 0.0221 | 0.0378 |
| Statistics | 2.1781 | 2.0478 | 2.0663 | 1.8581 | 0.0352 | 0.0130 | 0.0156 | 0.0169 |
| Mini | 2.1407 | 2.0367 | 2.0448 | 1.8097 | 0.0117 | 0.0469 | 0.0312 | 0.0143 |
| 1,000 tabs | 2.2480 | 2.2036 | 2.0837 | 1.9470 | 1.6281 | 1.8994 | 1.7047 | 1.6325 |
| Background | 2.1940 | 2.1717 | 2.0142 | 1.8572 | 0.0638 | 0.0690 | 0.0872 | 0.0638 |
| Minimized | 2.1903 | 2.1584 | 2.0054 | 1.8628 | 0.0052 | 0.0104 | 0.0156 | 0.0078 |

D had the lowest average private working set in all nine stages. Its idle average was 25.5% below A and 12.2% below C. During active use the average CPU reading was 0.0221%, compared with 0.0325% for C. Idle CPU exceeded the 0.05% goal in this pass. The scroll stage used less CPU than A and more than C. The separate GDI results below include paint work.

### Repeatability

D's two-run mean was 24.3% below A and 11.8% below C. The idle-only repeat started fresh copies in D, C, B, A order on AC power. Both runs used the same 5.3-second startup delay and 1.2-second settling interval before the five-minute window. The figures are separate runs, so the initial data remain visible.

| Idle metric | A | B | C | D |
| --- | ---: | ---: | ---: | ---: |
| First mean private MiB | 2.5776 | 2.4955 | 2.1868 | 1.9200 |
| Repeat mean private MiB | 2.3100 | 2.2424 | 2.0047 | 1.7784 |
| First sampled peak MiB | 3.0234 | 2.5898 | 2.5625 | 1.9688 |
| Repeat sampled peak MiB | 2.9297 | 2.8789 | 2.5625 | 2.3359 |
| First CPU % | 0.0534 | 0.1146 | 0.0924 | 0.0820 |
| Repeat CPU % | 0.0703 | 0.0729 | 0.0677 | 0.0677 |

### Total working set and process commit

The total working set includes private and shareable resident pages. Private commit includes storage that can be paged out. All entries are averages in MiB. The log includes sampled peaks, handles and GDI counts.

| Stage | A total | B total | C total | D total | A commit | B commit | C commit | D commit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Idle | 11.480 | 11.422 | 10.618 | 9.834 | 5.833 | 5.668 | 5.404 | 5.073 |
| Active | 11.547 | 11.474 | 10.660 | 9.857 | 5.835 | 5.674 | 5.393 | 5.068 |
| Scroll | 11.524 | 11.434 | 10.643 | 9.834 | 5.893 | 5.720 | 5.398 | 5.050 |
| Performance | 11.399 | 11.328 | 10.700 | 9.847 | 5.978 | 5.829 | 5.495 | 5.018 |
| Statistics | 12.763 | 12.653 | 12.551 | 11.764 | 7.341 | 7.111 | 7.017 | 6.651 |
| Mini | 12.782 | 12.702 | 12.593 | 11.782 | 7.276 | 7.121 | 7.029 | 6.602 |
| 1,000 tabs | 12.975 | 12.950 | 12.745 | 12.030 | 7.322 | 7.322 | 7.103 | 6.868 |
| Background | 12.921 | 12.918 | 12.676 | 11.934 | 7.350 | 7.410 | 7.087 | 6.801 |
| Minimized | 12.915 | 12.905 | 12.665 | 11.945 | 7.328 | 7.387 | 7.046 | 6.814 |

### Startup and interaction

Each startup sample measured process creation to a responding window, with 30 sequential launches per build. Wheel and tab times measure synchronous message round trips. They exclude work performed after the message returns, desktop composition and display latency. With only 30 launches, the startup p99 is the slowest observed launch. D had the lowest median startup time and the slowest individual startup.

| Time in milliseconds | A | B | C | D |
| --- | ---: | ---: | ---: | ---: |
| Startup p50 | 75.76 | 71.28 | 72.24 | 65.87 |
| Startup p95 | 91.28 | 88.21 | 91.49 | 86.10 |
| Startup p99 | 93.31 | 89.75 | 95.70 | 124.89 |
| Wheel p50 | 0.2926 | 0.2968 | 0.3254 | 0.3093 |
| Wheel p95 | 0.9284 | 0.9459 | 0.9398 | 0.9370 |
| Tab p50 | 2.0256 | 2.0326 | 1.9552 | 1.6451 |
| Tab p95 | 18.7477 | 14.8288 | 14.9284 | 9.9602 |

## Stability and handle investigation

Each version ran in a separate portable directory for one hour. A, B and C ran together earlier. D ran later during the final comparison. Every cycle visits all 13 pages, toggles Mini Mode twice and sends 40 wheel events. The observer samples every five cycles. It flags GDI growth above two objects or handle growth above 48 relative to its first sample. The process list can also change how many handles the program needs.

| Build | Seconds | Last sampled cycle | GDI range | Handle range | Private MiB range | Flags |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| A | 3602.70 | 240 | 15–15 | 416–435 | 2.227–3.332 | 0 |
| B | 3602.38 | 240 | 15–15 | 416–435 | 2.078–3.172 | 0 |
| C | 3602.64 | 240 | 15–15 | 416–435 | 1.949–2.977 | 0 |
| D | 3610.33 | 240 | 15–15 | 395–424 | 1.789–2.426 | 0 |

A separate cold tour on the earlier f67cba0 build triggered the handle threshold. The count moved from 366 to 417, with the largest step on first visiting Startup. A repeat with that same EXE ended its first tour at 430 handles and its sixth at 421. Its separate hour-long run also reported zero flags.

The final comparison kept the original thresholds. It repeated the cold tour and then measured five more tours relative to the first return to Processes. C went from 391 to 435 handles on the first tour, ranged from 434 to 440 on subsequent visits and finished at 435. D went from 375 to 419, ranged from 418 to 424 and finished at 419. Both runs reported zero cold and warm flags. There was no sustained growth across the repeated tours. The original flag remains in the log. These observations cannot prove that every path is leak-free.

## Fixed-input replay

Each result below is the median of eight per-run means in milliseconds. The runner rotates the initial version through four forward and reverse blocks. The [driver](../tests/replay.c) exercises ten variants, including sort direction, an unavailable value, Unicode search, a partial PID and a return to Name grouping. The row fingerprints cover initial variants before timing, with intermediate views included in the churn signature. All seven signatures matched on all 32 runs. All four revisions also agreed on 24 detail panel fingerprints.

| Processes | A ms | B ms | C ms | D ms | D vs A | D vs C |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 100 | 0.1706 | 0.1596 | 0.1555 | 0.0792 | -53.6% | -49.1% |
| 250 | 0.4375 | 0.4033 | 0.3914 | 0.2043 | -53.3% | -47.8% |
| 300 | 0.5347 | 0.4819 | 0.4711 | 0.2439 | -54.4% | -48.2% |
| 1,000 | 2.0519 | 1.6553 | 1.5987 | 0.8506 | -58.5% | -46.8% |
| 5,000 | 29.9205 | 9.0095 | 8.3633 | 4.5706 | -84.7% | -45.3% |
| 8,192 | 77.3783 | 14.9764 | 14.2305 | 8.0511 | -89.6% | -43.4% |
| Churn | 0.1822 | 0.1635 | 0.1610 | 0.0566 | -68.9% | -64.8% |

The application and data structures changed together. These timings measure the cost of each implementation on the fixtures. They cannot isolate language overhead or predict the same gains for live Windows queries.

The isolated [grid test](../tests/grid_bench.c) covers B, C and D. A lacks the required entry points. All 24 passes agreed on the final grid and invalidation checks. Values are median microseconds per operation over eight passes of 150,000 operations on a 122 × 30 grid.

| Operation | B µs | C µs | D µs |
| --- | ---: | ---: | ---: |
| Clean grid | 4.2799 | 0.8888 | 0.9106 |
| Changed grid | 4.1040 | 1.1138 | 1.0978 |
| Reuse rows | 0.6671 | 0.6051 | 0.5955 |

## Memory breakdown

A separate [instrumented run](../tests/memory_bench.h) used 154 processes and 156 rows in each build. The initial snapshot follows roughly six seconds of startup and sampling. The second snapshot follows a tour of the other 12 pages and a return to Processes. Values are KiB of private resident memory from the instrumented EXEs unless labeled as commit. Their measurements are separate from the five-minute external averages.

| Initial snapshot | A | B | C | D |
| --- | ---: | ---: | ---: | ---: |
| Process records | 116 | 116 | 52 | 52 |
| Rows and text | 152 | 152 | 56 | 36 |
| App history | 40 | 40 | 12 | 12 |
| Display grids | 20 | 20 | 24 | 20 |
| Sensor buffers | 72 | 68 | 72 | 72 |
| App image | 224 | 224 | 228 | 188 |
| DLLs and images | 892 | 892 | 800 | 708 |
| UI thread stack | 76 | 76 | 76 | 24 |
| Other private | 992 | 1008 | 948 | 916 |
| **Initial total** | 2584 | 2596 | 2268 | 2028 |
| **Return total** | 2768 | 2768 | 2580 | 2384 |
| Initial private commit | 5908 | 5864 | 5380 | 5288 |
| Return private commit | 7140 | 7052 | 6900 | 6620 |
| Initial Goose stack commit | 1024 | 1024 | 1024 | 1024 |
| Return Goose stack commit | 2048 | 2048 | 2048 | 2048 |

D used 240 KiB less private RAM than C in the initial snapshot and 196 KiB less on return. The initial differences include 92 KiB in private DLL pages, 52 KiB on the native thread stack, 40 KiB in the app image and 20 KiB in rows and text. Stack commitment is included in process commitment. These deltas describe observed page ownership. They cannot attribute every byte to an individual code change.

After the tour, the UTF-16 text buffer capacity was 128, 128, 64, 16 KiB for A through D respectively. This is capacity, including unused space. The probe counted zero direct `malloc`, `calloc` and `realloc` calls during the 100 warm view updates and the 20 combined sampling and view updates in every version. It excludes library internals, virtual memory operations and reuse of existing data stacks. It cannot establish that the application never allocates.

### Why the GPU buffer changed

The first Phase 14 candidate, [f67cba0](https://github.com/hllstr/taskmgr-plus-plus/tree/f67cba0f5e82d12f681599eaf0f1be7d91fe125c), kept previous GPU readings in a separate growable Goose array. The first live comparison showed lower private residency alongside higher private commit. A second test queried the committed pages in the runtime's registered data stacks with a [test-only probe](../tests/probe_stack.c). The initial readings were 1,024 KiB in each older version and 2,048 KiB in that candidate.

A simultaneous test of the old and new storage strategies used 158 processes per instance. Moving one full-precision value into each process record reduced the data stack commitment from **2,048 to 1,024 KiB**, the process commitment from 6,400 to 5,368 KiB and the private working set from 2,056 to 2,044 KiB. The record grows by eight bytes. At 8,192 entries the additional fields occupy 64 KiB. The change preserves the GPU sample and the existing 20-point highlight threshold.

The stack probe is specific to the pinned Goose runtime. It counts committed pages in the runtime's own data stacks, which are distinct from the native UI thread stack. A 1 MiB reduction in commitment does not imply that an additional 1 MiB was resident in RAM. All primary figures use the rebuilt candidate.

## Offscreen GDI rendering

All four revisions ran the [same timing driver](../tests/bench.h) at 122 × 30 cells. The order was A B C D D C B A. The process inventory at initialization ranged from 148 to 154. Each run warmed up, spent 60 seconds idle and scrolled for 30 seconds. Scroll timings include input, update, offscreen drawing and a GDI flush. They exclude desktop composition and physical display latency. The scroll bitmap adds memory, so the live observations above are the primary RAM measurements.

| Metric | A | B | C | D |
| --- | ---: | ---: | ---: | ---: |
| Idle CPU % | 0.0325 | 0.0590 | 0.0360 | 0.0230 |
| Scroll CPU % | 0.6050 | 0.7875 | 0.6575 | 0.7030 |
| Scroll p95 ms | 3.1260 | 3.1330 | 3.1015 | 3.0280 |
| Input µs | 2.945 | 4.345 | 4.500 | 5.295 |
| Update µs | 998.490 | 1046.130 | 1036.865 | 1024.565 |
| Paint µs | 623.010 | 598.540 | 619.650 | 603.165 |

Values are arithmetic means of two per-run statistics. The p95 row averages two percentiles. D used **0.742%** and **0.664%** CPU in the two scroll passes. Its mean of 0.703% fits the revised 1% target and exceeds A and C. Its mean p95 was slightly lower. With two passes per version and different background activity, the small differences do not establish a durable advantage.

## Correctness and instrumentation

- The full verification run passed **854 assertions**, the release smoke test, the 8,192-name stress test, all four embedded license checks and the Windows author credit check. Windows reported two battery packs through each enumeration path with matching aggregate full-charge and design capacities.
- The decimal formatter matched the native reference on all 21,504 comparisons, including half-way cases and the adjacent representable values. The 64 MiB reserved page text range starts with 8 KiB committed. Tests grew it, checked preserved offsets and decommitted surplus capacity.
- The final QA build matched six synthetic screenshots from Phase 7 pixel for pixel. All differences in the Thermal demo were confined to rows 30–54 of the live header. Screenshots of running programs stay out of the repository and package.
- `goose check`, Clang warnings as errors for production and QA, and Clang static analysis of the native host completed without diagnostics. AddressSanitizer and UndefinedBehaviorSanitizer covered the generated code and Windows adapter in the name, panel, grid and process fixtures. These four runs reported no violations.
- Three tours of all eight Performance detail panels and 60 manual refreshes of Other private completed successfully. The separate Performance check recorded 76 frames. In all 65 Statistics samples, the categories added to private bytes and private plus shareable bytes equaled total resident memory.
- Process control and working set tests targeted disposable test children. Administrator approval and denial were simulated. Actual UAC elevation, privileged tracing, service changes and actions on user applications were outside these tests.

### Sensor consistency

Each run queried 24 pairs of Windows counter snapshots in alternating order. The control queried the older reader twice in a separate time window. All 14 requested temperature pairs and all frequency pairs agreed within each run. Each pair matched 135 GPU instance names with no unmatched instances. The hybrid comparison showed a maximum difference of 0.078125 MiB in shared GPU memory. The control showed none. All dedicated GPU memory pairs agreed.

| Maximum absolute difference | Legacy vs hybrid | Legacy vs legacy |
| --- | ---: | ---: |
| Utilization per core | 2.7068 pp | 2.6643 pp |
| GPU activity | 0.0902 pp | 0.0935 pp |
| Disk activity | 0.3327 pp | 0.3142 pp |
| Read rate | 0.000025 MiB/s | 0.000108 MiB/s |
| Write rate | 0.0633 MiB/s | 0.0755 MiB/s |
| Timestamp skew | 2.3262 ms | 3.3591 ms |

The samples are taken at different instants. Differences include timing and workload variation. Percentage-point deltas refer to activity. CPU temperature remains an ACPI estimate on this X270. The GPU temperature query returned no usable value. No physical sensor was calibrated.

### Executable fingerprints

| Build | SHA-256 |
| --- | --- |
| A | `8759095A1A6A7C49A1AE9F7F5F2947652EC7436CC8A418DD1B6118B72A02CAF0` |
| B | `0F8BEE4B3BAB8BB08A9FFD4F15AB620CA1CC12B4290CFCABE1B742BF2B4B2A50` |
| C | `D24E4F14BA7FD171961F992AFA5F3C16D5E8882C8BA57CC9F62AE706114384AD` |
| D | `074BC09E5F5C42B8FCBAC6520B7F54ADD9E2761EA941DDE6C84BF1BA4CF1AB0D` |

Rebuilding can change the timestamp in the executable header. The hashes identify the exact files used for live measurements.
