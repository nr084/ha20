# WCX-HA 2.4

[Русский](README.ru.md) · [Website](https://nr084.github.io/wcx-ha/) · **[Download ZIP (Windows x86 / x64)](https://github.com/nr084/wcx-ha/releases/latest/download/wcx_HA_2.4.zip)** · [SHA-256](https://github.com/nr084/wcx-ha/releases/latest/download/SHA256SUMS.txt)

Open and create .ha archives in Total Commander. Search inside an archive, extract individual files or update its contents from the file panel.

## Getting started

Open **wcx_HA_2.4.zip** in Total Commander and confirm installation. If an older plugin handles HA files, replace its association.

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

## File name encoding

In HA settings, choose the encoding used when the archive was created, then reopen it. The choice applies to all archives for both reading and writing. HA does not record the encoding. Check the names before updating an archive.

Keep Windows ANSI for archives made with the previous plugin on the same system. Try DOS 866 for Russian DOS archives. Use UTF-8 only if the other reader expects it.

HA 0.999b treats byte 0xFF as a path separator during extraction. In Windows 1251 this byte represents lowercase “я”. For a new Russian archive, DOS 866 can store “я” as 0xEF if the recipient also uses DOS 866. Packing stops if a name cannot be represented exactly or would contain 0xFF. The original archive and source files stay intact.

The plugin converts names only. It adds no encoding marker, preserves untouched entries byte for byte and leaves file contents unchanged. Changing the setting does not convert an existing archive. See the [HA header layout](https://github.com/val-khokhlov/ha/blob/f112fbeb282c2393639393f759a11887c0dad3b5/format) and [path conversion in HA for Windows](https://github.com/val-khokhlov/ha/blob/f112fbeb282c2393639393f759a11887c0dad3b5/win_msvc/machine.c).

## Compatibility and limits

- An archive holds up to 65,535 entries. Each file and its compressed stream must be smaller than 4 GiB. Updates require space for a temporary copy.
- Windows paths support Unicode. Encryption, multi-volume archives and special Unix entries are unsupported.

WCX-HA 2.4 and [HA 0.999b for Windows](https://github.com/val-khokhlov/ha/releases/tag/v0.999b) exchanged archives in both directions on Windows with ANSI CP1251. All 12 checks (x86 and x64, CPY, ASC and HSC) preserved the path `тест\мир.txt` and the file contents. Legacy readers may shorten long names to 8.3.

## Build

Use Windows x64, PowerShell 7 and [Zig 0.17.1](https://ziglang.org/download/0.17.1/zig-x86_64-windows-0.17.1.zip). Extract the compiler under the project root so the executable is at `.tools/zig-x86_64-windows-0.17.1/zig.exe`.

```powershell
./release.ps1
./test.ps1
```

The first script builds and tests both DLLs and writes the installer ZIP, source ZIP and SHA-256 checksums to `dist/`. The second reruns the tests against the packaged binaries.

For the optional interoperability tests, place the Windows HA 0.999b executable in `.tools/ha.exe` and run `./test.ps1 -Interop`.

## Credits and license

- **HA** © 1995 Harri Hirvola
- **HAWCX** © 1999–2002 Siarzhuk Zharski (Sergey Zharsky)
- **WCX-HA 2.4** © nr084 · 30.12.2026

[GNU General Public License v2](LICENSE) · [WCX Plugin Guide 2.21se](https://plugins.ghisler.com/plugins/wcx_ref2.21se_chm.zip) · [Report an issue](https://github.com/nr084/wcx-ha/issues)
