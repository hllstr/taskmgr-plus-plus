# Goose Core experiment

Taskmgr++ deliberately keeps the UI, feature set, 8,192-process cap, external configuration format and Windows dependencies of v1.0.0. This branch is an experiment. Its Windows file version and About page identify it as `2.0.0-experimental`. The stable release and tag remain separate.

[Phase 43 audit and verification](GOOSE-CORE-PHASE43.md) · [Phase 30 rewrite and verification](GOOSE-CORE-PHASE30.md) · [Phase 22 benchmarks](GOOSE-CORE-PHASE22.md) · [Phase 14](GOOSE-CORE-PHASE14.md) · [Phase 6](GOOSE-CORE-PHASE6.md) · [First experiment](#first-experiment-results) · [Run the tests](#reproduction)

## What moved

| Area | Goose responsibility | Native responsibility |
| --- | --- | --- |
| Inventory | PID lookup, identity changes, lifetime of highlights, history totals, deltas | Windows snapshots, Toolhelp fallback, open handles, UTF-16 names |
| Processes and Details | Record construction, family membership, aggregation, filtering, sorting, folds, selection, frozen order, ordinary numeric formatting and UTF-16 buffer sizing | Virtual memory, ordinal searches, fallback number formatting, image path and working-set queries |
| Monitoring | Deadlines, refresh strategy, CPU and I/O deltas, bandwidth, provider fallback, SMBIOS decoding, GPU instance parsing, ACPI zone identity, counter rates, disk latency, graph history, all eight Performance detail models, Statistics totals, page attribution, map ordering and Other private accounting | ETW callbacks, raw data extraction, firmware and device queries, resident page walks |
| Application | Frame plans, typed transitions, settings schema, table layout, secondary rows, reports, Unicode serialization and row activation | Message loop, Windows snapshots, data lifetimes and side effects |
| Interaction | Keyboard and pointer routing, popups, shortcuts, text editing, dashboard, theme parsing, font selection, palettes, grid composition, text runs, glyph geometry and grid reuse | Window callbacks, clipboard ownership, fonts, profile I/O, GDI, field access and native capture |
| Process actions | Group snapshots, ancestry, property lines, command routing, review-list parsing, closure progress, trim ordering, batch decisions and service restart polling deadlines | Rechecking identity and access, process handles, dialog execution, UAC, service control and working-set operations |

### Why grouping changes the result

The v1.0.0 model scans the process table twice for each multi-process family. This experiment indexes PIDs, follows at most 64 same-image parent links per process and accumulates each member's metrics once. One final pass propagates the group and pin. The view sorts 32-bit indices. The underlying rows and UTF-16 strings stay in place.

The new algorithm and the language changed together. A faster replay measures this implementation on these fixtures. It cannot isolate the cost of Goose compared with C.

### Boundary and safety

- The [compiled ABI checks](../src/bridge.h) compare shared native records with the generated Goose layouts. The host commits enough table storage before passing a slice. The model stores text offsets, so addresses do not outlive a growing UTF-16 arena.
- The UI thread owns the Goose runtime. The [boundary check](../scripts/check-boundary.ps1) rejects direct call chains that could re-enter Goose through the host. Indirect calls and Windows callbacks need separate review. ETW worker callbacks use native buffers and a lock. They never call Goose.
- Keys retain selection across refreshes. Only Windows process handles and verified PID plus creation-time pairs authorize actions. The review flow never infers consent from elapsed time. QA exercises disposable children and simulates administrator review.
- C still owns the Windows message loop, provider decoders, buffers and resource lifetimes. It also retains parts of field presentation, dialog orchestration, command execution, counters and collection loops. The project has not reached a WinAPI-only C layer. No files have been hidden from language statistics.
- The implementation follows the [Goose language reference](https://github.com/aardappel/goose/blob/master/docs/reference.md) shipped with v2026.4 for slice operations, enum payloads, bounds checks and exported functions. The application keeps the normal runtime checks. Native code remains responsible for every pointer, length and lifetime passed to Goose.

## First experiment results

The figures below describe the **first** Goose Core build. The [current report](GOOSE-CORE-PHASE14.md) includes a new run of all four versions. Historical timings came from a different session.

The reference is the released Windows x64 executable. The candidate was built from [bf0de9d](https://github.com/hllstr/taskmgr-plus-plus/commit/bf0de9d9aee58b31d0b067e4800e931d9ca066e7). Source-only tests use the original [v1.0.0 tag](https://github.com/hllstr/taskmgr-plus-plus/tree/v1.0.0) and the same toolchain for both sides. The Windows machine has four logical processors. Both copies use Carbon, the standard 14 px setting and a 122 × 30 grid. Results are local observations. They are sensitive to process count, CPU load, timing granularity and provider availability.

| Production source under `src/` | v1.0.0 | Goose Core |
| --- | ---: | ---: |
| Goose lines | 702 | 1,835 |
| C and header lines | 8,395 | 7,850 |
| Goose share by file bytes | 9.1% | 21.1% |
| Unsigned Windows EXE | 365.5 KiB | 370.0 KiB |

Line counts include comments and blank lines. File bytes exclude test code, generated sources and tools. The 80–95% aspiration was missed. Native adapters, page-specific presentation and the bridge still account for most of the source. Moving an algorithm across a typed ABI can add declarations to both languages.

### Interpretation

Keep the experiment separate from the stable release. It handles large process families faster and stays under the private working set target on this machine. The 100-process replay was slightly slower. Both offscreen scrolling CPU and some live CPU readings warrant further profiling. The mean of the per-run p95 draw times changed by +0.1%. Mean offscreen scrolling CPU changed by +10.8% relative to the reference. Two render runs per build cannot establish a general performance advantage.

[Aggregate run logs](goose-core-results.txt) include both orders, fixture signatures, timings and memory samples. The planned five-minute profiles, two-minute continuous scroll and hour-long soak are available through the extended runner options. The numbers below cover the shorter runs only.

### Shipped EXE and experimental EXE

Each cell lists **v1.0.0 / Goose Core**. The live observer ran the original binary first, then the candidate. Each timed stage lasted 15 seconds except the fixed tab count. The observer sampled memory every 500 ms. CPU time is quantized, especially at idle. Short runs are useful for finding large regressions, but small differences need longer repetitions.

| Scenario | Mean CPU (%) | Mean private WS (MiB) | Peak sampled private WS (MiB) | Mean total WS (MiB) | Mean commit (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Processes, idle | 0.026 / 0.130 | 2.52 / 2.42 | 2.85 / 2.77 | 10.98 / 10.92 | 5.77 / 5.74 |
| Processes, active | 0.520 / 0.702 | 2.54 / 2.48 | 2.89 / 2.81 | 11.03 / 10.97 | 5.82 / 5.73 |
| Wheel scroll | 0.234 / 0.728 | 2.61 / 2.48 | 2.94 / 2.48 | 11.06 / 11.00 | 5.84 / 5.72 |
| Performance | 0.728 / 0.833 | 2.53 / 2.50 | 2.76 / 2.65 | 11.02 / 11.01 | 5.75 / 5.71 |
| Statistics | 0.312 / 0.910 | 2.77 / 2.67 | 2.77 / 2.71 | 12.43 / 12.35 | 7.11 / 6.99 |
| Mini Mode | 0.676 / 0.364 | 2.75 / 2.67 | 2.80 / 3.03 | 12.42 / 12.33 | 7.06 / 7.01 |
| 1,000 tab switches | 4.880 / 5.350 | 2.86 / 2.83 | 3.07 / 3.35 | 12.54 / 12.49 | 7.27 / 7.10 |
| Background | 0.052 / 0.156 | 2.78 / 2.66 | 2.81 / 2.69 | 12.46 / 12.35 | 7.12 / 6.87 |
| Minimized | 0.026 / 0.026 | 2.79 / 2.65 | 2.80 / 2.70 | 12.47 / 12.34 | 7.20 / 6.88 |

| Timing in ms | Samples | p50 | p95 | p99 |
| --- | ---: | ---: | ---: | ---: |
| Startup | 30 / 30 | 63.229 / 62.113 | 83.115 / 66.956 | 131.353 / 68.026 |
| Wheel messages | 368 / 367 | 0.335 / 0.362 | 2.795 / 3.733 | 6.829 / 7.508 |
| Tab messages | 1000 / 1000 | 5.457 / 4.944 | 39.471 / 41.545 | 80.312 / 84.706 |

Startup runs from process creation to a responsive hidden window. These are repeated launches with normal Windows caching. The file cache was not flushed. Input timings measure synchronous message dispatch. Wheel messages are time-paced, so the sample count can differ. The separate render benchmark includes drawing to an offscreen bitmap.

### Offscreen drawing

A is the v1.0.0 source build and B is the experimental source build. Each run uses the same instrumented driver, 60 seconds idle and 30 seconds of wheel input with a GDI flush. The timer covers input, housekeeping, invalidation and drawing to a compatible bitmap. It excludes desktop composition and physical display latency.

| Run | Initial processes | Idle CPU (%) | Scroll CPU (%) | Frames | p95 input + draw (ms) | Idle commit (MiB) | Peak scroll private WS (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| A1 | 127 | 0.130 | 1.301 | 704 | 10.829 | 5.80 | 3.31 |
| B1 | 127 | 0.163 | 1.680 | 705 | 10.837 | 5.66 | 3.18 |
| B2 | 127 | 0.137 | 1.666 | 703 | 10.377 | 5.72 | 3.23 |
| A2 | 127 | 0.124 | 1.719 | 705 | 10.373 | 5.84 | 3.29 |

Across the two runs per build, mean idle CPU was 0.127% for v1.0.0 and 0.150% for Goose Core. Mean scrolling CPU was 1.510% and 1.673% respectively. The means of the two per-run p95 times were 10.601 ms and 10.607 ms. These are averages of percentiles. The raw per-frame samples are unavailable for a pooled percentile.

### Navigation stability

Each hidden executable completed 40 cycles with 520 Tab presses, 80 Mini Mode switches and 1,600 wheel events. The observer sampled every fifth cycle. Neither run raised a resource flag. This is a short stability check. It cannot establish freedom from leaks over hours of use.

| Measurement | v1.0.0 | Goose Core |
| --- | ---: | ---: |
| Duration | 43.52 s | 43.75 s |
| Private working set | 2.734–2.988 MiB | 2.676–2.883 MiB |
| Total working set | 12.80–13.05 MiB | 12.75–12.95 MiB |
| Private commit | 7.05–7.38 MiB | 6.91–7.28 MiB |
| Process handles | 412–415 | 412–413 |
| GDI objects | 15 | 15 |

The stable build had a smaller peak during the separate 1,000-tab workload. The candidate's highest observed private working set there was 3.352 MiB. Samples may miss brief peaks between measurements. The target applies to **private working set**, not total resident memory or commit.

### Development finding

An intermediate port used two simultaneous growable arrays for family indexing. Its two idle render runs ended at 6.68 and 6.70 MiB of private commit, versus 5.77 MiB for the reference. Index chains and bucket heads now share one per-process record. That keeps the second Goose scratch stack untouched on this path. The first follow-up idle run ended at 5.69 MiB. These diagnostic runs are excluded from the final render table.

### Fixed-input replay

Mean milliseconds per full row build and view update. Each result averages two runs in A–B–B–A order, with equal repetitions per run. A negative change means less time. The 10-case cycle includes grouped names, CPU, memory, GPU, unavailable I/O, ascending and descending order, a folded section, Unicode filtering, PID filtering and Details. The churn case uses 100 processes with one identity replaced per step and periodic releases of the frozen order.

| Workload | Loops per run | v1.0.0 | Goose Core | Change |
| --- | ---: | ---: | ---: | ---: |
| 100 processes | 10,000 | 0.217 | 0.226 | +4.2% |
| 1,000 processes | 500 | 2.564 | 2.431 | −5.2% |
| 5,000 processes | 50 | 33.194 | 12.230 | −63.2% |
| 8,192 processes | 30 | 85.581 | 19.248 | −77.5% |
| Identity churn | 10,000 | 0.228 | 0.212 | −7.1% |

All five signatures matched in all four runs. They cover row order, grouping, display text, pin and visibility flags and numeric values for the ten fixed cases. The churn signature samples view indices. The fixtures have many four-process families and deliberately stress grouping. The production limit is 8,192, so a 10,000-row test would exceed the common domain. At 100 processes the candidate cost about 9 microseconds more per update. A 4.45× advantage at the limit does not imply a 4.45× improvement on a typical desktop.

The [driver](../tests/replay.c) also checks the same synthetic CPU, GPU, adapter memory, disk, thermal and reset readings through both sensor publishers. [Additional tests](../tests/core_checks.h) exercise missing samples, PID reuse, parent cycles, timestamp changes, group snapshots, close prompts, scheduling and redraw decisions. Hardware readings still depend on the Windows providers and firmware.

### Feature checks

The unmodified reference passed 665 checks. The candidate passed all 707 checks, including the 42 additional assertions. The full verifier checked the four bundled license texts and exercised Mini Mode and the page navigation smoke test. Clang's warning checks and static analyzer completed without diagnostics.

Six synthetic screens matched the reference pixel for pixel, covering Processes, sorting, highlights, Settings, zoom and Performance. The thermal demo differed only in the top two live metric rows. The chart area matched. Process control and memory trimming used disposable test processes. Administrator launch was simulated. Actual UAC approval, a privileged ETW session, arbitrary third-party applications and every supported hardware configuration were not tested.

The optional live `sensor_compare.exe 12` probe compared two Windows counter readers **within the candidate**. The shared publisher received 12 pairs of non-simultaneous samples. The seven requested temperature pairs matched, as did frequency and adapter-memory readings. The largest absolute GPU and disk activity differences were 0.116 and 0.464 percentage points respectively, rounded up. This checks consistency between readers. It does not calibrate physical sensors.

### Executable fingerprints

| File | SHA-256 |
| --- | --- |
| Original v1.0.0 | `8759095A1A6A7C49A1AE9F7F5F2947652EC7436CC8A418DD1B6118B72A02CAF0` |
| Local candidate | `0F8BEE4B3BAB8BB08A9FFD4F15AB620CA1CC12B4290CFCABE1B742BF2B4B2A50` |

The fingerprints identify the tested files. A fresh link can change a PE timestamp and therefore the hash.

## Reproduction

Use Windows x64 and the pinned tools in [BUILD.md](../BUILD.md). Use a full clone with the v1.0.0 tag. Extract the [published Windows ZIP](https://github.com/hllstr/taskmgr-plus-plus/releases/tag/v1.0.0) into a separate directory. Replace the sample path below with the extracted EXE path. Run as a standard user on a desktop session.

```powershell
.\build.ps1 -Tests
.\scripts\verify.ps1 -Full
$baseline = 'C:\releases\TaskmgrPP-1.0.0\Taskmgr++.exe'
.\scripts\benchmark.ps1 -BaselineExe $baseline
```

The [runner](../scripts/benchmark.ps1) checks the original EXE and tag, creates isolated directories under `build`, and never replaces a user's configuration. Run one suite with `-Suite replay`, `-Suite render`, `-Suite memory`, `-Suite live` or `-Suite stability`. Use a comma-separated list to run multiple suites with the same reference builds. The optional `-Suite idle` repeats only the first live stage with a fresh process and reverse launch order. The optional extended profiles are `-Suite live -Seconds 300` and `-Suite stability -SoakSeconds 3600`. The latter runs for one hour **per binary**. Each run has its own logs.

To include the first Goose Core revision, add `-IncludePrior`. The runner builds it from `526dc46`. An archived copy with the exact historical fingerprint can be used with `-PriorExe` instead. A fresh link may have a different PE timestamp. For Phase 6, use `-IncludePhase6` to rebuild the source tree at `7801743`, or `-Phase6Exe` to verify an archived EXE. For Phase 14, use `-IncludePhase14` to build `a16d844` or `-Phase14Exe` for its archived binary. The reference options work independently. To repeat the longer comparison, run the following from the same shell.

```powershell
.\scripts\benchmark.ps1 -BaselineExe $baseline -IncludePrior -IncludePhase6 -Suite replay,memory -ReplayRounds 4
.\scripts\benchmark.ps1 -BaselineExe $baseline -IncludePrior -IncludePhase6 -Suite render
.\scripts\benchmark.ps1 -BaselineExe $baseline -IncludePrior -IncludePhase6 -Suite live -Seconds 300 -Concurrent
.\scripts\benchmark.ps1 -BaselineExe $baseline -IncludePrior -IncludePhase6 -Suite idle -Seconds 300 -Concurrent
.\scripts\benchmark.ps1 -BaselineExe $baseline -IncludePrior -IncludePhase6 -Suite stability -SoakSeconds 3600 -Concurrent
.\scripts\check-memory.ps1
```

The replay driver is compiled against each source tree. The render driver uses the same offscreen GDI instrumentation for every revision. Both use forward and reverse order. Each extra replay round rotates the starting version. Panel fingerprints cover all versions, and the grid fixture covers the three Goose Core implementations. The script fails on a missing or mismatched fingerprint.

The memory probe adds [allocation counters](../tests/track_alloc.h) to separate test builds of the native and generated code. It measures calls to `malloc`, `calloc` and `realloc` during 100 view updates and 20 sampling plus view updates. It excludes allocation inside Windows and other libraries, virtual memory operations and reused capacity. The test-only [stack probe](../tests/probe_stack.c) depends on the v2026.4 internal region registry and counts committed pages in the runtime data stacks via Windows. No production target includes the probe. Two private working set snapshots cover the warm process list and a return to it after visiting all other pages. A zero counter applies only to the measured calls.

The default runs one observer at a time. `-Concurrent` starts one per version at two-second intervals for live and stability runs. Startup always runs sequentially. Concurrent observations share system load and include the other test processes in the process list. Live and stability measurements launch only the specified portable copies, send messages only to their own hidden children and request a normal close. The live observer uses a zero-delta wheel event to keep active sampling awake. It simulates background and minimized states with window messages. CPU percentages use the machine's total logical processor capacity. The external observer samples private pages using `QueryWorkingSet`. Commit, total working set and private working set are distinct measures.

Keep `build` private. Full QA can produce images containing names of local processes or devices. The benchmark logs contain aggregate timings, counters and fixture signatures.
