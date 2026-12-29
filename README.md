<div align="center">

# HA 2.1 · Total Commander

**HA archive plugin for Windows** &nbsp; · &nbsp; x86 + x64 &nbsp; · &nbsp; GPL v2

**English** · [Русский](README.ru.md)

[**Download HA 2.1**](https://github.com/nr084/ha20/releases/download/v2.1/ha-2.1.zip) &nbsp; · &nbsp; [Website](https://nr084.github.io/ha20/) &nbsp; · &nbsp; [SHA-256](https://github.com/nr084/ha20/releases/download/v2.1/SHA256SUMS.txt)

</div>

Open legacy **.ha** archives directly in a Total Commander panel. Extract individual files, search archived text, or add and remove entries. One ZIP includes both plugin architectures.

**New in 2.1** · A compact settings dialog with one row per method. Use the arrow keys to select a method and Enter to save. Your previous choice is preserved.

## Installation

1. Open **ha-2.1.zip** in Total Commander and confirm installation.
2. If HA is already assigned to an older plugin, replace that association.
3. Press **Enter** on an archive to browse it. To create one, select files, press **Alt+F5** and choose HA.

## Choosing a method

<p align="center"><img src="settings-en.png" width="460" alt="HA 2.1 settings dialog"></p>

| Method | When to use it |
| --- | --- |
| **HSC** | Context modelling for text and source code. The default method. |
| **ASC** | Dictionary compression for mixed files. |
| **CPY** | Store photos, videos and existing archives without recompression. |

The dialog follows the Windows display language. The plugin saves the method in the HA20 section of the INI file supplied by Total Commander.

## Compatibility and limits

Tested both directions with [HA 0.999b for Windows](https://github.com/val-khokhlov/ha/releases/tag/v0.999b) on x86 and x64. Paths and file hashes matched in all 12 scenarios. The plugin writes the trailing 0xFF separator for nested paths. File contents were also checked with [unarc-rs 0.8.1](https://docs.rs/crate/unarc-rs/0.8.1) (release). External tests used ASCII names. The Rust check covered contents only.

- Up to 65,535 entries. Both stored and original sizes must fit in 32 bits.
- Windows paths support Unicode. HA names use the system ANSI code page. Unrepresentable characters and byte 0xFF in names are rejected.
- Encryption, multi-volume archives and special Unix entries are unsupported. Updating an archive requires space for a temporary copy.

## Build

Use Windows x64, PowerShell 7 and [Zig 0.17.1](https://ziglang.org/download/0.17.1/zig-x86_64-windows-0.17.1.zip). Extract the compiler under the project root so the executable is at `.tools/zig-x86_64-windows-0.17.1/zig.exe`.

```powershell
./release.ps1
./test.ps1
```

The first script builds and tests both DLLs and writes the installer ZIP, source ZIP and SHA-256 checksums to `dist/`. The second reruns the tests against the packaged binaries.

## Credits and license

- **HA** © 1995 Harri Hirvola
- **HAWCX** © 1999–2002 Siarzhuk Zharski (Sergey Zharsky)
- **HA 2.1** © nr084 · 29.12.2026

[GNU General Public License v2](LICENSE) · [WCX Plugin Guide 2.21se](https://plugins.ghisler.com/plugins/wcx_ref2.21se_chm.zip) · [Report an issue](https://github.com/nr084/ha20/issues)
