# emucompress GUI

![emucompress GUI screenshot](build/emucompress.jpg)

`emucompress_gui.exe` is a Windows (x64 and ARM64) utility for converting and extracting disc-image files. It brings three toolsets together in one drag-and-drop or file-picker interface:

- Xbox XDVDFS/XISO packing and extraction, implemented by the Rust XDVDFS library, plus Xbox 360 ISO to ZAR (ZArchive) conversion for Xenia.
- CD/DVD CHD creation and extraction, provided by the MAME CHDMAN library.
- GameCube/Wii ISO (or GCM), RVZ, WIA and GCZ conversion, provided by Dolphin DiscIO.

The GUI starts each conversion in the background so the window remains responsive. Build dependencies are loaded from DLLs beside the executable; keep those runtime DLLs in the same folder when moving the portable application.

A Qt version of the same application, `emucompress-qt`, runs on Windows, Linux and macOS; see [Qt GUI](#qt-gui-windows-linux-macos). The usage notes below apply to both.

> **Note:** The Linux, macOS and Windows ARM64 builds have not been tested extensively yet. They pass the automated round-trip and start-up tests in CI but have had little real-world use. Keep your original files until you have verified the converted ones, and please report problems in the issue tracker.

## Downloads

Releases are published at https://github.com/chrisis123/emucompress/releases.

| File | Contents |
| --- | --- |
| `emucompress-<version>-win-x64.zip` | Windows x64: the native GUI `emucompress_gui.exe` |
| `emucompress-<version>-win-x64-qt.zip` | Windows x64: the Qt GUI `emucompress-qt.exe` and the command-line tool `emucompress-cli.exe` |
| `emucompress-<version>-win-arm64.zip` | Windows 11 on ARM64: the native GUI `emucompress_gui.exe` |
| `emucompress-<version>-win-arm64-qt.zip` | Windows 11 on ARM64: the Qt GUI and the command-line tool |
| `emucompress-<version>-linux-x86_64.AppImage` | Linux x86_64 (glibc 2.35 or newer): the Qt GUI |
| `emucompress-cli-<version>-linux-x86_64.AppImage` | Linux x86_64 (glibc 2.35 or newer): the command-line tool |
| `emucompress-<version>-linux-aarch64.AppImage` | Linux ARM64 (glibc 2.38 or newer): the Qt GUI |
| `emucompress-cli-<version>-linux-aarch64.AppImage` | Linux ARM64 (glibc 2.38 or newer): the command-line tool |
| `emucompress-<version>-macos-arm64.tar.gz` | macOS 13.3 or newer on Apple silicon: `emucompress-qt.app` and `bin/emucompress-cli` |
| `emucompress-<version>-macos-x86_64.tar.gz` | macOS 13.3 or newer on Intel Macs: `emucompress-qt.app` and `bin/emucompress-cli` |
| `SHA256SUMS.txt` | SHA-256 checksums of the files above |

Extract the Windows zip files into a folder of their own and keep all files together. On Linux, make an AppImage executable (`chmod +x emucompress-*.AppImage`) and run it; if it does not start because FUSE is unavailable, add `--appimage-extract-and-run`. The macOS packages are only ad-hoc signed and not notarized, so macOS blocks the first start until you allow it in System Settings, Privacy & Security.

## Using the application

1. Start `emucompress_gui.exe`.
2. Provide input files using either `Choose files...` or drag and drop. The picker accepts multiple files; drag-and-drop intentionally selects only the first dropped file.
3. Choose the operation button matching the selected inputs. The operation applies to every file selected in the picker.
4. Optionally select an output folder for that operation group. If no folder is selected, outputs are placed beside their corresponding input files.
5. Watch the status line and progress bar. Batch items are processed sequentially; incompatible files and failed conversions are recorded, and processing continues with the remaining files.
6. To stop work, click `Cancel operation` and confirm. GameCube/Wii (Dolphin) conversions and ISO to ZAR stop cooperatively (ZAR to XISO can be stopped while extracting). XDVDFS packing and CHDMAN do not expose safe cancellation, so the active file finishes and any remaining batch files are skipped.

The three output-folder selections are independent and remain in effect until changed or the application closes. Output filenames are derived automatically from the input name. The GUI checks for existing outputs in some conversion paths; avoid choosing a destination that already contains files with the generated names. If a batch contains inputs with duplicate basenames and a shared output directory, later operations may encounter an existing output.

`README` in the window header opens this guide using the system's default Markdown or text handler. The Release build places `README.md` beside the executable for portable use. `About` in the header provides a short program overview. Hovering over any enabled button shows a tooltip explaining what it does; buttons that are disabled while a job is running do not show tooltips.

The window uses a custom-drawn, DPI-aware layout (per-monitor scaling) and follows the system light/dark app setting. Each tool (CD / DVD, GameCube / Wii, Xbox) is a card, stacked in that order, showing its operations, its current output folder, and `Change...` / `Reset` buttons (`Reset` returns to writing beside the input). While a conversion runs, the operation, file-picker, and folder buttons are disabled and files dropped onto the window are ignored. Keyboard navigation with Tab, Space, and Enter is supported.

## Build

1. Build the Rust library from `source\xdvdfs`:

   ```powershell
   cargo build -p xdvdfs-ffi --release
   ```

2. Fetch Dolphin and its submodules (Dolphin's CMake configure also downloads some libraries, so it needs Git and network access), add the DolphinRVZ library from `source\dolphin-patches`, configure Dolphin's x64 Visual Studio build, and build only the standalone `dolphin-rvz` shared-library target (do not build the default `ALL_BUILD` target):

   ```powershell
   git submodule update --init source\dolphin
   git -C source\dolphin submodule update --init --recursive
   Copy-Item source\dolphin-patches\DolphinRVZ.cpp, source\dolphin-patches\DolphinRVZ.h source\dolphin\Source\Core\DiscIO\
   git -C source\dolphin apply ../dolphin-patches/DiscIO-CMakeLists.patch
   cmake -S source\dolphin -B source\dolphin\build-x64 -G "Visual Studio 18 2026" -A x64 -DENABLE_QT=OFF -DENABLE_NOGUI=OFF -DENABLE_CLI_TOOL=OFF -DENABLE_AUTOUPDATE=OFF -DUSE_SYSTEM_LIBS=OFF -DENABLE_TESTS=OFF -DENABLE_CUBEB=OFF -DENABLE_ANALYTICS=OFF -DENABLE_VULKAN=OFF -DENABLE_SDL=OFF -DENABLE_LLVM=OFF -DUSE_MGBA=OFF -DUSE_RETRO_ACHIEVEMENTS=OFF -DUSE_DISCORD_PRESENCE=OFF -DUSE_UPNP=OFF -DENCODE_FRAMEDUMPS=OFF
   cmake --build source\dolphin\build-x64 --config Release --target dolphin-rvz
   ```

	  This builds `DolphinRVZ.dll` and only the libraries required by its DiscIO conversion code; it does not build the Dolphin application or DolphinTool executable. The `Release | x64` GUI build copies it and its required MSVC runtime DLLs beside the executable.

3. Build the CHDMAN shared library from the trimmed MAME tree in `source\mame`. It contains only the sources `chdman.dll` needs (`src/tools`, `src/lib/util`, `src/osd` and the `3rdparty` libraries zlib, zstd, FLAC, LZMA, expat, utf8proc, pugixml, asio, nanosvg and the AES helpers) plus the pre-generated Visual Studio projects:

   ```powershell
   msbuild source\mame\build\vs2022\projects\windows\mame\vs2022\chdman_dll.vcxproj /p:Configuration=Release /p:Platform=x64
   ```

   The project targets the Visual Studio 2022 toolset; if only Visual Studio 2026 is installed, add `/p:PlatformToolset=v145`. The result is `source\mame\build\vs2022\vs2022\bin\x64\Release\chdman.dll`, which the GUI build copies beside the executable. The full MAME source is at https://github.com/mamedev/mame.

4. Build `emucompress_gui.vcxproj` in Visual Studio using the `Release | x64` configuration. The project's post-build step stages `README.md`, `DolphinRVZ.dll`, its MSVC runtime dependencies, and any available conversion DLLs beside `emucompress_gui.exe`.

The executable and Rust runtime DLL are written to:

```text
build\bin\x64\Release\
```

The application loads `chdman.dll` from the same directory as the executable. This DLL is built from the checked-out MAME CHDMAN source and is independently distributable beside the GUI:

```text
build\bin\x64\Release\chdman.dll
```

### Windows ARM64

The MAME Visual Studio projects have no ARM64 configuration, so on a Windows ARM64 machine build `chdman.dll` with the root `CMakeLists.txt` instead, configure step 2 with `-A ARM64 -B source\dolphin\build-arm64`, and point the GUI project at both libraries:

```powershell
cmake -S . -B build-arm64 -A ARM64 -DEMUCOMPRESS_BUILD_CHDMAN_DLL=ON -DEMUCOMPRESS_BUILD_QT_GUI=OFF
cmake --build build-arm64 --config Release --target chdman_dll
msbuild build\emucompress_gui.vcxproj /p:Configuration=Release /p:Platform=ARM64 /p:ChdmanDll=$PWD\build-arm64\Release\chdman.dll /p:DolphinRvzDll=$PWD\source\dolphin\build-arm64\Binaries\DolphinRVZ.dll
```

The ARM64 executable and its DLLs are written to `build\bin\ARM64\Release\`.

## Cross-platform CLI build (Linux, macOS)

The root `CMakeLists.txt` builds chdman and xdvdfs without the Win32 GUI and without runtime DLL loading (both are linked statically). It produces the command-line tool `emucompress-cli` for Windows, Linux and macOS. Requirements: CMake 3.20+, a C++20 compiler and Rust/cargo; the zlib, zstd, FLAC, expat and utf8proc sources are in the repository.

```bash
cmake -S . -B build-cli -DCMAKE_BUILD_TYPE=Release -DEMUCOMPRESS_BUILD_QT_GUI=OFF
cmake --build build-cli --target emucompress-cli -j 8
build-cli/emucompress-cli chdman createcd -i game.cue -o game.chd
build-cli/emucompress-cli xdvdfs pack <folder> game.xiso.iso
```

`EMUCOMPRESS_BUILD_DOLPHIN` (default `OFF`) also builds DolphinRVZ from `source/dolphin` and enables the CLI command `emucompress-cli dolphin <iso|rvz|wia|gcz> <input> <output>`. Dolphin is configured as its own top-level project (ExternalProject, output in `build-cli/dolphin/Binaries`) and needs CMake 3.25+ and GCC 12+, Clang 18+ or Xcode 26. On Linux it also needs `pkg-config` and the X11, udev and OpenGL development packages (`libx11-dev`, `libxi-dev`, `libxrandr-dev`, `libxext-dev`, `libudev-dev`, `libgl1-mesa-dev`, `libegl1-mesa-dev`). `.github/scripts/fetch-dolphin.sh` fetches the Dolphin submodule and adds the DolphinRVZ library to it.

```bash
bash .github/scripts/fetch-dolphin.sh
cmake -S . -B build-cli -DCMAKE_BUILD_TYPE=Release -DEMUCOMPRESS_BUILD_QT_GUI=OFF -DEMUCOMPRESS_BUILD_DOLPHIN=ON
cmake --build build-cli --target emucompress-cli -j 8
```

Always give `-j` a number: a bare `-j` starts unlimited compiler processes with Makefiles and can exhaust memory. The Dolphin job count defaults to the smaller of the CPU cores and RAM/2 GB and can be set with `-DEMUCOMPRESS_DOLPHIN_JOBS=<n>`.

## Qt GUI (Windows, Linux, macOS)

`EMUCOMPRESS_BUILD_QT_GUI` (default `ON`) also builds `emucompress-qt` when Qt 6.5+ Widgets is found (point CMake at it with `-DCMAKE_PREFIX_PATH=<Qt>/<version>/<compiler>`). It offers the same operations, batch processing, cancel and operation log as `emucompress_gui.exe`, but with native widgets, and links chdman, xdvdfs and ZArchive directly; GameCube/Wii operations need `-DEMUCOMPRESS_BUILD_DOLPHIN=ON`. On Linux and macOS, if the program folder is not writable (or inside an app bundle), the operation log is written to the user's application data folder (`~/.local/share/emucompress` on Linux, which also applies to the AppImage, and `~/Library/Application Support/emucompress` on macOS).

On Windows, prepare `source\dolphin` as in step 2 of [Build](#build) (or run `.github/scripts/fetch-dolphin.sh` in Git Bash), build the `Release` configuration (it must match the Rust library's runtime), then add the Qt files with `windeployqt`:

```powershell
cmake -S . -B build-qt -DEMUCOMPRESS_BUILD_DOLPHIN=ON -DCMAKE_PREFIX_PATH=C:/Qt/6.9.3/msvc2022_64
cmake --build build-qt --config Release --target emucompress-qt --parallel 8
C:\Qt\6.9.3\msvc2022_64\bin\windeployqt.exe --release build-qt\Release\emucompress-qt.exe
```

Qt is LGPL-3.0 and linked dynamically; keep `LICENSES/LGPL-3.0.txt`, `LICENSES/GPL-3.0.txt` and the separate Qt files with any binaries you share (see `THIRD_PARTY_NOTICES.md`).

### Continuous integration

`.github/workflows/build.yml` runs on pushes to `main`, pull requests and `v*` tags:

- **Windows x64 and ARM64** (Visual Studio 2026): builds the native GUI, the Qt GUI and the CLI.
- **Linux x86_64 and ARM64**: builds in Ubuntu 22.04 (x86_64) and 24.04 (ARM64) containers and creates the AppImages with `packaging/linux/build-appimages.sh`.
- **macOS Apple silicon and Intel** (macOS 26, Xcode 26): builds the Qt GUI and the CLI.

All packages use Qt 6.9.3. The built DolphinRVZ library is cached between runs, keyed on the Dolphin commit, the toolchain and the DolphinRVZ build files; `-DEMUCOMPRESS_DOLPHIN_PREBUILT=<dir>` makes a CMake build use an already built library instead of compiling Dolphin.

Each job runs `.github/scripts/smoke_test.py` (CHD, XISO, RVZ, WIA and GCZ round trips and a GUI start-up check), also against the packaged programs. A `v*` tag publishes the packages listed under [Downloads](#downloads) as a GitHub release.

## Xbox XDVDFS/XISO operations

The XDVDFS row works with Xbox disc-image files. Select one or multiple input files and choose the operation; unsupported input types are skipped in a batch.

- `ISO to XISO` accepts an ISO image and packs the XDVDFS filesystem into an `.xiso.iso` output.
- `XISO to folder` accepts an `.xiso.iso` image and extracts its filesystem to a folder derived from the input name.
- `XISO to ISO` accepts an `.xiso.iso` image and repacks it as a native XDVDFS image with an `.iso` extension. The output is padded to at least dual-layer DVD capacity.
- The Xbox card's `Change...` button changes the destination directory for these operations; when unset, the output is beside the input.

### Xbox 360 ZAR operations

[ZAR](https://github.com/Exzap/ZArchive) (ZArchive) is the compressed archive format that Xenia / Xenia Canary can mount directly. A ZAR stores the **files** of a disc (zstd-compressed in 64 KiB blocks) rather than the disc image itself.

- `ISO to ZAR` accepts an Xbox / Xbox 360 `.iso` (or `.xiso.iso`) and writes a `.zar` archive of all its files and folders. Plain XISO and the XGD1, XGD2 and XGD3 disc layouts are detected automatically. The archive root is the disc root, so a bootable Xbox 360 game has `default.xex` at the top level. The GUI warns if it is missing; Xenia only runs Xbox 360 titles, not original Xbox games. This operation can be cancelled and removes an incomplete output.
- `ZAR to XISO` accepts a `.zar` and rebuilds a standard `.xiso.iso` image from its files. The files are first extracted to a temporary `*.extract.tmp` folder next to the output (so free disk space for the full game is needed while it runs), the XISO is built from it, and the temporary folder is deleted afterwards. Cancelling is possible during extraction but not while the XISO is being built.
- Both operations ask for confirmation first and refuse to overwrite an existing output file. File names inside an archive are validated, so an archive with unsafe names (for example `..`, drive letters or device names such as `CON`) is rejected.

**The conversion is reversible, but the output is not byte-identical to the original input.** ZAR keeps only the files, so ISO to ZAR to XISO restores every file with identical contents, but the rebuilt image will differ from the original ISO: the video partition, padding, sector layout, security sectors and XGD offset are not preserved, and the XDVDFS layout is generated anew. Keep the original ISO if you need a verbatim copy (for example for checksum-based verification against a dump database). The GUI shows this notice before each ZAR conversion and in the completion message, and the buttons' tooltips repeat it.

ZAR support is built into `emucompress_gui.exe` (ZArchive and Zstandard are compiled in); disc reading uses the new streaming `xdvdfs_walk` function in `xdvdfs_ffi.dll`.

## CHD operations

The CHDMAN row creates or extracts MAME CHD images. Output names use the input basename and the operation's output extension. The CD / DVD card's `Change...` button selects a destination; otherwise outputs are written beside the input.

- `Create CD CHD` accepts `.cue`, `.gdi`, or `.iso` input. It creates a `.chd` using CHDMAN's `createcd` operation:

  ```text
	chdman.dll createcd -i <input> -o <output.chd>
  ```

- `Create DVD CHD` accepts `.iso` input and creates a `.chd` using `createdvd`:

  ```text
	chdman.dll createdvd -i <input.iso> -o <output.chd>
  ```

- `Extract CD` accepts `.chd` input and creates a `.cue` descriptor (and associated track data as handled by CHDMAN):

  ```text
	chdman.dll extractcd -i <input.chd> -o <output.cue>
  ```

- `Extract CD to ISO` accepts `.chd`, uses a temporary `.cue` descriptor, writes the final `.iso`, and deletes the temporary descriptor after a successful extraction. Both files are created in the selected output folder while the operation runs:

  ```text
	chdman.dll extractcd -i <input.chd> -o <temporary.cue> -ob <output.iso>
  ```

- `Extract DVD` accepts `.chd` input and creates an `.iso` using `extractdvd`:

  ```text
	chdman.dll extractdvd -i <input.chd> -o <output.iso>
  ```

- `Extract CD` and `Extract DVD` both accept CHD input, but use different CHDMAN operations and produce different output structures. Choose the action matching the CHD's disc type.
- `Extract CD to ISO` is convenient when a single ISO output is needed instead of the CUE/track representation.

## GameCube/Wii operations (RVZ, WIA, GCZ)

The Dolphin DLL is produced at `source\dolphin\build-x64\Binaries\DolphinRVZ.dll`; the GUI project's post-build step stages it and its MSVC runtime dependencies beside `emucompress_gui.exe`. Dolphin's other linked dependencies are static. Keep all staged DLLs beside the executable when moving the portable application.

- `ISO to RVZ` accepts a GameCube/Wii `.iso` or `.gcm` and invokes Dolphin's native DiscIO conversion with RVZ, 128 KiB chunks, and Zstandard level 5. Scrubbing is disabled; the conversion retains unused/junk-sector data rather than replacing it with zeros.
- `RVZ to ISO` accepts `.rvz` and converts it back to `.iso`. With input data retained during RVZ creation, converting the RVZ back is intended to reproduce the source image bytes.
- `ISO to WIA` accepts a GameCube/Wii `.iso` or `.gcm` and writes a `.wia` (LZMA2 level 5, 2 MiB chunks). WIA is Dolphin's older format; RVZ compresses better, so prefer RVZ unless you need WIA for compatibility with other tools. `WIA to ISO` accepts `.wia`.
- `ISO to GCZ` accepts a GameCube/Wii `.iso` or `.gcm` and writes a `.gcz` (zlib, 128 KiB blocks). `GCZ to ISO` accepts `.gcz`. GCZ saves little space on Wii discs because their data is encrypted; it is mainly useful for GameCube images.
- Any Dolphin-readable container (`.rvz`, `.wia`, `.gcz`, ...) can be restored with the matching `... to ISO` button. WBFS and CISO inputs cannot be compressed to WIA/GCZ because they do not store the exact image size; convert them to ISO first.
- **Reversibility.** RVZ, WIA and GCZ are designed to be lossless: converting back to ISO reproduces the original image bit for bit when it was made from an unmodified, complete disc dump. This is not guaranteed when the source was scrubbed/trimmed or is an NKit image, because that data is no longer present in the input and cannot be restored; the output then restores exactly what the source contained. The GUI asks for confirmation before ISO to WIA/GCZ and reports a note on completion when it detects an NKit source (or a Wii disc written to GCZ). Very old Dolphin versions (before 5.0-11893) may refuse some GCZ files. RVZ, WIA and GCZ round trips were verified byte-identical (SHA-256) on a GameCube image and on a dual-layer Wii image (WBFS to ISO, then ISO to each format and back). A WBFS file is a scrubbed container, so the ISO made from it contains zeros where the WBFS stored nothing; that ISO is what round-trips exactly.
- The output is written beside the input by default; the GameCube / Wii card's `Change...` button can select another location. Existing target files are rejected for RVZ conversions rather than overwritten.
- Dolphin's progress callback updates the shared progress bar. The status line displays the current conversion activity and estimated time remaining.
- `DolphinRVZ.dll` uses Dolphin's GPL-2.0-or-later DiscIO source. When distributing the DLL, comply with the GPL, provide the corresponding source and build changes, and include the applicable license and notices. A portable bundle must include the DLL's runtime dependencies beside the GUI as well.

The MAME-derived CHDMAN source remains under its original BSD-3-Clause license. Keep the MAME license and attribution files when distributing `chdman.dll`.

## Batch processing, progress, and errors

The file picker can select multiple files at once. After selecting files, press one operation button to apply that same operation to the entire selection. Batch conversions are sequential, not parallel, so progress and status describe the current file. Files with an incompatible extension or files whose conversion fails are skipped/recorded and do not stop the rest of the batch. At the end, a summary reports the number of successful conversions and lists failures (up to eight details in the dialog).

Drag-and-drop support remains available and selects one input per drop. If a file is dropped after using the multi-select picker, the dropped file becomes the active single-file selection. Choosing new files in the picker replaces the previous selection.

Conversions run in a background thread. Progress is displayed in the shared bar and status line; ETA is an estimate based on available byte/progress information and may vary by format. Output names are generated from each input, and the application reports conversion errors in the status line or batch summary. Batch processing does not automatically retry failures or overwrite existing outputs.

`Cancel operation` always asks for confirmation. For GameCube/Wii conversions the active conversion checks the cancel request through Dolphin's progress callback, removes an incomplete output, and ends the batch. ISO to ZAR (and the extraction phase of ZAR to XISO) behaves the same way and also removes its partial output and temporary folder. For XDVDFS and CHDMAN operations the current backend call cannot be interrupted safely; after confirmation that current file is allowed to finish, and the GUI skips the rest of the batch. Declining the confirmation leaves the current operation and batch unchanged. Closing the window while a conversion runs asks the same question: if the operation can be cancelled it is cancelled, otherwise the window stays open until the current file finishes. Either way the window closes only after the worker has finished, so the UI never blocks.

## Operation log

The `Logging: off` button in the header turns on an operation log. Logging is off by default, and the setting is not saved, so it resets when the application restarts. While it is on, each operation that starts and finishes is appended to `emucompress-log.jsonl` in the folder with `emucompress_gui.exe`.

The log uses JSON Lines: one JSON object per line, UTF-8 without a byte-order mark, and LF line endings. Any text editor can open it, and any JSON parser can read it one line at a time. Events:

- `logging_enabled` and `logging_disabled` mark when the toggle changes. `logging_enabled` also records the `log_file` path.
- `start` records `time`, `operation`, and `input`.
- `complete` records `time`, `operation`, `input`, `output`, `result` (`success`, `canceled`, or `failed`), `error` (filled only when failed), and `duration_ms`.

Timestamps are UTC in ISO 8601 form, for example `2025-01-31T12:34:56.789Z`. Each batch item is logged separately. Requests rejected before an operation starts (such as a wrong input extension) are not logged. An operation that was already running when logging was turned on is not logged at completion. If the log file cannot be created when logging is turned on, the toggle stays off and an error is shown. Write errors during an operation are ignored.

Example line (formatted here across lines; the file itself has one object per line):

```json
{"time":"2025-01-31T12:34:56.789Z","event":"start","operation":"ISO to XISO","input":"C:\\games\\game.iso"}
```

## Portable runtime files

Keep the executable and the DLLs staged into `build\bin\x64\Release\` together. The Rust XDVDFS DLL is a direct dependency; CHDMAN and DolphinRVZ are loaded dynamically for their respective operations. The MSVC runtime DLLs required by DolphinRVZ are also staged there. `README.md` is copied into the same folder and opened by the header `README` button.

## License

emucompress is free software under the **GNU GPL, version 2 or (at your option) any later version** (see `LICENSE`). It ships with MAME chdman (BSD-3-Clause), xdvdfs (MIT), ZArchive (MIT-0, with its sha-2 code under Unlicense/0BSD), Zstandard (BSD-3-Clause) and Dolphin's disc code (GPL-2.0-or-later); the Qt GUI packages also include Qt (LGPL-3.0). Each is under its own license. `THIRD_PARTY_NOTICES.md` lists every bundled component, its copyright notice and where to get the corresponding source, and the `LICENSES` folder holds the full license texts. The build copies `LICENSE`, `THIRD_PARTY_NOTICES.md` and `LICENSES\` from the repository root next to the executable; keep them with the binaries when you redistribute them. The build fails if they are missing from the repository.
