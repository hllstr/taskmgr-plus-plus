# Goose Core · Phase 43

[Design](GOOSE-CORE.md) · [Function inventory](GOOSE-CORE-PHASE43.csv) · [Phase 30](GOOSE-CORE-PHASE30.md) · [Earlier benchmarks](GOOSE-CORE-PHASE22.md)

**2.0.0-experimental** on Windows x64. This pass moves application decisions into Goose while keeping Windows resources under native ownership. The process list, End Task, Reduce Memory, performance panels, statistics and themes remain available. Performance tuning and a new v1.0.0 benchmark are deferred.

## What changed

| Phase | Change | Windows boundary |
| --- | --- | --- |
| 31 | [Screen](../src/session.goose) holds the selection, viewport, ordering and refresh state previously copied between separate variables. | The host passes a single generated record and the currently valid rows. |
| 32 | [Tables](../src/tables.goose) return a complete column layout and build bounded records. [Text storage](../src/text.goose) calculates growth after a capacity request. | The host owns reserved pages and commits space without lending uncommitted memory. |
| 33 | [Dialogs](../src/commands.goose) build options and notes directly. [Popup layout](../src/popups.goose) distinguishes inline notes, paths and commands. | The host owns resizable option storage and lends long UTF-16 strings only for the current operation. |
| 34 | [Operations](../src/operations.goose) and preferences share a settings record, verify the reviewed startup entry and decide service feedback. | Registry access, profile replacement, SCM calls and administrative requests remain native. |
| 35 | [Target selection](../src/actions.goose) retains group membership as PID and creation time. An independent [binding](../src/tasks.h) holds each live process handle and window for the duration of the review. | Handles never enter the target record. The host revalidates the target before acting and observes actual exits. |
| 36 | [Trim batches](../src/review.goose) advance before dispatch. Selection, cancellation, progress and paired measurements are separate decisions. | The host rechecks SID, session, foreground, system path, access and creation time on the handle used to trim. |
| 37 | [Frame planning](../src/application.goose) combines wake deadlines, display bounds, grid limits, folding and panel selection with existing input routes. | Window messages, monitor geometry, clipboard and synchronous effects remain on the UI thread. |
| 38 | [Inventory](../src/inventory.goose) uses access and window flags. The host gathers windows before matching them. An incomplete Toolhelp enumeration cannot retire unseen rows. | [Native bindings](../src/sampling.h) move with compacted slots. Both the vacated binding and closed handles are cleared. |
| 39 | [Counters](../src/sensors.goose) parse bounded ID lists, form queries and follow a bounded instance chain. [ETW](../src/io.h) detaches counters using the previous PID map and creation time. | Native code validates provider memory. Detached rates are calculated after unlocking. Worker values received after rollover are never overwritten by the UI. |
| 40 | [SMBIOS](../src/sensors.goose) is decoded from a byte slice. [Details](../src/details.goose), [dashboard](../src/dashboard.goose) and System info consume typed values together. | Only the active panel's arrays are lent. Windows supplies firmware, device data, sensor observations, decimal rounding and text conversion. |
| 41 | [Reports](../src/reports.goose) share one session and text store between rendering and clipboard serialization. Sorting a captured map retains its timestamp. [Page accounting](../src/statistics.goose) checks the category and page totals. | Memory queries, region and module observation and the locked heap walk stay in the host. |
| 42 | [Rendering](../src/composition.goose) borrows labels for a single frame. [Appearance](../src/paint.goose) decides font fallback, cycling, cell metrics and theme selection. | The host probes fonts, verifies GDI metrics before replacing the old font, performs clipping and only reuses grid cells after a successful scroll. |
| 43 | Reconcile the original C inventory, check callback paths and verify the packaged build. | Both standalone sensor tools now initialize the runtime before constructing provider queries. |

## Source and interface audit

Measured from Git blobs in [abb1410](https://github.com/hllstr/taskmgr-plus-plus/tree/abb1410/src) and [e8f9f7f](https://github.com/hllstr/taskmgr-plus-plus/tree/e8f9f7f/src). The scope is tracked `.goose`, `.c` and `.h` files under `src/`. It excludes generated C, tools, tests outside that directory, assets and documentation. Lines include blanks and comments.

| Measure | Phase 30 | Phase 43 |
| --- | ---: | ---: |
| Goose bytes | 254,356 | 289,924 |
| C and header bytes | 240,031 | 235,813 |
| Goose share of bytes | 51.45% | 55.15% |
| Goose lines | 5,547 | 6,293 |
| C and header lines | 6,423 | 6,132 |
| Goose share of lines | 46.34% | 50.65% |
| Goose declarations of host functions | 56 | 19 |
| Goose functions exported to the host | 232 | 289 |
| Handwritten C definitions, including conditional checks | 341 | 302 |

The import count fell as repeated field getters disappeared. Exports grew because the host requests typed decisions at more points and the verification programs exercise individual transitions. Declaration counts do not measure calls per frame. The C host still coordinates Windows effects, several prompts, provider selection and snapshot assembly.

The [CSV](GOOSE-CORE-PHASE43.csv) reconciles all 341 original definitions by function name and adds 10 new ones. Each row includes the original plan, both source locations, line counts, direct Goose calls visible in the function text and a boundary or destination note. **Removed** means the C name disappeared. **Edited** means its definition text changed, including mechanical field changes. **Same** means textually identical. These categories describe source changes only. A retained adapter may now delegate more logic through its callees.

| Original proposal | Original | Removed | Edited | Same |
| --- | ---: | ---: | ---: | ---: |
| Rewrite | 65 | 17 | 34 | 14 |
| Absorb | 81 | 32 | 25 | 24 |
| Split | 110 | 0 | 65 | 45 |
| Windows | 61 | 0 | 16 | 45 |
| Adapter | 13 | 0 | 4 | 9 |
| QA | 11 | 0 | 4 | 7 |
| **Total** | **341** | **49** | **148** | **144** |

Of the 302 current definitions, 290 appear in the production translation unit and 12 are QA-only. The original `identityOf` helper now serves only disposable test targets. Function bodies account for 5,099 lines, including 41 lines in QA-only definitions.

### Native declarations and macros

The remaining 1,033 lines outside function ranges include structs, storage, constants, ABI assertions, declarations, includes, comments and spacing. The 47 source `#define` directives cover build switches, capacities, Windows loader and registry identifiers, host strings, checked ABI fields, snapshot slices and view aliases. Generated headers and Windows SDK macros are excluded. Aliases such as `SAMPLES`, `DIALOG_OUTPUT`, `TRIM_ITEMS` and `RAW_IDS` are valid only while their backing allocation is live. A slice never owns the buffer. The application still has finite limits, including 8,192 process records.

| Source | Old functions | Current functions | Lines | Outside functions |
| --- | ---: | ---: | ---: | ---: |
| [appearance.h](../src/appearance.h) | 8 | 9 | 140 | 6 |
| [bridge.h](../src/bridge.h) | 0 | 0 | 84 | 84 |
| [canvas.h](../src/canvas.h) | 26 | 18 | 245 | 34 |
| [controls.h](../src/controls.h) | 40 | 34 | 700 | 67 |
| [counter_ids.h](../src/counter_ids.h) | 4 | 4 | 77 | 14 |
| [device_info.h](../src/device_info.h) | 14 | 12 | 301 | 47 |
| [group.h](../src/group.h) | 7 | 6 | 38 | 15 |
| [hardware.h](../src/hardware.h) | 14 | 14 | 139 | 53 |
| [host.c](../src/host.c) | 22 | 15 | 212 | 124 |
| [io.h](../src/io.h) | 7 | 8 | 179 | 28 |
| [other.h](../src/other.h) | 5 | 5 | 185 | 52 |
| [pages.h](../src/pages.h) | 43 | 32 | 420 | 21 |
| [perf_v2.h](../src/perf_v2.h) | 5 | 5 | 237 | 56 |
| [performance.h](../src/performance.h) | 21 | 20 | 221 | 46 |
| [platform.h](../src/platform.h) | 6 | 6 | 137 | 37 |
| [raw.h](../src/raw.h) | 13 | 14 | 362 | 86 |
| [reduce.h](../src/reduce.h) | 12 | 11 | 243 | 52 |
| [sampling.h](../src/sampling.h) | 31 | 32 | 736 | 75 |
| [self.h](../src/self.h) | 23 | 18 | 298 | 62 |
| [tasks.h](../src/tasks.h) | 24 | 22 | 454 | 61 |
| [window.h](../src/window.h) | 16 | 17 | 724 | 13 |
| **Total** | **341** | **302** | **6,132** | **1,033** |

### Verification

Windows x64 with Goose v2026.4, runtime `dce889723a23`. The tested production EXE is 819,712 bytes. SHA-256 of this local build is `af60768ddaaeeb7b69a0ae44f0310c41df8c70e1e9e1d3030a226bc57a9beb2b`. Relinking can change the file hash. The stable v1.0.0 release and tag are unchanged.

| Check | Result |
| --- | --- |
| Build and QA | Production, QA, diagnostic and benchmark variants compiled. Smoke, four embedded license texts, 8,192 long names with out-of-order removal and 1,013 assertions passed. |
| Routing | 212,992 key cases and 45,760 clicks matched the reference across all 42 routes. |
| Fixture parity | All 33 Phase 22 signatures matched. These cover 24 hardware panels, seven process replays, the grid and the sensor replay. The sensor replay also checks 9 scenarios × 10 fields against a numeric oracle. |
| Rendering | Six 976 × 600 demo BMPs matched the retained Phase 14 fixtures byte for byte. The thermal image matched from pixel row 60 down. The first 60 rows include live readings. Carbon Classic and Carbon temperature behavior have separate QA checks. |
| Safety | Clang AddressSanitizer and UndefinedBehaviorSanitizer completed the names, panels, sensor replay, grid and process replay drivers without diagnostics. The generated translation unit and host were both instrumented. |
| Runtime boundary | The direct-call audit found zero forbidden paths from 19 imports and five native roots. It covers the trace callback, reader, traffic detachment, window enumeration and default heap walk. Indirect Windows dispatch and callback lifetimes still require review. |
| Stability | 40 cycles through 13 tabs, mini mode, scrolling and Escape finished with no resource flags. The final observation was 15 GDI objects and 310 handles. This exercise checks lifecycle stability. |

### Live readings

[The comparison tool](../tests/sensor_compare.c) alternates acquisition order. One run paired the registry reader with Perflib V2. The control paired two registry reads. Each run had 30 pairs and 18 thermal requests, with zero unmatched instances. Mean absolute differences from these separately timed reads were as follows.

| Reading | Registry vs. Perflib | Registry vs. registry |
| --- | ---: | ---: |
| Core load, percentage points | 0.1827 | 0.1986 |
| GPU load, percentage points | 0.0791 | 0.0646 |
| Disk load, percentage points | 0.1594 | 0.1431 |
| Read speed, MiB/s | 0.000004 | 0.000004 |
| Write speed, MiB/s | 0.012063 | 0.000612 |
| Shared and dedicated GPU memory, MiB | 0 | 0 |
| CPU frequency, MHz | 0 | 0 |
| ACPI estimate, °C | 0 | 0 |

The largest write-speed difference was 0.173 MiB/s in the paired provider run. Both readers share a publisher. The replay covers identical inputs separately. These tests support consistency on the available machine. They cannot calibrate the ACPI zone against CPU package temperature or cover every firmware, GPU, battery and driver combination.

The end-task and trim checks operate on disposable children or synthetic records. Denials, stale identities, prompts, failed measurements, cancellation and partial progress are exercised without modifying real services or startup settings. ETW rollover is tested with synthetic counters. A live elevated trace, UAC approval, system-wide trim and destructive operations on unrelated applications were outside this run.

### Reproduce

Use the toolchain in [BUILD.md](../BUILD.md) from the repository root. The [Goose reference](https://github.com/aardappel/goose/blob/master/docs/reference.md) describes the C interface. Use the matching local manual when checking ownership, layout, runtime initialization and callbacks for the pinned compiler.

```powershell
.\build.ps1 -Tests -HeapProfile
.\scripts\verify.ps1 -Full
.\scripts\check-boundary.ps1
.\scripts\check-routing.ps1
.\scripts\check-parity.ps1
.\scripts\check-memory.ps1
.\build\sensor_compare.exe 30
.\build\sensor_compare.exe 30 --control
```

The live comparison requires the providers and registration schema supported by this driver. Run `build\stability.exe` with its working directory set to a separate copy of the EXE, default configuration and themes. The BMP comparison used retained local fixtures. The portable package was extracted, checked against its source files and run with the smoke driver.

### Follow-up

The architecture still has work on the C side. The main candidates are command and prompt sequencing in [controls.h](../src/controls.h), app-specific messages in [tasks.h](../src/tasks.h), local counter selection, thermal label formatting and the per-panel acquisition switch. Keep final handle checks, GDI and OS callbacks native. Preserve the deterministic fixtures before starting a separate resource comparison against v1.0.0.
