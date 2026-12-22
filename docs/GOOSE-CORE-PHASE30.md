# Goose Core · Phase 30

[Design](GOOSE-CORE.md) · [Phase 22 benchmarks](GOOSE-CORE-PHASE22.md) · [Stable release](https://github.com/hllstr/taskmgr-plus-plus/releases/tag/v1.0.0)

Phases 23–30 moved more application decisions into Goose and checked the Windows boundary. This is still **2.0.0-experimental**. Performance tuning and a new comparison against v1.0.0 are deferred. The Phase 22 CPU and RAM results apply only to that build.

## Changes

| Phase | Behavior and ownership |
| --- | --- |
| 23 | [Input routing](../src/session.goose) attaches data to each route. Keyboard and pointer paths return the same kind of decision. The host reads the payload for the selected case. |
| 24 | [Named pages](../src/pages.goose) and [operations](../src/operations.goose) describe tab changes, commands and target checks. The tab switch rejects unknown IDs. |
| 25 | [Dialog transitions](../src/session.goose) check the pending command before accepting a confirmation. Closing a dialog clears the pending decision. Text transfers respect buffer lengths and UTF-16 boundaries. |
| 26 | [Task review](../src/review.goose) uses named states and counts. Unknown results count as failures. [Reduction steps](../src/actions.goose) distinguish progress, cancellation and completion. Process exit can clear the waiting UI. A timeout never authorizes force. |
| 27 | [Inventory](../src/inventory.goose) and [accounting](../src/model.goose) separate identity, sample source and valid baselines. Each process now carries an extra 64-bit timestamp for its most recent successful I/O reading. |
| 28 | [Sensor logic](../src/sensors.goose) decides which counters need a matching instance. A missing baseline, a bad clock, a reset and an invalid observation are distinct outcomes. The host parses provider buffers and locates matching UTF-16 names. |
| 29 | [Statistics](../src/statistics.goose) classifies pages after the native heap walk. [Report state](../src/reports.goose) represents summary, memory map and other private as exclusive views. Sorting an existing map preserves its snapshot. |
| 30 | [Boundary](../scripts/check-boundary.ps1), [routing](../scripts/check-routing.ps1) and [fixture](../scripts/check-parity.ps1) checks cover native call paths, input behavior and deterministic output. |

One result intentionally changed. When one I/O reading is missing, the UI shows an unavailable rate for that interval. The next valid delta uses the time since the last successful I/O reading. Previously the denominator could cover only the latest CPU interval and overstate the rate.

## Lifetime and safety review

The implementation follows the [Goose language reference](https://github.com/aardappel/goose/blob/master/docs/reference.md) and the installed v2026.4 manual for enum matching, borrowed slices and runtime initialization.

- The UI thread initializes Goose and calls exports. The ETW worker validates record lengths, updates native counters under a lock and never calls Goose. Window messages and operations that may dispatch messages stay in the Windows host.
- Windows owns the provider data format. The host checks offsets and lengths, owns open handles and storage, and supplies borrowed slices for synchronous use. [ABI assertions](../src/bridge.h) check shared field sizes and offsets. A numeric address or a heap handle hint is never a Goose pointer.
- The host rechecks process identity before acting. UAC, service calls, window lifetime and final decisions based on live handles remain native. Goose supplies the requested action and review state.
- [Heap walking](../src/other.h) stays native inside the default heap lock. A failed walk invalidates partial allocation totals. Each page still has one category. Address comparisons use bounded differences. Overlapping blocks suppress unreliable byte totals.
- The Clang check found **0 forbidden direct paths** across 56 imports, 232 exports and three extra roots covering ETW and the locked heap walk. An isolated test copy detected both deliberately added edges, one into Goose and one into HeapAlloc. The check covers direct calls and selected allocation APIs. It cannot prove the absence of indirect reentry, stale pointers or every allocation.

## Local verification

Windows x64, Goose v2026.4 (runtime `dce889723a23`). Production sources are at [2518f78](https://github.com/hllstr/taskmgr-plus-plus/commit/2518f78). The local executable is 736,768 bytes. Its SHA-256 is `769ff5d72c4931571e0fe4c3f8726af9f031e1ac5ccd567df2561712b651973b`.

| Check | Observed result |
| --- | --- |
| Build and integration | Goose check, production and QA builds, embedded licenses, startup, long names and 963 assertions passed. |
| Routing | 212,992 keyboard inputs and 45,760 clicks across 13 tabs matched the frozen routing logic from 67077ac. All 42 prior route kinds were reached. Both sides share navigation helpers. |
| Output parity | All 24 panel, 7 process replay, 1 grid and 1 sensor signatures matched Phase 22. The sensor driver checks 9 cases × 10 fields. |
| Memory diagnostics | AddressSanitizer and UndefinedBehaviorSanitizer reported no errors in the names, panels, sensor replay, grid and process replay drivers. Those drivers cover both host and generated code. |
| Window stability | 40 cycles through all 13 tabs, mini mode, scrolling and Escape completed with zero handle or GDI resource warnings and a clean exit. |
| Rendering | Six demo bitmaps matched the stored Phase 14 fixtures byte for byte. The thermal demo differed only in the header (pixel rows 20–56). The simulated graph and detail rows matched. |

The process tests used disposable child processes. Real elevation, changes to live services and system-wide memory reduction were outside this run.

### Live sensor comparison

[The comparison driver](../tests/sensor_compare.c) alternates read order and uses the same publisher for both decoders. The control reads the registry twice. Both runs collected 30 paired samples, with 18 thermal requests each. Neither run had unmatched instances. The mean absolute differences below reflect separately timed reads on one machine.

| Measurement | Registry vs. Perflib | Registry vs. registry |
| --- | ---: | ---: |
| Per-core utilization, percentage points | 0.1041 | 0.2743 |
| GPU utilization, percentage points | 0.0702 | 0.0406 |
| Disk utilization, percentage points | 0.2059 | 0.1654 |
| Frequency, MHz | 0 | 0 |
| ACPI temperature, °C | 0 | 0 |

These comparisons check consistency between Windows sources. Both can agree while reporting an ACPI zone that differs from the CPU package temperature. There was no independent hardware reference.

### Source composition

Counting Git blob bytes under `src/` for `.goose`, `.c` and `.h` only, Goose rose from 50.03% to **51.45%**. Goose accounts for 254,356 bytes and C plus headers for 240,031 bytes. Both grew, including native checks and tagged payload handling. These counts exclude generated code, fixtures and documentation. They do not measure runtime cost or safety.

## Reproduce

Use the pinned Windows toolchain in [BUILD.md](../BUILD.md) from the repository root. The routing script stages copies under `build/routing` so the interpreter can omit unrelated native entry points. The fixture check compares digests and ignores timing columns.

```powershell
.\build.ps1 -Tests -HeapProfile
.\scripts\verify.ps1 -Full
.\scripts\check-routing.ps1
.\scripts\check-boundary.ps1
.\scripts\check-parity.ps1
.\scripts\check-memory.ps1
.\build\sensor_compare.exe 30
.\build\sensor_compare.exe 30 --control
```

Run `stability.exe` from a separate directory containing the experimental EXE and a fresh copy of the default configuration and themes. It drives its own hidden test window. Provider availability and live sample differences vary by machine.
