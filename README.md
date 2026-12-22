<h1 align="center"><img src="docs/images/taskmgr.png" width="36" height="36" alt=""> Taskmgr++</h1>

> **Experimental branch · Goose Core**
> This branch builds `2.0.0-experimental`. [Design](docs/GOOSE-CORE.md) · [Phase 43 audit](docs/GOOSE-CORE-PHASE43.md) · [Phase 30 safety checks](docs/GOOSE-CORE-PHASE30.md) · [Phase 22 benchmarks](docs/GOOSE-CORE-PHASE22.md) · [Stable v1.0.0](https://github.com/hllstr/taskmgr-plus-plus/releases/tag/v1.0.0)

<p align="center">
  <a href="https://github.com/hllstr/taskmgr-plus-plus/releases/latest"><img src="https://img.shields.io/github/v/release/hllstr/taskmgr-plus-plus?style=flat-square&amp;labelColor=303740&amp;label=release&amp;color=157051" alt="Latest release"></a>
  <a href="https://github.com/hllstr/taskmgr-plus-plus/actions/workflows/windows.yml"><img src="https://img.shields.io/github/actions/workflow/status/hllstr/taskmgr-plus-plus/windows.yml?style=flat-square&amp;labelColor=303740&amp;label=build&amp;branch=main" alt="Windows build on main"></a>
  <a href="https://github.com/hllstr/taskmgr-plus-plus/releases"><img src="https://img.shields.io/github/downloads/hllstr/taskmgr-plus-plus/total?style=flat-square&amp;labelColor=303740&amp;label=downloads&amp;color=315F80" alt="Downloads across all release assets"></a>
  <a href="#get-started"><img src="docs/badges/platform.svg" alt="Platform Windows x64"></a>
  <a href="LICENSE"><img src="docs/badges/license.svg" alt="License GPL-3.0-only"></a>
</p>

<p align="center">
  <strong>A keyboard-first process and hardware monitor for Windows x64.</strong><br>
  A terminal-style interface in its own native window. Created by <strong>hllstr</strong>.
</p>

<p align="center">
  <a href="#get-started">Get started</a> ·
  <a href="#shortcuts">Shortcuts</a> ·
  <a href="#resource-use">Resource use</a> ·
  <a href="BUILD.md">Build</a> ·
  <a href="docs/USER-GUIDE.md">User guide</a>
</p>

![Taskmgr++ in Carbon showing CPU, memory, GPU, disk, network, battery, thermal and system history](docs/images/performance.png)

<p align="center"><sub>Carbon theme · 60 seconds of history · Screenshots use demo data</sub></p>

## Get started

1. Open [**Releases**](https://github.com/hllstr/taskmgr-plus-plus/releases) and download **`TaskmgrPP-1.0.0-win64.zip`**.
2. Extract the archive into a writable folder and run **`Taskmgr++.exe`**.
3. Press <kbd>Ctrl</kbd> + <kbd>K</kbd> to find a command, or <kbd>F1</kbd> for help.

The EXE runs on its own, with no installer, terminal or separate runtime to install. Keep the adjacent `config.ini` and `themes` folder to customize it. Windows Task Manager and its shortcut stay available.

**Before running** · The binary is unsigned. Compare the ZIP's SHA-256 with the value in `TaskmgrPP-1.0.0-SHA256.txt` from the same release.

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\TaskmgrPP-1.0.0-win64.zip
```

## Find the process behind a spike

In **Processes**, click **CPU**, [**Memory**](docs/images/sorted.png), **Disk**, **Network** or **GPU** to rank individual processes across all categories. Click again to reverse the order. Press <kbd>F6</kbd> to hold rows in place while readings update.

Click **Name** to restore the three categories and your expanded app groups. Right-click a group to act on its members. **End process tree** also includes descendants with different names.

| Processes | Thermal |
| :---: | :---: |
| [![Grouped processes, live resource columns and heatmap](docs/images/processes.png)](docs/images/processes.png) | [![CPU temperature history with separate warning and critical ranges](docs/images/temperature.png)](docs/images/temperature.png) |
| Follow a group or mark individual processes. | Read the trend and check the sensor source. |

- **End task** asks the app to close and lets it handle unsaved work. A timeout never forces it to quit. Force kill requires confirmation and can discard unsaved changes.
- The **Memory** readout in the top bar shows system RAM in use and its percentage, even in Mini Mode.
- **Performance** shows eight panels with drill-down views. `ACPI ~` marks a temperature estimate. Unsupported readings stay `N/A`.
- **Reduce memory** lets you review eligible processes before trimming their working sets. Pages may return as apps use them again.
- **Statistics** breaks down Taskmgr++'s own memory. Open **Other private** or **Memory map** to inspect a snapshot.
- **Mini Mode** keeps the main readings visible in a compact strip. Switch between Carbon, Carbon Classic and Slate in **Settings**.

## Shortcuts

| Key | Action | Key | Action |
| --- | --- | --- | --- |
| <kbd>F3</kbd> | Find a name or PID | <kbd>Tab</kbd> | Next page |
| <kbd>F6</kbd> | Freeze or resume sorting | <kbd>Space</kbd> | Mark a process |
| <kbd>F8</kbd> | Toggle Mini Mode | <kbd>Ctrl</kbd> + <kbd>R</kbd> | Review memory trimming |
| <kbd>F9</kbd> | End task | <kbd>Shift</kbd> + <kbd>F9</kbd> | Review a forced stop |

With a group selected, F9 targets that group. On an individual row, existing marks take priority and open a review.

## Resource use

For the experimental build, see [Goose Core benchmarks](docs/GOOSE-CORE-PHASE22.md). The figures below cover one local run of **v1.0.0** on Windows 10 x64, build 19044, with four logical processors and a 122 × 30 grid.

| Measurement | Result |
| --- | ---: |
| Standalone EXE | 365.5 KiB |
| Private working set | 2.699–2.965 MiB |
| Total working set, including shareable pages | 12.38–12.64 MiB |
| Average CPU, idle for 60 seconds | 0.033% |
| Average CPU, simulated scrolling for 30 seconds | 0.560% |

Memory figures cover eight samples during 40 navigation cycles in a hidden release window. CPU figures come from a separate benchmark with offscreen scrolling. They exclude desktop composition. Results vary with hardware, process count and workload. [Test methods](BUILD.md#test-targets) · [Full test results](docs/TEST-RESULTS.md)

## Build and contribute

Goose plans [frame updates](src/application.goose) and manages the [process inventory](src/inventory.goose), [row model](src/model.goose), [view order](src/view.goose), [task states](src/actions.goose), [monitoring](src/monitor.goose), [Performance panels](src/details.goose), [memory accounting](src/statistics.goose), [input](src/interaction.goose) [grid updates](src/grid.goose), [page composition](src/composition.goose) and [text and symbol runs](src/raster.goose). The [C host](src/host.c) owns Windows API access, native resources and the remaining page and action handlers. Both compile into one EXE.

Install [Goose v2026.4](https://github.com/aardappel/goose/releases/tag/v2026.4) and [LLVM-MinGW 20261215 UCRT x64](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215). With both tools on your PATH, run these commands in PowerShell from the repository root.

```powershell
.\build.ps1
.\build\Taskmgr++.exe
```

[Build and test guide](BUILD.md) · [Contributing](CONTRIBUTING.md) · [Security reports](SECURITY.md) · [Changelog](CHANGELOG.md)

## License

Copyright © 2026 hllstr and contributors. Taskmgr++ is free software under the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`), without warranty. See [third-party notices](THIRD_PARTY.md) or open **About → Licenses** in the app.

---

<p align="center">
  <strong>Taskmgr++</strong><br>
  Designed and developed by <strong>hllstr</strong><br>
  <sub>Built with Goose, C and Win32 · GPL-3.0-only</sub>
</p>
