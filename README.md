# WCX-HA 2.3

[Русский](README.ru.md) · [Website](https://nr084.github.io/wcx-ha/) · **[Download ZIP (Windows x86 / x64)](https://github.com/nr084/wcx-ha/releases/latest/download/wcx_HA_2.3.zip)** · [SHA-256](https://github.com/nr084/wcx-ha/releases/latest/download/SHA256SUMS.txt)

Open and create .ha archives in Total Commander. Search inside an archive, extract individual files or update its contents from the file panel.

## Getting started

Open **wcx_HA_2.3.zip** in Total Commander and confirm installation. If an older plugin handles HA files, replace its association.

To pack files, select them, press Alt+F5 and choose HA. For text search, enable “Search archives” in the search dialog.

| Shortcut | Action |
| --- | --- |
| <kbd>Enter</kbd> | Browse an archive |
| <kbd>F5</kbd> | Extract selected files |
| <kbd>Alt+F5</kbd> | Create an archive |
| <kbd>Alt+F7</kbd> | Search inside archives |

## Compression methods

| Method | When to use it |
| --- | --- |
| **HSC** | Text and source code. The default method uses context modelling. |
| **ASC** | Mixed files. Dictionary compression looks for repeated sequences. |
| **CPY** | JPEG, video and other archives. Stores files without compression. |

The settings dialog follows the Total Commander window theme and the Windows display language. The plugin saves the method in the HA20 section of the INI file supplied by Total Commander.

## Compatibility and limits

- An archive holds up to 65,535 entries. Each file and its compressed stream must be smaller than 4 GiB. Updates require space for a temporary copy.
- Windows paths support Unicode. Names inside HA use the system ANSI code page and cannot contain byte 0xFF. Encryption, split archives and special Unix entries are unsupported.

Earlier compatibility tests covered both directions with [HA 0.999b for Windows](https://github.com/val-khokhlov/ha/releases/tag/v0.999b) on x86 and x64. Paths and file hashes matched in all 12 scenarios. The plugin writes the trailing 0xFF separator for nested paths. File contents were also checked with [unarc-rs 0.8.1](https://docs.rs/crate/unarc-rs/0.8.1) (release). External tests used ASCII names. The Rust check covered contents only.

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
- **WCX-HA 2.3** © nr084 · 30.12.2026

[GNU General Public License v2](LICENSE) · [WCX Plugin Guide 2.21se](https://plugins.ghisler.com/plugins/wcx_ref2.21se_chm.zip) · [Report an issue](https://github.com/nr084/wcx-ha/issues)
