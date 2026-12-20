# Taskmgr++ v1.0.0 user guide

[Overview](../README.md) · [Test results](TEST-RESULTS.md) · [GPL v3](../LICENSE) · [Third-party notices](../THIRD_PARTY.md)

**Windows x64 · Goose + Win32 · Carbon**

Designed and developed by **hllstr**.

Extract the portable ZIP and run `Taskmgr++.exe`. The EXE opens its own window and can run on its own. Keep `config.ini` and the `themes` folder beside it to use custom settings and themes. **Ctrl+Shift+Esc** still opens Windows Task Manager.

[End task](#end-task) · [Reduce memory](#reduce-memory) · [Performance](#performance-panels) · [Statistics](#statistics-and-about) · [Settings](#settings-and-monitoring) · [Shortcuts](#keyboard-shortcuts)

## Quick start

- Check **Memory** in the top bar for system RAM in use and its percentage, such as `789 MB (10%)` or `1.1 GB (15%)`. The color follows the percentage. In narrow windows and Mini Mode, the parentheses may disappear to save space.
- Open **Processes** to browse by name. Press **F3** to search or **F6** to hold rows in place. Double-click a process to open **Properties**.
- Open **Performance** and select one of the eight panels. To refresh the open panel, press **F5**, click **Refresh**, or press **Ctrl+K** and search for *Refresh*.
- Press **F8** for Mini Mode. Press **F8** again or click **Expand** to return.
- Open **Statistics** to inspect Taskmgr++'s own RAM usage. Press **M** for the memory map or **O** for the **Other private** breakdown.
- In **About**, click **Licenses** or press **L** to read the GPL v3 license and third-party notices embedded in the EXE.
- Press **F1** for help. If text extends below the window, scroll with the mouse wheel, **PgUp** or **PgDn**. **Home** and **End** jump to the beginning and end of the text. In **Properties**, the up and down arrows still select actions.

Version 1.0.0 uses its own folder and `config.ini`. Earlier versions keep their settings and shortcuts.

## End task

Select a process in **Processes** or **Details** and press **F9**. To close a group, select its name in **Processes**. You can also right-click the row and choose **End task**.

- Taskmgr++ asks the application to close normally. While the application responds, the bottom bar shows the request status. **Esc** stops monitoring. It cannot recall a request already sent.
- If a save dialog appears, respond in the application. While the dialog disables the main window, Taskmgr++ waits without a countdown. Once the process exits, the indicator and follow-up options disappear. If you cancel the dialog and the main window becomes active again, Taskmgr++ stops monitoring and leaves the application running.
- If Windows reports that the application has stopped responding, or if the process has no window to close, Taskmgr++ may offer **Wait**, **Cancel** and **Force kill**. **Wait** resumes monitoring in the bottom bar. **Cancel** is the default and stops monitoring. The dialog keeps checking the target while open.
- Some applications keep running in the background after you close their windows. **Window closed** means the original window has closed or is hidden. Check **Details** for processes that are still running.
- **Shift+F9** goes straight to the confirmation for a forced stop. Check the process name and ID (PID) before confirming. A forced stop can discard unsaved changes.

### Group actions

| Right-click a group name | What happens |
|---|---|
| End task | Ask the application to close normally. If any processes without windows remain after the application window closes, check the count in the bottom bar. |
| Force kill group | Review the group members and confirm a forced stop. |
| End process tree | Review the parent and its descendants, including those with different names, and confirm a forced stop. |
| Reduce memory for group | Review the group members eligible for memory trimming. |
| Mark all processes | Add group members to the marked list and keep existing marks. |

Taskmgr++ records group membership when you open the menu or press the shortcut. This includes members hidden in a collapsed group. Other processes with the same name and new members that appear later stay outside the selection. **End process tree** uses the parent and descendant relationships at the time Taskmgr++ prepares the confirmation list.

On a group row, **F9** and **Shift+F9** always apply to that group. On an individual row, both shortcuts open a review of the marked processes if any are marked. Press **Space** on an individual row to add or remove a mark. To target only that process, right-click its row and choose **End task**.

### Access and results

When all targets exit, the bottom bar shows the count. For access errors or protected processes, a dialog lists the name, PID and status of each target.

| Status | Meaning |
|---|---|
| Exited | The process has ended. |
| Pending | Taskmgr++ is waiting for Windows to confirm the exit. |
| Unavailable | Taskmgr++ can no longer match the target to the original process. |
| Failed | The operation returned an error. |
| Protected | Taskmgr++ blocked the operation to protect a critical process, a protected process or its own running instance. |

If Windows returns **Access denied** and Taskmgr++ is running without administrator privileges, choose **Run as administrator…**. After you approve the User Account Control (UAC) prompt, the new window checks the PID and process creation time before asking you to confirm again. If the original creation time was unavailable, select the process yourself in the new window. Administrator privileges do not override every restriction.

## Reduce memory

Press **Ctrl+R** in the main window, open **Performance → Memory → Reduce memory**, or press **Ctrl+K** and search for *Reduce memory*. Opening the review leaves all processes unchanged.

### Choose which processes to review

| Scope | How to open the review |
|---|---|
| One process | Right-click a process in **Processes** or **Details** and choose **Reduce memory for this process**. |
| One group | Right-click the group name in **Processes** and choose **Reduce memory for group**. |
| Marked processes | Mark individual processes with **Space**, right-click a process and choose **Reduce memory for marked**. |
| All eligible processes | Press **Ctrl+R**. This ignores table filters and marks. |

1. Review the names, PIDs and total working sets recorded when the list opened. The largest working sets appear first. All eligible targets in the chosen scope start selected.
2. Use **Clear selection** to start over. Click a row or press **Space** to toggle it. **Home** returns to the top.
3. **Cancel** is selected by default. To run the operation once, click **Reduce memory** or select that action with the arrow keys and press **Enter**. Press **Esc** to cancel before it starts. During a run, **Stop** or **Esc** cancels the remaining requests. Processes already handled keep running.

The bottom of the Memory panel shows the most recent before and after readings and the change in MiB.

| Result | Meaning |
|---|---|
| Trimmed | Windows accepted the request. |
| Skipped | The process exited, its identity changed, access was insufficient, or an exclusion applied. |
| Failed | The Windows API returned an error. |
| Remaining | Taskmgr++ has yet to try these requests. |

### Interpret the results

- **Available RAM** measures memory available for reuse across the system. Other activity affects this reading. Windows already counts standby pages in [available physical memory](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/ns-sysinfoapi-memorystatusex).
- **Working sets** is the sum of the working sets of processes with valid samples both before and after trimming. A shared page can count more than once, so a drop in this figure may differ from the increase in available RAM. The **Memory** column in **Processes** prefers the private working set, which can also give a different result.
- Taskmgr++ calls [EmptyWorkingSet](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-emptyworkingset) to ask Windows to release eligible pages. The target application keeps its virtual memory allocations. Windows can [bring pages back into memory](https://learn.microsoft.com/en-us/windows/win32/memory/working-set) when needed. The effect can be temporary, and the next access may be slower.
- Use this feature when needed, for example on an application that has been idle for a long time. Taskmgr++ does not schedule cleanups, trim the system cache, empty the standby list, request elevation automatically or install additional software.

### Which processes qualify?

Taskmgr++ considers only processes in the same user account and session. It excludes itself, critical and protected processes, executables in the Windows directory, the process that owns the foreground window at the time of the check, and any process it cannot verify.

When Taskmgr++ is in front, the application you just used may appear in the list. Clear its checkbox if you want to keep it responsive. Taskmgr++ never adds targets during a run. It checks each PID and creation time again immediately before acting.

## CPU temperature colors

In Carbon, the top bar shows a temperature beside the CPU percentage, including in Mini Mode. The percentage color follows CPU load. The color of **ACPI ~** follows the estimated CPU temperature, rounded to the whole degree shown on screen.

| Estimated temperature | Color | Status |
|---|---|---|
| Below 70 °C | Green | Good |
| 70–89 °C | Yellow | Warning |
| 90 °C and above | Red | Critical |

Each bar in the Thermal graph keeps the color of its sample. The minimum and maximum readings have their own colors. Wide windows show a legend above the graph. The same thresholds apply to Block, Braille and ASCII graphs. Unavailable readings and ACPI zones that Taskmgr++ cannot identify as a CPU source stay neutral. Carbon Classic keeps its monochrome appearance.

These thresholds help you read the graph. The hardware manufacturer sets the device's thermal limits. Taskmgr++ leaves power and cooling settings unchanged.

## CPU temperature estimates

On the ThinkPad X270, **ACPI ~52°C** means Windows reports about 52 °C for thermal zone THM0. Taskmgr++ uses that firmware reading to estimate the temperature near the CPU. It does not derive temperature from CPU load. Direct readings for the CPU package and individual cores are unavailable. The **~** marks an estimate.

- The **top bar** shows the estimate beside CPU usage, including in Mini Mode. Narrow windows shorten the ACPI label to **~**.
- **Performance → CPU** shows the estimate beside the frequency. **System activity** lists uptime and the temperature source.
- **Performance → Thermal** shows the graph, zone name and observed range since launch.
- **System info** shows the estimate and the full zone name.

The estimate and the ACPI graph use the same sample. If a sample is missing, the estimate returns to **N/A** until the zone reports again. On other device families, the name THM0 alone cannot establish that a zone measures CPU temperature. Taskmgr++ can use a zone whose name explicitly identifies the CPU.

Taskmgr++ also requests the GPU temperature from the installed Windows graphics driver. Devices that do not report it show **N/A**. This includes the Intel HD 520 with the WDDM 2.1 driver on the test laptop. Running this version requires no additional driver or application.

## Performance panels

Open **Performance** and click one of the eight panels, or use the arrow keys and press **Enter**. In a detail view, click a panel name above the graph or press **←** or **→** to switch panels. Press **Esc** or click **Overview** to return.

In narrow windows, paired readings stack in a single column. Use the mouse wheel, scrollbar, **↑**, **↓**, **PgUp**, **PgDn**, **Home** or **End** to reach hidden rows. **F5** requests fresh device information for the open panel. Live sensors and graphs follow the application's refresh schedule.

| Panel | What you can inspect |
|---|---|
| CPU | Load per logical processor, average load per physical core, frequency, L1–L3 caches, virtualization, and process, thread and handle counts. |
| Memory | Installed, used and available RAM, cache, current and peak commit, commit limit, paged and nonpaged pools, slots, module speeds and types. |
| GPU | Load per engine, dedicated and shared memory use, the primary adapter's memory limits, driver version and date, resolution and refresh rate. |
| Disk | Activity and read/write rates per disk, queue length, response time and operations per second when available, model, bus, TRIM, capacity and free space. |
| Network | Send and receive rates, link speed, byte and packet totals, errors, dropped packets, MTU and local IP addresses for each active adapter. |
| Battery | Status of each battery, remaining charge, full charge and design capacities, their ratio, voltage, power, chemistry and cycle count. |
| Thermal | Each ACPI zone's temperature and observed range since launch, plus the GPU temperature if the driver reports it. |
| System | Windows version and build, uptime, process, thread and handle counts, device model, BIOS and sensor sources. |

**Check screenshots before sharing.** The Network panel can show local IPv4 and IPv6 addresses. Taskmgr++ reads device information locally without installing drivers.

**N/A** means the reading is unavailable. Some values require two samples. Others depend on the device or driver. Disk response time also shows **N/A** when there are no transfers. See the [test report](TEST-RESULTS.md) for coverage and limitations.

## Sensor data sources

On Windows 10 x64 build 19044, Taskmgr++ first tries to identify counters from local registration data. This avoids asking Windows for the complete list of counter names. The lookup leaves the registry unchanged and does not save counter IDs to disk.

Open **About** to see which reader is active.

| Source | How it works |
|---|---|
| **PerfLib V2 + PerfDisk** | Reads per-core CPU load, frequency, GPU load and VRAM directly through PerfLib V2. ACPI zones use a separate query. Disk data comes from PerfDisk. |
| **Direct / local IDs** | Uses local IDs and the registry reader for all sensors, as in version 0.3.2. |
| **Direct / dictionary** | Looks up IDs in the full counter dictionary, for example on other Windows builds. |
| **PDH fallback** | Uses Performance Data Helper if a direct query is unavailable or incompatible. |

All readers follow the same display schedule. If the active reader fails, Taskmgr++ holds the last value while the fallback reader collects its first samples. Rate calculations resume once two compatible samples are available.

To inspect heap usage in the standard EXE, open **Statistics** and press **O**. Only the separate profiling builds trace allocations by stage.

## Statistics and About

Choose **Statistics** in the sidebar or through **Ctrl+K**. The main panel measures the running instance of Taskmgr++ identified by the displayed PID. The top bar still covers the entire computer.

| Reading | What it measures |
|---|---|
| Private RAM | Resident pages private to Taskmgr++. The percentage is the share of Total RAM. The color changes from green to yellow at 5 MB and to red at 6 MB. |
| Shareable RAM | Resident pages that can be shared, including library code. The percentage is the share of Total RAM. Some pages may currently be used by only one process. |
| Total RAM | Private RAM plus Shareable RAM from a single snapshot. Rounding each value separately can produce a difference of 0.01 MiB. |
| Private commit | Private virtual memory that Windows has committed. This can include data outside physical RAM. Do not add it to Total RAM. |
| Private RAM 60 s | Average and peak of the available samples from the last 60 seconds. The scale starts at 5 MB (about 4.8 MiB) and expands as needed. Gaps mark periods without samples. |
| Process activity | CPU usage and CPU time, GPU usage, threads, handles, GDI and USER objects, I/O read and write rates, and page faults since launch. I/O can include devices. GPU usage shows N/A until Windows reports it. |

**1 MiB equals 1,048,576 bytes.** A decimal MB equals 1,000,000 bytes. Windows tracks the peak on the Total RAM card from the time the process starts. The panel takes a sample roughly once a second while active. It may sample less often in the background. RAM page checks stop when you switch tabs, enter Mini Mode or minimize the window.

**Private RAM by use** breaks down process data, tables and text, application history, the two display grids, sensor buffers, private pages of the EXE and libraries, the UI thread stack, and **Other private**.

Taskmgr++ assigns a buffer name only to pages that fall entirely within a known allocation. Several small objects can share a page. Unattributed memory includes heap pages, mixed allocations and some Windows allocations. The figures count resident pages, so untouched buffer capacity does not count.

### Inside Other private

In **Statistics**, click **Other private ›** or press **O**. Taskmgr++ takes a fresh snapshot and holds it until you press **F5**. It may differ from the preceding live view. **Of Other** gives the share of Other private. **Of private** gives the share of all private RAM used by Taskmgr++. Press **Esc** or **O** to return. **Ctrl+C** copies a plain-text summary.

The first four rows cover the portion of the default heap that falls under Other private. Libraries can also allocate memory on that heap. The table measures **resident pages** and counts each page once.

| Category | How to read it |
|---|---|
| Busy blocks | Windows reports blocks in use and no free blocks on the page. |
| Mixed blocks | The page contains both busy and free blocks. |
| Free blocks | Windows reports free blocks and no busy blocks. The space is reusable and was still resident at the time of the snapshot. |
| Heap structure | Pages in a heap region with no matching block details. |
| Buffer edges | The beginning or end of an application buffer shares a page with other allocations or unused space. |
| Other heaps \* | An estimate based on matching allocation base addresses to other heap handles. |
| Worker stacks \* | An estimate based on read/write ranges above guard pages. |
| Mapped pages | Private pages inside memory mappings. |
| Sampler | The QueryWorkingSet buffer visible during measurement. |
| Unclassified | Pages that Taskmgr++ cannot identify reliably. |

Below the table, **Default heap** breaks down the **bytes** already counted in the first four rows. **Busy** and **Free** sum the portions of block data that overlap those pages. **Remainder** includes heap bookkeeping, alignment and space outside block data. The size bands for busy blocks are under 1 KiB, 1 KiB to under 16 KiB, and 16 KiB or more. These figures cannot identify the feature or function that owns each allocation. Rounding can change the displayed sum by 0.1 KiB.

Taskmgr++ inspects only block metadata on its own default heap through [HeapWalk](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapwalk) and [PROCESS_HEAP_ENTRY](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-process_heap_entry). Windows briefly locks the heap during inspection. If the walk is incomplete, affected rows show **N/A** and unmatched pages stay **Unclassified**. Taskmgr++ hides the byte breakdown if block ranges overlap. It uses [additional heap handles](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-getprocessheaps) only as numeric hints. This view neither releases memory nor reads allocation contents.

### Statistics and About controls

| Key | Action |
|---|---|
| O in Statistics | Inspect Other private or return to the live summary. |
| M in Statistics | Open **Memory map** or return to the live summary. The map holds a snapshot so rows stay in place while you read. |
| S in Memory map | Switch between sorting by private RAM and total RAM, largest first. |
| F5 | Take a new snapshot. Memory map keeps your scroll position when possible. |
| Ctrl+C | Copy the visible summary. In Memory map, copy the entire table as tab-separated text with DLL names and no paths. |
| Enter | Switch between Statistics and About. |
| L in About | Open **Licenses**. Choose Taskmgr++, Goose, LLVM or MinGW-w64 and press Enter. Scroll with the mouse wheel, PgUp or PgDn. Esc closes the reader. |
| Esc in Memory map or Other private | Return to Statistics. |
| Mouse wheel, ↑, ↓, PgUp, PgDn, Home, End | Scroll the list or reach lower sections in a small window. |

**About** lists the developer **hllstr**, app version, Windows build, theme and font, PID, process and sensor data sources, optional tracing status and refresh interval. The EXE includes the Taskmgr++ license and all three third-party notices. The portable package also includes `LICENSE` and the `licenses` folder.

### How Taskmgr++ measures RAM

Taskmgr++ uses [QueryWorkingSet](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-queryworkingset) and the [Shared bit](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-psapi_working_set_block) to separate private pages from shareable ones. [VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery) helps identify EXE and DLL pages. [PROCESS_MEMORY_COUNTERS_EX](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters_ex) supplies private commit, peak working set and page faults. Taskmgr++ lists up to 183 modules individually and combines the rest to preserve the total.

## Hardware monitoring

On supported Windows builds, Taskmgr++ requests the counters it needs through [PerfLib V2](https://learn.microsoft.com/en-us/windows/win32/perfctrs/using-the-perflib-functions-to-consume-counter-data). PhysicalDisk still uses [HKEY_PERFORMANCE_DATA](https://learn.microsoft.com/en-us/windows/win32/perfctrs/using-the-registry-functions-to-consume-counter-data). A fallback reader may use more RAM.

## Settings and monitoring

The defaults are Carbon, Auto typeface at 14 px, the process heatmap enabled, and a 60-second Block graph. Adjust each option separately in **Settings**. Choose **Save settings** to store your preferences in this version's folder.

### Sorting and process uptime

- In **Processes**, click **CPU**, **Memory**, **Disk**, **Network** or **GPU** to sort all processes by that reading, largest first. Every process gets its own row, including members of collapsed groups. Click again to reverse the order. Unavailable readings stay at the bottom. Pins remain visible without changing the ranking.
- Click **Name** to restore **Apps**, **Background processes** and **Windows processes**. Groups return to their previous expanded or collapsed state. Pinned processes return to the top of each category. Click **Name** again to reverse alphabetical order.
- **Auto freeze** holds the row order in Processes and Details when you select a row, navigate with the keyboard or scroll. **HOLD** appears below the table. Readings keep updating. Live sorting resumes after about 1.5 seconds without further input. Holding down the mouse button or leaving a menu open keeps the order locked. Once the menu closes, **Esc** releases HOLD. Click a column header to sort immediately.
- **F6** holds the order until you press it again. New processes wait for live sorting to resume. A row for a process that has exited can no longer receive actions. It may still say **Exited** after the temporary highlight disappears and until sorting resumes.
- **Uptime** in Details shows the time since Windows created a process. Click the column header to sort. Double-click a process to see its start time, uptime and CPU time in **Properties**. Processes with an unknown creation time show **N/A**.

### Process highlights

**Process highlights** marks changes between samples. The first scan establishes a baseline, so it leaves existing processes unmarked. Carbon Classic keeps its monochrome colors.

| Marker | Carbon color | Meaning |
|---|---|---|
| + | Green | A new process. Visible for about 3 seconds. |
| − | Red | A process in the current view has exited. Visible for about 3 seconds. |
| ! | Yellow | CPU or GPU load rose by at least 20 percentage points, or private RAM grew by at least 64 MiB between consecutive samples. Visible for about 2 seconds. |

The refresh cycle affects how long markers appear. A process that starts and exits between samples can go unnoticed. Taskmgr++ temporarily keeps up to 64 exit rows in memory for the current view. Changing pages, searching or sorting again clears them. These markers do not produce a log, spike list or notifications. Selection marks take priority.

### Adaptive refresh

| Window state with Adaptive refresh enabled | Main sampling interval |
|---|---|
| Active input | 250 ms |
| In front with no input for 5 seconds | 1 second |
| Another window in front | 2 seconds |
| Minimized | 5 seconds |

With Adaptive refresh off, the main interval is 250 ms, or 2 seconds when minimized. Slower sensors such as the battery keep their own schedules. With Adaptive refresh on, Taskmgr++ checks ACPI temperatures about every 5 seconds outside Performance and System info. Graphs may show gaps when samples are less frequent.

## Carbon appearance

Carbon uses bold headings and primary values. Different brightness levels distinguish regular text, captions and unavailable readings. A bright line marks the left edge of the selected row. **Performance** pairs colors with **Good**, **Warning** and **Critical** labels. The thresholds help you spot high load quickly. High utilization can be normal while an application is busy.

| Metric | Green | Yellow | Red |
|---|---|---|---|
| System CPU, RAM, GPU and disk activity | Below 70% | 70–89% | 90% and above |
| Remaining battery charge | Above 25% | 11–25% | 10% or less |
| CPU or GPU per process | 0.5% to under 25% | 25% to under 50% | 50% and above |
| Process RAM as a share of physical RAM | 1% to under 10% | 10% to under 25% | 25% and above |

- Graphs retain yellow and red highlights on historical samples. Network rates, ACPI zones without an identified CPU source and unavailable readings stay neutral. You can disable the process column heatmap. Values below its first threshold stay neutral.
- **Not responding**, **Error** and **Critical** appear in red. **Warning** events appear in yellow. Active states such as **Running** appear in green. Stopped services stay gray because they may simply be idle.
- Press **Ctrl+T** to cycle through Carbon, Carbon Classic (the original palette), Slate and any themes in the `themes` folder. The standalone EXE includes all built-in palettes.
- In the full window, press **Ctrl** with **+** or **−** to adjust the font from 12 to 22 px. **Ctrl+0** resets it to 14 px. Auto tries JetBrainsMono NFM, JetBrains Mono, Cascadia Mono, Consolas and Lucida Console in that order. Taskmgr++ uses installed fonts.
- Click **Settings → Typeface** to switch fonts. Click **Save settings** on the same page to keep the change after exit. Font size follows Windows DPI scaling.

## Keyboard shortcuts

1. Open **Processes**. Names start in A–Z order within each category. Click a group name to show its members. Click another column to sort individual processes, or **Name** to return to categories. Use **←** and **→** to scroll columns in a narrow window.
2. Press **F3** or **/**, type a name or PID and press **Enter**. **Esc** clears the filter. Right-click a process for commands or double-click for **Properties**.
3. Press **F6** to hold rows in place while readings update. Press it again to resume live sorting.
4. Open **Performance** and choose a panel for details. Press **Esc** to return. You can also click the readings in the top bar. **F8** toggles Mini Mode.
5. To change themes, open **Settings**, choose **Theme** and click **Save settings**. To make your own theme, copy an example INI file into the `themes` folder under a new name and edit its six-digit RGB colors. Taskmgr++ saves preferences only when you ask.

| Shortcut | Action |
|---|---|
| F1 | Open help |
| F8 | Toggle Mini Mode |
| Ctrl+R | Review eligible processes for Reduce memory |
| Ctrl+T | Try the next theme |
| Ctrl with +, − or 0 | Increase, decrease or reset font size |
| Ctrl+K | Find pages and commands |
| Tab / Shift+Tab | Switch pages |
| Ctrl+B | Collapse or expand the sidebar |
| Ctrl+N | Open a program or path |
| F5 | Refresh the current view |
| Space / Ctrl+click / Shift+click | Toggle a mark, select multiple processes or select a range |
| Shift+F10 | Open the context menu |
| F9 or Delete | Request End task for a group, marked processes or one process |
| Shift+F9 or Shift+Delete | Open the Force kill confirmation |
| `[` and `]` | Go to the previous or next page in Event log |
| Alt+F4 or F10 | Exit Taskmgr++ |

Drag an empty part of the title bar to move the window. Double-click there to maximize or restore it. Drag an edge or corner to resize. The actual sampling interval appears below the Processes and Details tables. Readings that depend on multiple samples take time to appear.

## Understanding the readings

- **Memory** in Processes uses the private working set when available. Until the counter is ready or if it fails, the column may show the total working set. **Details** shows the total working set and overall I/O. CPU usage is based on changes in processor time across all logical processors. Results may differ from Windows Task Manager.
- **App history** groups readings by executable name for the current Taskmgr++ session. **Peak RAM** is the highest sampled value for an individual process. History stays in memory and clears on exit.
- **Per-process disk and network rates** are optional. Open **Settings → Process disk / net** to start a temporary Event Tracing for Windows (ETW) session. If access is denied, Taskmgr++ offers a separate administrator window. Enable tracing manually in that window. Short-lived threads and lost events can affect throughput estimates. Exit normally to stop the session. The system graphs use different data sources.
- **GPU** uses Windows counters and primarily targets systems with one adapter. **Thermal** shows available ACPI zones. The CPU estimate uses a recognized ACPI zone. Unsupported GPU temperatures and per-process **Power usage** readings show **N/A**. Battery status and per-pack capacity depend on what Windows reports.
- **Network** lists TCP and UDP endpoints with their PIDs. **Event log** summarizes System and Application log entries, 50 per page. Right-click to filter entries or open Event Viewer.

## Process and Windows controls

- See [End task](#end-task) for group scope, administrator access and window monitoring. Every forced stop requires confirmation.
- **Suspend** pauses the threads that exist when you issue the command. Use **Resume** in the same Taskmgr++ instance. Suspending an application that holds shared resources can block other applications. Avoid forcibly closing Taskmgr++ while a process is suspended.
- **Restart** asks the application to close its window. If it exits within 15 seconds, Taskmgr++ starts the executable again without the original arguments. **Properties** may display sensitive command-line arguments. Review them before copying.
- **Startup** reads Run keys and common Startup folders. For Windows 10 entries with a recognized status, press **Enter** to review a change. To undo the change, press **Enter** on the same entry and confirm again. For unrecognized formats, Taskmgr++ opens Windows Startup Apps. Some packaged startup items may appear only in Windows Settings. Windows uses an internal status format that can change.
- **Services** offers Start, Stop and Restart in the context menu. Changes can affect related applications and services. Use these actions only on services you understand. Taskmgr++ does not automatically stop dependent services.
- Taskmgr++ starts with the privileges of the current account. **Open as administrator** opens a new window through UAC. Pending actions never run automatically in that window. Taskmgr++ installs no drivers, services or plugins.
- The Windows executable is unsigned. The source files and test report are available for inspection.

### Technical references

The x64 build first tries to capture a process snapshot with [NtQuerySystemInformation](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntquerysysteminformation). The internal [SYSTEM_PROCESS_INFORMATION](https://ntdoc.m417z.com/system_process_information) structure can vary between Windows versions. Taskmgr++ checks the data size and its own process identity. If either check fails, it falls back to Toolhelp. Process actions still verify their targets through process handles.

Optional throughput tracking uses Windows [disk events](https://learn.microsoft.com/en-us/windows/win32/etw/diskio-typegroup1), [TCP events](https://learn.microsoft.com/en-us/windows/win32/etw/tcpip-typegroup1) and [UDP events](https://learn.microsoft.com/en-us/windows/win32/etw/udpip-typegroup1). See also [Run keys](https://learn.microsoft.com/en-us/windows/win32/setupapi/run-and-runonce-registry-keys) and [Windows startup settings](https://support.microsoft.com/en-us/windows/configure-startup-applications-in-windows-115a420a-0bff-4a6f-90e0-1934c844e473).
