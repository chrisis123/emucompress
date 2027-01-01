# emucompress technical notes

## File formats

### CHD (CD / DVD)

CHD operations run MAME's `chdman`:

| Operation | chdman command |
| --- | --- |
| Create CD CHD | `createcd -i <input> -o <output.chd>` |
| Create DVD CHD | `createdvd -i <input.iso> -o <output.chd>` |
| Extract CD | `extractcd -i <input.chd> -o <output.cue>` |
| Extract CD to ISO | `extractcd -i <input.chd> -o <temporary.cue> -ob <output.iso>` (the temporary CUE is deleted afterwards) |
| Extract DVD | `extractdvd -i <input.chd> -o <output.iso>` |

`Extract CD` and `Extract DVD` both read CHD files; choose the one matching the disc type. CD CHDs keep multiple sessions and GD-ROM (GDI) track layouts.

### RVZ, WIA and GCZ (GameCube / Wii)

Conversions use Dolphin's DiscIO code, built into `DolphinRVZ` (`DolphinRVZ.dll`, `libDolphinRVZ.so` or `.dylib`).

| Format | Settings | Notes |
| --- | --- | --- |
| RVZ | Zstandard level 5, 128 KiB chunks | No scrubbing; junk sectors are preserved. |
| WIA | LZMA2 level 5, 2 MiB chunks | Older than RVZ; only needed for compatibility with other tools. |
| GCZ | zlib, 128 KiB blocks | Saves little on Wii discs, whose data is encrypted. Dolphin versions before 5.0-11893 may refuse some GCZ files. |

Any container Dolphin can read can be converted back to ISO. WBFS, CISO and NFS files do not store the exact image size, so convert them to ISO before compressing to RVZ, WIA or GCZ. For these inputs emucompress writes the ISO itself, using the standard disc size (GameCube, single-layer or dual-layer Wii) and zeros where nothing is stored; for discs that do not fit a standard size, the ISO ends after the last stored data.

NFS is the format of Wii discs inside Wii U eShop titles (`content/hif_000000.nfs` and following parts, decrypted with `code/htk.bin`). Dolphin's reader returns the partition data decrypted and marks the disc header accordingly, so the ISO is usable in Dolphin only.

Round trips were verified byte-identical (SHA-256) with a GameCube image and a dual-layer Wii image. The application asks for confirmation before creating WIA or GCZ files and notes when the source is an NKit image.

### WUA and WUX (Wii U)

Both are handled by `source/wiiu` without any keys.

- WUA is a [ZArchive](https://github.com/Exzap/ZArchive) whose root holds one folder per title, named `<title id>_v<version>` (16 hex digits), each with `code`, `content` and `meta`, as Cemu reads it. Title ID and version come from `code/app.xml` (or `meta/meta.xml`). Only decrypted (extracted) title folders can be packed.
- WUX stores each distinct 32 KiB sector of a WUD once. After writing, the WUX is read back and compared with the WUD. `decompress` restores the WUD bit for bit.
- Existing output files are never overwritten, and archives containing unsafe file names are rejected.

### XISO (Xbox)

XDVDFS packing and extraction use the [xdvdfs](https://github.com/antangelo/xdvdfs) Rust library. `XISO to ISO` repacks the file system into a native XDVDFS image, padded to at least dual-layer DVD size.

### ZAR (Xbox 360)

[ZAR](https://github.com/Exzap/ZArchive) is the compressed archive format that Xenia mounts directly. It stores the files of a disc, compressed with Zstandard in 64 KiB blocks, not the disc image.

- `ISO to ZAR` detects plain XISO and the XGD1, XGD2 and XGD3 layouts. The archive root is the disc root, so a bootable game has `default.xex` at the top level; a warning is shown if it is missing. Xenia runs only Xbox 360 titles.
- `ZAR to XISO` extracts the files to a temporary `*.extract.tmp` folder next to the output (free space for the whole game is needed) and builds an XISO from it. The video partition, padding, security sectors and XGD offset of the original disc are not preserved.
- Existing output files are never overwritten, and archives containing unsafe file names (`..`, drive letters, device names) are rejected.

## Operation log

When `Logging` is on, every started and finished operation is appended to `emucompress-log.jsonl`: one JSON object per line, UTF-8 without BOM, LF line endings. Logging is off by default and not saved between sessions.

- `logging_enabled` (with `log_file`) and `logging_disabled` record when logging is switched.
- `start`: `time`, `operation`, `input`.
- `complete`: `time`, `operation`, `input`, `output`, `result` (`success`, `canceled` or `failed`), `error` and `duration_ms`.

Times are UTC in ISO 8601 form:

```json
{"time":"2025-01-31T12:34:56.789Z","event":"start","operation":"ISO to XISO","input":"C:\\games\\game.iso"}
```

## Building from source

### Requirements

- CMake 3.20 or newer
- A C++ compiler: Visual Studio 2026 on Windows, GCC 12+ or Clang 18+ on Linux, Xcode 26 on macOS
- Rust (cargo)
- Qt 6.2 or newer for the application (releases use 6.9.3, except the Linux `.tar.gz`, which is built against the distribution's Qt)
- On Linux, the development packages Qt needs (`libgl1-mesa-dev`, `libegl1-mesa-dev`, `libxkbcommon-dev`)
- Git and network access; the configure step downloads the liblzma and zlib-ng sources for DolphinRVZ

Only Dolphin needs to be fetched separately; everything else is in the repository. Run this once after cloning (on Windows in Git Bash):

```bash
bash .github/scripts/fetch-dolphin.sh
```

### Linux and macOS

```bash
cmake -S . -B out -DCMAKE_BUILD_TYPE=Release -DEMUCOMPRESS_BUILD_DOLPHIN=ON -DCMAKE_PREFIX_PATH=<Qt>/6.9.3/<compiler>
cmake --build out -j 8
```

This builds `out/emucompress-cli` and `out/emucompress-qt` (`emucompress-qt.app` on macOS). On Linux, leave out `CMAKE_PREFIX_PATH` to use the distribution's Qt (package `qt6-base-dev` on Debian and Ubuntu); `cmake --install out --prefix <folder>` then gives the layout of the release `.tar.gz`. Give `-j` a number; a bare `-j` starts unlimited compiler processes. `packaging/linux/build-appimages.sh out dist <version>` creates the AppImages (`QT_ROOT_DIR` must point to the Qt installation).

### Windows

```powershell
cmake -S . -B out -G "Visual Studio 18 2026" -A x64 -DEMUCOMPRESS_BUILD_DOLPHIN=ON -DCMAKE_PREFIX_PATH=C:/Qt/6.9.3/msvc2022_64
cmake --build out --config Release --parallel
C:\Qt\6.9.3\msvc2022_64\bin\windeployqt.exe --release out\Release\emucompress-qt.exe
```

For ARM64, use `-A ARM64` and the `msvc2022_arm64` Qt build on an ARM64 machine.

The legacy Windows interface is built with Visual Studio from `build\emucompress_gui.vcxproj` after the CMake build, which provides `chdman.dll`, `DolphinRVZ.dll` and `xdvdfs_ffi.dll`:

```powershell
msbuild build\emucompress_gui.vcxproj /p:Configuration=Release /p:Platform=x64
```

The result is in `build\bin\x64\Release\`. For a different CMake build folder, set `/p:ChdmanDll=` and `/p:DolphinRvzDll=`.

### Build options

| Option | Default | Effect |
| --- | --- | --- |
| `EMUCOMPRESS_BUILD_QT_GUI` | `ON` | Build `emucompress-qt` if Qt is found. |
| `EMUCOMPRESS_BUILD_DOLPHIN` | `OFF` | Build DolphinRVZ and enable RVZ, WIA and GCZ. |
| `EMUCOMPRESS_BUILD_CHDMAN_DLL` | `ON` on Windows | Build `chdman.dll` for the legacy interface. |

### Source layout

| Folder | Contents |
| --- | --- |
| `build/` | Application sources: `qt/`, `cli/` and the legacy Windows interface |
| `source/mame/` | The MAME files `chdman` needs. After a MAME update, add any missing files to the lists in `CMakeLists.txt`. |
| `source/dolphin/` | Dolphin submodule |
| `source/dolphin-rvz/` | `DolphinRVZ` library and the list of Dolphin files it compiles |
| `source/xdvdfs/`, `source/zarchive/` | xdvdfs (Rust) and ZArchive |
| `source/wiiu/` | WUA and WUX conversions |
| `packaging/` | AppImage packaging |

## Continuous integration

`.github/workflows/build.yml` builds and tests Windows (x64, ARM64), Linux (x86_64 on Ubuntu 22.04, ARM64 on Ubuntu 24.04) and macOS (Apple silicon, Intel) on pushes, pull requests and `v*` tags. Each job runs `.github/scripts/smoke_test.py` (CD, DVD, XISO, RVZ, WIA, GCZ, WUA and WUX round trips, WBFS and CISO conversion and an application start-up check), also against the packaged programs. The Linux `.tar.gz` files are also tested on clean Ubuntu, Debian and Fedora containers with only the distribution's Qt installed. Compiled objects and Rust dependencies are cached between runs. A `v*` tag publishes the packages as a GitHub release.

## Redistributing

Keep `LICENSE`, `THIRD_PARTY_NOTICES.md` and the `LICENSES` folder with the binaries; the build copies them next to the programs. Qt is linked dynamically under the LGPL-3.0, so its libraries must stay replaceable. DolphinRVZ is built from Dolphin's GPL-2.0-or-later code; distributing it requires providing the corresponding source, including `source/dolphin-rvz/`.
