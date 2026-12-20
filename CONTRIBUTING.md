# Contributing to Taskmgr++

Hardware reports are especially useful. A missing battery reading or an incorrect sensor label on a different laptop can often be investigated with just the Windows build, hardware family and a short description.

## Report a bug

Search existing issues, then describe the smallest set of steps that reproduces it. Include the Taskmgr++ version from **About**, the Windows build, and whether you ran as an administrator. Reports in English or Indonesian are welcome.

Before posting a screenshot, check for process names, command lines, file paths, local addresses, account names and event details. Replace any sensitive examples with dummy data. Follow [the security policy](SECURITY.md) for private reports.

## Develop locally

1. Create a branch from `main`. Keep the change focused on one behavior.
2. Follow [BUILD.md](BUILD.md) to install the matching Goose and LLVM-MinGW releases.
3. Run the build and local verification in PowerShell.

```powershell
.\build.ps1 -Tests
.\scripts\verify.ps1 -Full
```

The full suite launches disposable test programs and writes logs and screen captures to `build/`. Keep those files local. Test process actions only against programs created specifically for testing. Avoid changing system services, startup items or unrelated applications.

## What to check

- **UI changes** — test keyboard and mouse input, a 74 × 17 grid, Carbon and Carbon Classic. Use demo data in public screenshots.
- **Process control** — verify the PID and creation time. Exercise cancellation, partial failure and the case where a process exits while a menu is open. Preserve explicit confirmation for destructive actions.
- **Sensors** — explain where readings come from. A missing sample should remain unavailable. Label estimates and distinguish them from direct readings.
- **Performance** — report the Windows build, workload, time interval and measurement method. Distinguish private working set, total working set and commit. Compare like-for-like runs.

## Open a pull request

Summarize what changed, why, and what you tested. Mention untested hardware or permissions. Keep generated binaries, toolchains and private captures out of the diff. Contributions to Taskmgr++ are accepted under [GPL-3.0-only](LICENSE). Keep original license notices for third-party material.
