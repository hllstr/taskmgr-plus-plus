# Building Taskmgr++

The build was tested with Goose v2026.4 for Windows x64 and LLVM-MinGW 20261215 UCRT x64 (Clang 23.1.8). Build in a writable directory. Use the release directories from [Goose](https://github.com/aardappel/goose/releases/tag/v2026.4) and [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215). The portable ZIP does not require either development tool.

Run the following from the source directory in PowerShell. Make sure goose.exe is on PATH. Replace the example toolchain location if necessary.

~~~powershell
.\build.ps1 -ToolchainBin 'C:\tools\llvm-mingw-20261215-ucrt-x86_64\bin' -Tests
~~~

The script checks the Goose source, emits the embedded runtime and C host interface, compiles resources and links a Windows GUI binary in `build`. Copy `assets/config.ini` and `assets/themes` alongside the EXE for the portable layout. The build step generates `build/palettes.h` from the three bundled theme INIs and `build/actions.h` from the numeric dialog and action constants in `src/commands.goose`. The EXE uses the embedded palettes without external dependencies. Optional INI values override the embedded RGB values at runtime.

The resource compiler reads `LICENSE` and `licenses/` at build time. IDs 201–204 hold Goose, LLVM, GNU GPL v3 and MinGW-w64 runtime texts respectively. **About → Licenses** decodes only the open document. The QA suite checks all four texts, their endings, scrolling, keyboard navigation and cleanup at normal and minimum window sizes.

### Toolchain checksums

| Upstream Windows archive | SHA-256 |
| --- | --- |
| [goose-v2026.4-windows-x64.zip](https://github.com/aardappel/goose/releases/download/v2026.4/goose-v2026.4-windows-x64.zip) | `87ceb0ff2394e0ac4154b6c6b865c084cadbf236558cc956b114f37d6e619cdb` |
| [llvm-mingw-20261215-ucrt-x86_64.zip](https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-x86_64.zip) | `3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797` |

Extract both toolchains in full. Keep the Goose standard library next to its compiler. GitHub Actions verifies both downloads, builds the test targets and runs a smoke test on a hidden instance. It has read-only repository permissions and no release step.

## Source map

- [session.goose](src/session.goose) routes clicks, page changes, sort modes, temporary holds and dialog choices. [text.goose](src/text.goose) bounds page text growth, writes UTF-16 spans and edits dialog input.
- [application.goose](src/application.goose) plans each frame, assembles sorted and frozen views, preserves selection and interprets row actions. [interaction.goose](src/interaction.goose) handles wheel routing, dialog keys, pointer gestures and drag geometry.
- [tables.goose](src/tables.goose) defines column layouts and builds rows for Settings, App history, Users, Startup, Services, Network and Event log. [details.goose](src/details.goose) builds the eight Performance detail views from typed inputs.
- [reports.goose](src/reports.goose) composes Statistics, About, the memory inspectors and the Unicode clipboard report.
- [statistics.goose](src/statistics.goose) accounts for resident pages and heap contributions, sorts modules and schedules Statistics updates.
- [inventory.goose](src/inventory.goose) manages the PID cache, snapshot identity changes, process sampling state and exit highlights.
- [model.goose](src/model.goose) calculates process CPU, I/O and app history, builds the Processes and Details rows, filters records and aggregates families.
- [view.goose](src/view.goose) orders row indices, preserves frozen positions and restores selection by key.
- [sensors.goose](src/sensors.goose) handles ACPI zone selection, engine and disk instances, battery eligibility, refresh deadlines and transitions between counter providers.
- [monitor.goose](src/monitor.goose) schedules work, calculates hardware deltas and tracks the Statistics memory trend.
- [operations.goose](src/operations.goose) routes commands and builds process properties, priority and affinity menus. [review.goose](src/review.goose) encodes and validates review lists and plans closure and memory-trimming feedback.
- [actions.goose](src/actions.goose) handles group capture, tree membership, target selection, close and retry states, review choices, trim eligibility and batch transitions. [commands.goose](src/commands.goose) defines action IDs and builds the menus.
- [paint.goose](src/paint.goose) maps theme colors, process prefixes and status values. [dashboard.goose](src/dashboard.goose) composes the hardware strip and footer. [popups.goose](src/popups.goose) lays out dialogs and wraps notices.
- [navigation.goose](src/navigation.goose) turns keystrokes into typed requests, updates preferences and calculates viewport bounds. [grid.goose](src/grid.goose) identifies changed spans, reuses scrolled rows and resolves hit regions. [main.goose](src/main.goose) lays out the grid, graphs and reports.
- [host.c](src/host.c) is the single native translation unit. Windows callbacks dispatch events, supply UTF-16 formatting and own process handles, GDI objects and provider memory. The host still implements portions of the page models, dialogs, window state and operations. All Goose calls run on the UI thread.
- `src/appearance.h` resolves theme overrides and installed fonts. `src/monitor.goose` sets display thresholds. `src/main.goose` renders labels and historical states. The renderer retains glyphs and color IDs per cell.
- The process cap is 8,192 records. Text cells are fixed width. Full shaping of complex scripts, a UI Automation accessibility provider and multi-GPU attribution are outside the current build.
- `assets` holds the icon, version metadata and theme examples. `licenses` contains upstream notices.

## Monitoring

The C host takes a short-lived native x64 process snapshot and falls back to Toolhelp if validation fails. It verifies process handles before acting on a process. Auto freeze tracks stable process keys so that a row keeps its identity when the table changes.

When you click **Memory**, `sort_choice` requests a flat view. `process_rows` fills one indexed record per process, then `ordered_view` sorts only the visible indices. Selecting **Name** restores the three sections. `assemble` indexes PIDs, follows same-image ancestors with a depth bound, and visits each member once to compute family totals. A later pass shares the final category and pin with the children. Searching expands matching families. Windows supplies the case-insensitive UTF-16 comparison and substring operations.

The build generates `build/core.c` and `build/core.h` from the Goose sources. [bridge.h](src/bridge.h) checks native and generated record sizes and field offsets at compile time. Slices borrow bounded, committed storage until the call returns. Rows store offsets into a UTF-16 buffer. The host uses [VirtualAlloc](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc) to reserve 64 MiB of virtual address space and commits it in 8 KiB increments. After a large page is replaced, Goose selects how many units to keep and the host decommits the unused tail with [VirtualFree](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree). The minimum commitment is 8 KiB. The 600 readings per graph use signed bytes for missing values and whole percentages. Native handles are opaque to the model. The UI thread holds the ETW lock during counter rollover. The worker never enters Goose. A display key is insufficient to authorize an action. The Windows adapter verifies the actual process against its original PID and creation time.

Each process record retains the previous GPU value as an eight-byte number. This avoids a separate growable data stack while preserving threshold comparisons at full precision. Short process names up to 31 UTF-16 code units live in the process and history records. Longer names use two separate, sparsely committed tables. Moving a record also moves its long name so the next process can reuse the old tail slot. The maximum remains 259 units plus the terminator. [platform.h](src/platform.h) loads the optional PDH, shell, session and event APIs from System32 on first use.

See the [experiment guide](docs/GOOSE-CORE.md) and [four-version measurements](docs/GOOSE-CORE-PHASE14.md) for the comparison with v1.0.0.

The direct reader in `src/raw.h` resolves object and field IDs at startup. On x64 build 19044, `src/counter_ids.h` first attempts a read-only shortcut using the observed Perflib registration layout. The registry layout is an implementation detail. Verify the build, base index and each V2 provider and set path, neutral name, index range, expected count, exact binary length and selected record IDs, types and resource numbers. PhysicalDisk uses the built-in V1 base indices for this build. Check the returned performance object and field schemas before publishing any results. Changes to a build, registration or snapshot can invalidate the shortcut. Any initial mismatch falls back to the original English name table. The QA executable compares every selected ID to that table when the shortcut is active.

Since 0.3.3-preview, `src/perf_v2.h` reads selected counters directly using the [PerfLib V2 consumer API](https://learn.microsoft.com/en-us/windows/win32/perfctrs/using-the-perflib-functions-to-consume-counter-data) when the local metadata check passes. The toolchain lacks the consumer declarations. The local layouts and dynamic imports are limited to the verified x64 target. The ID filter, result index and raw type are checked before reading values. A separate thermal query preserves the existing schedule. One buffer per frame holds the disk, main and optional thermal replies. Each reply must fit before any row stores a pointer into that buffer. The disk sample uses its original ticks and frequency. The CPU and GPU timers use [PerfTime100NSec](https://learn.microsoft.com/en-us/windows/win32/api/perflib/ns-perflib-perf_data_header) of their own query. If validation fails, the host closes both handles and acquires a fresh legacy baseline. No delta spans two readers.

The legacy path requests a subset of providers via [HKEY_PERFORMANCE_DATA](https://learn.microsoft.com/en-us/windows/win32/perfctrs/using-the-registry-functions-to-consume-counter-data). Only validated snapshots are published. Each instance is paired by full name with the preceding sample for rate calculations. Disk busy time uses the idle counter's precision timestamp. CPU and GPU percentages use 100 ns deltas, and throughput uses performance ticks and frequency. Both paths share the dashboard conversion code. If the native process inventory, dictionary or requested schema is unavailable, the host uses its PDH query path.

The Statistics tab uses `src/self.h` for the native page walk, `src/statistics.goose` for totals and ordering and `src/main.goose` for rendering. The Windows host requests a local working-set snapshot only on the Statistics page. The Goose model assigns each resident page to exactly one total. Regions left over after matching full buffer pages and the UI stack are checked against executable image mappings. The memory map enumerates shareable pages too, grouping images by allocation base. Its table holds at most 192 entries including 9 reserved groups. The storage for the page walk is released after each snapshot. Copy uses the local clipboard only on user input.

The Other private snapshot in `src/other.h` is opt-in. The active sampler collects page addresses only for the remaining private pages. Scratch storage is allocated after the working-set query. Default-heap enumeration is bounded to 65,536 entries with a time check every 128 steps and a 16 ms cutoff. The budget does not bound lock acquisition or individual API calls. The locked section uses only preallocated storage, no UI or logging. Extra heap handles are compared numerically, never locked or walked. Block lengths are clipped to relevant pages before summation. Other pages matching a known buffer edge or the sampler take precedence over the heap subset. The full-page categories and byte-level breakdown use the same working-set sample. The heap walk follows it separately, so the two queries are not an atomic transaction.

## Optional heap attribution

Run `./build.ps1 -Tests -HeapProfile` with both toolchains on PATH. The profiler is compiled only into diagnostic binaries. Copy `assets/config.ini` to `build`. The Carbon defaults work without external theme files. From `build`, run the following in a writable test directory without elevation.

~~~powershell
Start-Process -FilePath .\profile-before.exe -WindowStyle Hidden -Wait
Copy-Item -LiteralPath profile.csv -Destination before.csv
Start-Process -FilePath .\profile.exe -WindowStyle Hidden -Wait
Copy-Item -LiteralPath profile.csv -Destination after.csv
~~~

Each run overwrites profile.csv. Compare the `visited` rows after all 13 tabs and three offscreen GDI draws. The `cold` checkpoint precedes drawing and may precede a sensor refresh. The `settled` checkpoint follows five more seconds. Lines starting with # carry diagnostics. Require exit code 0, raw=1, errors=0, ok=1, active=sum and local=1 in both runs. Expect v2=0 then v2=1. The before build defines HEAP_LEGACY_QUERY to keep the 0.3.2 reader. If the second run also uses v2=0, the hybrid path was unavailable. No process names, addresses or bitmaps are saved by these binaries.

`tests/attribution.h` uses two fixed tables in the diagnostic process only. A label tracks the first observation of an address and size pair while it survives successive walks. The comparison cannot detect reuse of the exact same pair between walks or resolve allocator stacks. `src/other.h` attributes only intersections with eligible pages to these labels. Compare `other_busy_bytes` to the sum of the Busy bytes in Other private. `all_heap_busy` includes full block sizes on the default heap, even if outside the selected pages. Never add the two columns together. Lab table space and additional heap walks would distort whole-process figures. Use the regular executable with the external observer for resident measurements.

For the paired release test run `..\stability.exe --heap` in each of two subdirectories of build containing the respective release under the same name Taskmgr++.exe, identical config.ini and themes. Alternate order between pairs. The observer samples after five seconds at Processes, after jumping to Statistics and opening Other private, and after returning through About. The observer controls only its own hidden child. The scenario does not exercise the complete desktop compositor.

## Sensor comparison

The optional -HeapProfile switch builds two console tools for the validated local configuration. They exit early on an unsupported build. Run the following from build. Each program writes only aggregate measurements to standard output.

~~~powershell
./sensor_cost.exe GVCDT GVCDT GVCD GVCDT GVCD
./sensor_cost.exe GVCD T GVCD T
./sensor_cost.exe --v2 C
./sensor_cost.exe --v2 GVC
./sensor_compare.exe 60 | Set-Content -Encoding ASCII sensor-comparison.csv
./sensor_compare.exe 60 --control | Set-Content -Encoding ASCII sensor-control.csv
~~~

G, V, C, D and T select GPU engines, adapter memory, processor information, disk and temperature. Each sensor_cost invocation starts fresh. V2 mode isolates setup cost for a subset of G, V, C and T. The probe reports full live default-heap deltas, distinct from the clipped Other private metric. In sensor_compare the first reader is the 0.3.2 query. By default the second uses the new APIs. Use --control to run the original reader twice. The second reader uses the new_ column prefix in both files. Each pair alternates order after a warmup sample. The temperature query runs every fifth sample in the first half and on every sample in the second. Both paths call rawPublish. Pair names are compared in memory only. There is no atomic cross-provider snapshot. Cross-check means, absolute differences and the unmatched counts. Check the process exit code. For supported hardware a nonzero exit needs investigation.

## Test targets

In PowerShell, with both toolchains on PATH, run the following from the repository root.

~~~powershell
.\build.ps1 -Tests
.\scripts\verify.ps1
.\scripts\verify.ps1 -Full
~~~

The default check verifies the executable and embedded license inputs and runs the smoke test. The optional full check also starts disposable test processes and exercises process control and memory trimming. Run it on a local Windows desktop as a normal user. The full check writes local snapshots to `build/`. Never attach the whole build folder to an issue.

The full check also runs `names.exe` with 8,192 synthetic names and separate process and history stores. The [benchmark runner](scripts/benchmark.ps1) compares fixed process, panel and grid fixtures with archived sources. Its `memory` suite builds separate binaries to count direct C runtime allocation requests and data stack commitment. The stack probe needs the pinned Goose runtime. For repeated navigation, run `stability.exe --page-cycles` from a private test directory with `Taskmgr++.exe` beside it. It reports cold-start and repeated-visit flags separately. Either can give exit code 5. See the [benchmark instructions](docs/GOOSE-CORE.md#reproduction) for the local live and offscreen tests.

After a build, run `.\scripts\check-memory.ps1` with LLVM-MinGW on PATH (or supply `-ToolchainBin`). The script rebuilds the generated Goose translation unit and each native test driver with AddressSanitizer and UndefinedBehaviorSanitizer. The four console fixtures run in `build/sanitized`. The Clang runtime DLL is needed for those diagnostic programs only. Do not use them for CPU, latency or memory measurements. The checks cover exercised paths and cannot validate arbitrary Win32 handles or the lifetime of every virtual memory region.

The 1.0.0 suite checks Help and Properties at 74 × 17 cells, reflows a 32,767-character command on resize, and verifies the last character survives. It checks three refresh entry points, the full graph history buffer, invalid settings and the Mini Mode Expand hit region. The release smoke test enters Mini Mode with F8 and posts a mouse click to Expand in its own window before checking the restored height.

### Process actions

The UI waits for process handles together with input via [MsgWaitForMultipleObjectsEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex). A nonblocking handle check also handles input racing process exit. While monitoring, a 200 ms scan tracks the original window and covers processes beyond the Windows wait set. This interval does not trigger a review or a kill. No additional thread is created.

A disabled owner is treated as waiting for input. The app never parses the contents of a save prompt. An enabled window that becomes disabled and then enabled again may represent either cancellation or ongoing cleanup. A hidden or destroyed window alone does not mark a process exited. Only a signaled handle confirms exit. The state check continues inside a retry review and repeats before a forced action. A new menu or task replaces a quiet watch.

The separate administrator instance parses a bounded list of numeric PID and creation-time pairs. A valid request opens a new review with Cancel selected. No command line starts an action by itself.

`tests/task_checks.h` starts disposable hidden children. One ignores WM_CLOSE. The QA inventory models parent relationships and a differently named descendant without changing other applications. The checks cover group capture, a membership change, tree scope, the palette, marking, normal exit, a simulated hung window, recovery before confirmation, explicit force, group trimming and an independent same-name process. A hidden test app disables its owner while presenting a test dialog. The suite keeps it open for more than three seconds, simulates Cancel and Don't Save, and verifies exit notifications even while the next scan is deferred. Another test destroys a window while its process and helper stay alive. The QA build simulates access denial and token states, blocks the administrator launch in the review handler and tests the new instance's parser directly. These checks do not exercise the real Windows UAC prompt.

### Manual Reduce memory

The Goose memory panel uses hit target 60. Ctrl+R, the palette, and the process context menu route to the same review dialog. See `src/reduce.h` for the on-demand selection list and Windows calls, and `src/actions.goose` for the batch scheduler. The candidate list is sorted by total resident working set. The application checks session ID and owner SID, executable path, foreground status, creation time, process liveness, critical state and [protection level](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ns-processthreadsapi-process_protection_level_information). It skips the operation if verification fails.

Only a confirmed request opens [PROCESS_SET_QUOTA](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-emptyworkingset) on the validated process. The app rechecks identity and eligibility on that handle and closes it immediately after the request. It serves at most three selected entries per batch, yielding to the window loop between batches. On normal completion the comparison samples are taken about 500 ms after the last batch. Stopping early reports what was observed at the stop. Only identities that survive both working-set samples enter the aggregate. System-wide available RAM is measured separately.

The QA executable compiles a separate PID and creation-time guard around the trim path. In `tests/reduce_checks.h` only the disposable child launched by the suite can reach EmptyWorkingSet. The child touches 32 MiB before opening its test window. Invalid identities exercise skipping and partial cancellation without trimming other programs. Test-only screenshots are reduce-review.bmp, reduce-result.bmp and reduce-memory.bmp. No application lists or logs are written by the production feature.

### CPU temperature colors

The Goose function `temperature_level` in `src/monitor.goose` maps whole degrees to a palette role. The chart, compact legend, CPU estimate and extrema use the same thresholds. An unrecognized ACPI source never inherits the CPU palette. The history clears only the thermal trace when a generic source gives way to a recognized CPU source. Classic and themes without all three status colors retain neutral rendering. Sensor polling and firmware mapping are unchanged.

The `-Tests` build includes `tests/temperature_colors.h`. The QA executable inserts a simulated temperature curve for the screenshot `demo-temperature.bmp`, with a visible demo notice. It checks boundary values, the header, Mini Mode, the Performance overview and details, all three chart styles, missing readings and the legacy theme. Run `checks.exe --performance` separately for live readings. The QA curve never enters the production binary.

### Temperature readings

The release has no additional runtime dependencies. The firmware family check in `src/hardware.h` uses the manufacturer and system family strings. The X270 profile associates THM0 with a CPU-area estimate, based on the EC.TMP0 reference seen in the local ACPI _TMP method. It does not query the EC directly. Other models must have an explicit CPU-like zone name. Never infer CPU package or individual core temperatures from the zone, and never use system load to generate a temperature. The existing raw and PDH samplers both publish Kelvin readings through the same code. On each scheduled thermal sample, invalidate the current values, retain extrema, and pin the selected CPU source by name even if the order changes or the source drops out.

The GPU detail, Thermal detail and System info pages use the primary display, querying KMTQAITYPE_DRIVERVERSION before KMTQAITYPE_ADAPTERPERFDATA on WDDM 2.4 or later. The GPU measurement is in tenths of degrees Celsius. A missing export, failed query, zero or implausible result leaves N/A. Invalid and unsupported results use a longer retry interval. Tests under `tests/detail_checks.h` include simulated readings, invalid values, missing and reordered zones. The live capture command also creates `live-thermal.log` with the local thermal zone name and range.

### Performance details

The Performance detail model lives in `src/details.goose`. The grid renderer is in `src/main.goose`. The shared sampling code uses `src/hardware.h` for current observations, `src/device_info.h` for infrequent device queries and `src/performance.h` to pass those observations to the model. On the verified build, the original PhysicalDisk sample supplies optional typed queue, transfer time, transfer count, reads and writes. A missing counter leaves its own value unavailable. The current primary display supplies the GPU memory limits. Disk media type is an estimate from bus type, seek penalty and TRIM flags.

Run `./stability.exe --hardware` in the build directory for three passes through the eight detail panels of the release executable. Use `./checks.exe --performance` for a 62-second live graph capture. This writes live-0, live-1, live-2, live-3, live-5 and live-6 BMPs without the network or process views. The regular suite also checks small-window navigation, missing batteries, device refresh and a known disk latency example. The detail-4 test screenshot substitutes documentation addresses for local IPs. Keep all test images local unless reviewed.

From `build`, run `checks.exe` and wait for it to exit. It creates checks.log and local render snapshots. The files processes.bmp and performance.bmp use live data and should stay private. Files beginning with demo- use test fixtures to preview the controls and status colors. Suspension, resumption, forced termination and trimming target only disposable qa-child.exe processes created by the suite. No system startup or service changes are part of the suite.

For a 65-second self-monitoring run use `checks.exe --statistics`. It records sample totals in capture.log, verifies the private and total counts every sample and renders the Statistics, Memory map and About pages into BMP files in the build directory. Test-only snapshots can include local system metadata. Keep the build directory out of archives.

The separate `bench.exe` writes bench.log after a warmup, 60 seconds idle and 30 seconds of simulated wheel input. Its drawing surface is offscreen. Results do not include desktop composition or physical display latency.

The QA build also exercises a synthetic three-hour schedule. This does not keep the application running for three hours.

Two extra test executables are built with -Tests. Run them from build with no elevated rights.

- stability.exe opens its own hidden copy of Taskmgr++.exe, runs 40 cycles of navigation and scroll, then requests a normal exit. Passing a duration in seconds runs a slower soak, for example `./stability.exe 7200` for two hours. The observer records counts and memory statistics only. Use `./stability.exe --pages` to take one sample per page at 3.2-second intervals and return to Processes. Use `./stability.exe --other` to switch to Statistics, inspect Other private, send 60 F5 refreshes and return to the live overview. Use `./stability.exe --stats` to sample private and total working sets and CPU across Processes, Statistics, the static map, About and the return to Processes. These measurements include any earlier page visits.
- compare.exe requests a hidden launch of the local release, then the Windows copy of Taskmgr.exe, and samples each target in three ten-second idle periods after warmup. Only the exact PID started by this helper can receive a close request. The helper skips an already running Windows Task Manager and does not request elevation. An application may ignore a request to stay hidden or may launch in another process, in which case the measurements have limitations. Private resident page counts in this observer use QueryWorkingSet. Record window visibility when interpreting the numbers. Use `./compare.exe --local` to sample just the local release.

For an independent release smoke test, create an empty folder below build and copy only Taskmgr++.exe into it. From that folder run ..\smoke.exe. It launches that copy hidden, switches pages, enters and exits Mini Mode, and requests normal exit. An exit code of zero indicates success.
