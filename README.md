# emucompress

emucompress converts, compresses and extracts disc images for emulators: CHD archives for CD and DVD systems, RVZ, WIA and GCZ for GameCube and Wii, WUA and WUX for Wii U, and XISO and ZAR for Xbox and Xbox 360. It runs on Windows, Linux and macOS.

![emucompress](https://raw.githubusercontent.com/chrisis123/emucompress/main/build/emucompress-qt.png)

## Conversions

| System | Operation | Input | Output |
| --- | --- | --- | --- |
| CD / DVD | Create CD CHD | `.cue`, `.gdi`, `.iso` | `.chd` |
| | Create DVD CHD | `.iso` | `.chd` |
| | Extract CD | `.chd` | `.cue` with track data |
| | Extract CD to ISO | `.chd` | `.iso` |
| | Extract DVD | `.chd` | `.iso` |
| GameCube / Wii | ISO to RVZ, WIA or GCZ | `.iso`, `.gcm` | `.rvz`, `.wia`, `.gcz` |
| | RVZ, WIA or GCZ to ISO | `.rvz`, `.wia`, `.gcz` | `.iso` |
| | WBFS/NFS to ISO | `.wbfs`, `.ciso`, `hif_000000.nfs` | `.iso` |
| Wii U | Folders to WUA (for Cemu) | title folders (`code`, `content`, `meta`) | `.wua` |
| | WUA to folders | `.wua` | folders |
| | WUD to WUX | `.wud` | `.wux` |
| | WUX to WUD | `.wux` | `.wud` |
| Xbox | ISO to XISO | `.iso` or folder | `.xiso.iso` |
| | XISO to folder | `.xiso.iso` | folder |
| | XISO to ISO | `.xiso.iso` | `.iso` |
| | ISO to ZAR (for Xenia) | Xbox 360 `.iso` | `.zar` |
| | ZAR to XISO | `.zar` | `.xiso.iso` |

## Download

Get the latest release from https://github.com/chrisis123/emucompress/releases.

| System | File | Contents |
| --- | --- | --- |
| Windows 10 or 11, x64 | `emucompress-<version>-win-x64.zip` | Application and command-line tool |
| Windows 11, ARM64 | `emucompress-<version>-win-arm64.zip` | Application and command-line tool |
| Linux x86_64 (glibc 2.35 or newer) | `emucompress-<version>-linux-x86_64.AppImage` | Application |
| | `emucompress-cli-<version>-linux-x86_64.AppImage` | Command-line tool |
| | `emucompress-<version>-linux-x86_64.tar.gz` | Application and command-line tool, needs Qt 6.2 or newer |
| Linux ARM64 (glibc 2.38 or newer) | `emucompress-<version>-linux-aarch64.AppImage` | Application |
| | `emucompress-cli-<version>-linux-aarch64.AppImage` | Command-line tool |
| | `emucompress-<version>-linux-aarch64.tar.gz` | Application and command-line tool, needs Qt 6.4 or newer |
| macOS 13.3 or newer, Apple silicon | `emucompress-<version>-macos-arm64.tar.gz` | Application and command-line tool |
| macOS 13.3 or newer, Intel | `emucompress-<version>-macos-x86_64.tar.gz` | Application and command-line tool |

`SHA256SUMS.txt` holds the checksums of all files.

- **Windows:** extract the zip into its own folder, keep the files together and start `emucompress-qt.exe`.
- **Linux AppImage:** includes Qt. Make it executable (`chmod +x emucompress-*.AppImage`) and run it. If FUSE is unavailable, add `--appimage-extract-and-run`.
- **Linux tar.gz:** smaller, uses your distribution's Qt 6. Install it (`sudo apt install libqt6widgets6 qt6-qpa-plugins` on Debian and Ubuntu, `sudo dnf install qt6-qtbase-gui` on Fedora, `sudo pacman -S qt6-base` on Arch), extract the archive and run `bin/emucompress-qt`. The command-line tool `bin/emucompress-cli` does not need Qt.
- **macOS:** extract the archive and start `emucompress-qt.app`. The app is not notarized, so on first start allow it under System Settings → Privacy & Security.

The Linux, macOS and Windows ARM64 builds pass automated conversion tests but have had little real-world use. Keep your original files until you have verified the converted ones, and please report problems in the [issue tracker](https://github.com/chrisis123/emucompress/issues).

## Using emucompress

1. Add files with `Choose files...` (several can be selected), pick a folder with `Choose folder...`, or drag a file or folder onto the window.
2. Click an operation. It is applied to every selected file, one after another; files that cannot be processed are skipped and listed in a summary at the end.
3. Output is written beside each input file. To write elsewhere, set a folder with `Change...` on the CD / DVD, GameCube / Wii, Wii U or Xbox card (`Reset` restores the default).

For `Folders to WUA`, drop or add the game folder and, if wanted, its update and DLC folders; all of them go into one `.wua`. No Wii U keys are needed, but the folders must already be decrypted.

`hif_000000.nfs` is the Wii disc inside a Wii U eShop title. Keep it in its `content` folder: the key `code/htk.bin` next to it is used to read it. The resulting ISO is stored decrypted and works in Dolphin, not on a real console.

Check the output folder before converting: GameCube/Wii, Wii U and ZAR operations never overwrite existing files, but other outputs can clash, for example when two inputs have the same name.

`Cancel operation` stops GameCube/Wii, Wii U and ZAR conversions and removes the incomplete file. CHD and XISO conversions cannot be interrupted safely; the current file finishes and the rest of the batch is skipped.

`Logging` records each operation in `emucompress-log.jsonl`, next to the program or, on macOS and for AppImages, in `~/Library/Application Support/emucompress` or `~/.local/share/emucompress`.

## Can I get the original back?

| Format | Converting back gives |
| --- | --- |
| CHD | The original data. CD images come back as CUE and track files, which may be split differently from the source. |
| RVZ, WIA, GCZ | The original ISO, bit for bit, if it was a complete, unmodified dump. Data removed from scrubbed, trimmed or NKit images cannot be restored. RVZ compresses best. |
| WBFS, CISO, NFS | These formats drop the exact disc size or unused data, so the ISO may differ from the original disc. |
| WUX | The original WUD, bit for bit. |
| WUA | All files with identical contents. |
| ZAR | All files with identical contents, but not an identical disc image. Keep the ISO if you need to verify it against a dump database. |
| XISO | All files, in a rebuilt image layout. |

## Command-line tool

```text
emucompress-cli chdman <command> [options]    e.g. emucompress-cli chdman createcd -i game.cue -o game.chd
emucompress-cli xdvdfs pack <folder-or-iso> <output.xiso.iso>
emucompress-cli xdvdfs unpack <input.xiso.iso> <folder>
emucompress-cli dolphin <iso|rvz|wia|gcz> <input> <output>
emucompress-cli wiiu pack <output.wua> <title-folder>...
emucompress-cli wiiu unpack <input.wua> <output-folder>
emucompress-cli wiiu compress <input.wud> <output.wux>
emucompress-cli wiiu decompress <input.wux> <output.wud>
```

## Legacy Windows interface

The original Windows interface, `emucompress_gui.exe`, is still published as `emucompress-<version>-win-x64-legacy.zip` and `emucompress-<version>-win-arm64-legacy.zip`. It offers the CD / DVD, GameCube / Wii and Xbox conversions (no Wii U, WBFS or NFS), but it is no longer the main version and may be removed in a future release.

## More information

- [README-TECHNICAL.md](README-TECHNICAL.md): file format details, the log format and building from source.
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md): bundled components and their licenses.

emucompress is free software under the GNU General Public License, version 2 or (at your option) any later version (see `LICENSE`). It comes with no warranty.
