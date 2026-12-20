# Third-party notices

Taskmgr++ uses the [GNU General Public License version 3 only](LICENSE) for the project's own code and assets. The original terms for third-party components remain in effect.

| Component | Use in Taskmgr++ | License text |
| --- | --- | --- |
| [Goose v2026.4](https://github.com/aardappel/goose/releases/tag/v2026.4) | The compiler emits the Goose runtime into the generated C code. | [Apache License 2.0](licenses/Goose-Apache-2.0.txt) |
| [LLVM](https://llvm.org/) | Clang and runtime support supplied by the LLVM-MinGW toolchain. | [Apache License 2.0 with LLVM exceptions and accompanying terms](licenses/LLVM.txt) |
| [MinGW-w64](https://www.mingw-w64.org/) | Runtime support linked by [LLVM-MinGW 20261215](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215). | [MinGW-w64 runtime notices](licenses/MinGW-w64-runtime.txt) |

The license files are stored verbatim. The app embeds these notices in **About → Licenses** alongside the Taskmgr++ license. No compiler, external font or hardware driver is bundled with the portable executable. Screenshots show the app rendering demo data with a locally installed font.

When distributing the binary, include the notices and make the complete corresponding source for that build available under the [project license](LICENSE). The release packages pair a portable archive with a matching source archive.
