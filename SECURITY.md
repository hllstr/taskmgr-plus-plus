# Security policy

For suspected security problems in Taskmgr++, use **Security → Report a vulnerability** in this repository. See [GitHub's private reporting guide](https://docs.github.com/en/code-security/how-tos/report-and-fix-vulnerabilities/report-privately). If that button is missing, open a public issue requesting a private contact channel and leave out all vulnerability details.

Please include the Taskmgr++ version, Windows build, account privilege level, affected feature, expected behavior and observed impact. Use a disposable test program to demonstrate unexpected process control. Remove credentials, personal paths, command lines, local addresses and unrelated process details.

Treat reports about acting on the wrong process, unintended elevation or exposure of private data as sensitive. For ordinary bugs, use the issue templates.

## Release integrity

Use the portable archive and its SHA-256 file from the same release. A matching checksum checks the contents against the published file. It does not authenticate the publisher. The initial Windows binary is unsigned. The [build guide](BUILD.md) explains how to build from source.
