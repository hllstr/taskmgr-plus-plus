# Taskmgr++ v1.0.0 test results

GPL-3.0-only · Windows 10 x64 build 19044 · Carbon · 122 × 30 cells

**665 checks passed. No failures.** The unsigned Windows executable is 374,272 bytes (365.5 KiB). It credits **hllstr** in About and in the Windows file properties. It includes the GPL v3 license and the Goose, LLVM and MinGW-w64 runtime notices.

## Memory use

The stability test exercised a hidden window of the release build for 40 cycles over 36.45 seconds. The test sent 520 Tab presses, 80 F8 presses and 1,600 mouse wheel messages. The observer recorded eight samples and no resource warnings.

| Measurement | Minimum | Maximum | Final sample |
|---|---:|---:|---:|
| Private working set | 2.699 MiB | 2.965 MiB | 2.879 MiB |
| Total working set | 12.38 MiB | 12.64 MiB | 12.56 MiB |
| Private commit | 7.02 MiB | 7.34 MiB | 7.34 MiB |
| GDI objects | 15 | 15 | 15 |
| Handles | 407 | 411 | 408 |

The total working set includes shareable pages. Peaks between samples may have been higher. Process count, window size and hardware affect these measurements.

## CPU usage and scrolling

A separate benchmark measured process CPU time as a percentage of the capacity of four logical processors. Part of the idle phase overlapped the stability test. Part of the scrolling phase overlapped a repeat test. The scrolling benchmark used an offscreen GDI bitmap and excluded desktop composition and display latency.

| Scenario | Duration | Average CPU | Peak sampled CPU |
|---|---:|---:|---:|
| Idle | 60.00 seconds | 0.033% | 0.391% |
| Simulated scrolling | 30.00 seconds | 0.560% | 1.172% |

Across 870 scrolling frames, the 95th percentile for input processing and drawing was 3.416 ms. The maximum was 63.305 ms.

## Coverage and limitations

- Syntax checks, Clang static analysis and Goose compilation completed without findings.
- UI tests covered navigation, all 13 tabs, the eight Performance panels, Mini Mode, help, themes and the minimum window size. The tests checked developer and copyright credits at two window sizes and scrolled through all four documents in **About → Licenses**.
- Simulated data covered ascending and descending sorts across categories, group members, pins, search, zero readings and missing data. Tests checked the clickable areas for **Memory** and **Name**, group restoration and RAM formatting in narrow windows and Mini Mode.
- Memory tests covered **Statistics**, **Other private** and **Memory map**. The three-hour scheduler test used simulated time.
- The suite launched disposable Win32 applications to test close requests, exit signals, suspend and resume, forced stops and **Reduce memory**. A test dialog simulated a document save prompt.
- The suite modeled unresponsive applications, process families, access denial and elevation states. It did not exercise a real UAC prompt, change startup entries, control services or run privileged ETW tracing.
- ACPI temperatures are estimates. Firmware and drivers determine which readings are available. The [user guide](USER-GUIDE.md) explains how to interpret them.

These measurements come from one test machine. The README screenshots use demo data and played no part in the measurements.
