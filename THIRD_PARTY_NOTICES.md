# Third-party notices

emucompress is distributed together with the third-party components listed
below. Each one stays under its own license. The complete license texts ship in
the `LICENSES` folder (next to `emucompress_gui.exe` in a release, and at the
root of the source repository).

The emucompress GUI itself is licensed under **GPL-2.0-or-later**; see
[`LICENSE`](LICENSE).

## Components in a release folder

| File | Component | License | Copyright / upstream | License texts |
| --- | --- | --- | --- | --- |
| `emucompress_gui.exe` | emucompress GUI, with ZArchive and Zstandard compiled in (see below) | GPL-2.0-or-later (GUI); MIT-0, Unlicense or 0BSD, and BSD-3-Clause for the compiled-in libraries | Copyright (C) 2026 chrisis123 and emucompress contributors | `LICENSE`, `LICENSES/GPL-2.0-or-later.txt`, `LICENSES/third-party/zarchive/` |
| `chdman.dll` | chdman, from MAME | BSD-3-Clause (per file, see below) | Copyright MAMEdev and contributors, mainly Aaron Giles; https://github.com/mamedev/mame | `LICENSES/third-party/mame-chdman/` |
| `xdvdfs_ffi.dll` | xdvdfs and its Rust dependencies | MIT, plus the crate licenses (MIT, Apache-2.0, BSD-3-Clause, Zlib, Unicode-3.0, Unlicense) | Copyright 2023 antangelo; https://github.com/antangelo/xdvdfs | `LICENSES/third-party/xdvdfs/` |
| `DolphinRVZ.dll` | Dolphin disc I/O, built from the Dolphin source tree | GPL-2.0-or-later, with bundled libraries under their own licenses (see below) | Copyright Dolphin Emulator Project; https://github.com/dolphin-emu/dolphin | `LICENSES/third-party/dolphin/` |
| Qt 6 libraries (`Qt6Core.dll`, `Qt6Gui.dll`, `Qt6Widgets.dll`, platform plugins), only in builds of the Qt GUI | Qt framework, dynamically linked | LGPL-3.0-only (Qt Open Source) | Copyright (C) The Qt Company Ltd. and other contributors; https://www.qt.io | `LICENSES/LGPL-3.0.txt`, `LICENSES/GPL-3.0.txt` |
| Microsoft Visual C++ runtime DLLs (`concrt140.dll`, `msvcp140*.dll`, `vccorlib140.dll`, `vcruntime140*.dll`; which ones depends on the package) | Microsoft Visual C++ runtime | Microsoft redistributable terms | Copyright Microsoft Corporation | Not covered by the licenses in this folder; redistributed under the Visual Studio / Visual C++ Redistributable license terms |

### Qt GUI, command-line tool, Linux and macOS packages

`emucompress-qt` and `emucompress-cli` (Windows Qt package, Linux AppImages
and macOS package) have chdman and xdvdfs linked in statically instead of as
`chdman.dll` and `xdvdfs_ffi.dll`. DolphinRVZ stays a separate library
(`DolphinRVZ.dll`, `libDolphinRVZ.so` or `libDolphinRVZ.dylib`). The notices
below for chdman, xdvdfs and DolphinRVZ apply to these builds as well.

The Linux AppImages also contain some system libraries from Ubuntu 22.04
(x86-64) or Ubuntu 24.04 (ARM64), for the Qt GUI for example ICU and X11/xcb
helper libraries, under their own licenses. Their copyright files are in `usr/share/doc` inside the AppImage
(extract it with `--appimage-extract`), and their source code is available from
the Ubuntu archive (https://packages.ubuntu.com). The Qt GUI AppImage also
contains the ICU libraries (`libicu*.so.73`, https://icu.unicode.org) that come
with the Qt installation; they are under the license in
`LICENSES/third-party/icu/ICU-LICENSE.txt`.

### ZArchive and Zstandard (compiled into emucompress_gui.exe and the Qt GUI)

The Xbox 360 ZAR support (ISO to ZAR, ZAR to XISO) uses these libraries,
which are compiled directly into `emucompress_gui.exe` and `emucompress-qt`.
Their sources are in the repository and are unmodified:

| Library | License | Text |
| --- | --- | --- |
| ZArchive (Exzap), `source/zarchive` | MIT No Attribution (MIT-0), Copyright 2022 Exzap; https://github.com/Exzap/ZArchive | `zarchive/ZArchive-MIT-0.txt` |
| sha-2 (Alain Mosnier), `sha_256.c` / `sha_256.h` inside ZArchive | Unlicense (public domain) or 0BSD, at your option; https://github.com/amosnier/sha-2 | `zarchive/sha-2-LICENSE.txt` |
| Zstandard (Meta Platforms, Inc.), `source/mame/3rdparty/zstd` | BSD-3-Clause (used under the BSD option of its BSD/GPL-2.0 dual license) | `zarchive/zstd-BSD-3-Clause.txt` |

The paths in the last column are relative to `LICENSES/third-party/`. The
ZAR format specification and the XGDTool and Xenia Canary projects were only
consulted as references; no code from them is included.

### chdman.dll (MAME)

`chdman.dll` is built from `source/mame/src/tools/chdman_dll.cpp` and
`source/mame/src/tools/chdman.cpp`. Those files, `src/lib/util` and `src/osd`
are `BSD-3-Clause` (some utility files are `MIT` or Public Domain, as stated in
each file's `license:` header). MAME as a whole is distributed under the GPL,
but no GPL-only MAME file is part of `chdman.dll`. MAME is a registered
trademark of Gregory Ember. The Windows ARM64 `chdman.dll` is built from the
same sources with the root `CMakeLists.txt`, which adds
`build/cli/chdman_platform.cpp` (GPL-2.0-or-later).

The MAME sources are a snapshot of upstream commit `89cb461` with these
emucompress changes: `chdman_dll.cpp` is added, `chdcodec.cpp` aligns LZMA
allocations (needed on ARM64), and `cdrom.cpp` fixes the metadata written for
single-session discs and still reads the session markers written by emucompress
0.73 to 0.81.

Libraries statically linked into `chdman.dll`:

| Library | License | Text |
| --- | --- | --- |
| libFLAC (Josh Coalson, Xiph.Org Foundation) | BSD-3-Clause (Xiph) | `flac-Xiph.txt` |
| zlib (Jean-loup Gailly, Mark Adler) | Zlib | `zlib.txt` |
| Zstandard (Meta Platforms, Inc.) | BSD-3-Clause (used under the BSD option of its BSD/GPL-2.0 dual license) | `zstd.txt` |
| LZMA SDK (Igor Pavlov) | Public Domain | Stated in the LZMA SDK sources (`source/mame/3rdparty/lzma/DOC/7zC.txt`) |
| Expat | MIT | `expat.txt` |
| utf8proc | MIT, plus Unicode data terms | `utf8proc.txt` |

The upstream MAME copyright and license overview is in
`LICENSES/third-party/mame-chdman/MAME-COPYING.txt`. The license texts it
refers to are in `source/mame/docs/legal`.

### xdvdfs_ffi.dll (xdvdfs)

`xdvdfs_ffi.dll` is built from `source/xdvdfs` (crate `xdvdfs-ffi` with
`xdvdfs-core`), which is `MIT` licensed. The name, version, license expression
and license text of every Rust crate it was built from is listed in
`LICENSES/third-party/xdvdfs/rust-crates-LICENSES.txt`. Crates that are only
used at build time (procedural macros) are listed there too.
`proc-bitfield-macros` does not ship a license file; it is a build-time macro
crate licensed `MIT OR Apache-2.0` according to its `Cargo.toml`.

### DolphinRVZ.dll (Dolphin)

`DolphinRVZ.dll` is built from the Dolphin source tree in `source/dolphin`.
Most Dolphin code is `GPL-2.0-or-later`; parts are derived from other projects
under compatible licenses, as marked in the per-file SPDX tags (see
`LICENSES/third-party/dolphin/Dolphin-COPYING.txt`). The additions made for
emucompress (`Source/Core/DiscIO/DolphinRVZ.cpp`, `DolphinRVZ.h` and the
corresponding `CMakeLists.txt` entry) are also `GPL-2.0-or-later`.

Libraries from Dolphin's `Externals` directory that may be linked into the DLL,
with their licenses (texts in `LICENSES/third-party/dolphin/<name>.txt`):

| Library | License |
| --- | --- |
| bzip2 | bzip2 license (BSD-style) |
| liblzma (XZ Utils) | 0BSD / public domain |
| lz4 | BSD-2-Clause (library) |
| zstd | BSD-3-Clause |
| zlib-ng | Zlib |
| minizip-ng | Zlib |
| fmt | MIT |
| xxHash | BSD-2-Clause |
| mbedTLS | Apache-2.0 OR GPL-2.0-or-later |
| pugixml | MIT |
| ENet | MIT |
| ed25519 | Zlib-style |
| FatFs | FatFs license (BSD-style) |
| LZO | GPL-2.0-or-later |
| cpp-optparse | MIT |
| picojson | BSD-2-Clause |
| expr | MIT |
| Dear ImGui | MIT |
| ImPlot | MIT |
| SFML | Zlib |
| libcurl | curl license (MIT-style) |
| libspng | BSD-2-Clause |
| miniupnpc | BSD-3-Clause |
| mGBA | MPL-2.0 |
| cubeb | ISC |
| rcheevos | MIT |
| HIDAPI | BSD-3-Clause / GPL-3.0 / original license |
| libusb | LGPL-2.1-or-later |
| SDL | Zlib |
| SPIRV-Cross | Apache-2.0 |
| glslang | BSD-3-Clause, with Apache-2.0 and other parts |
| cpp-ipc | MIT |
| Windows Implementation Library (wil) | MIT |
| watcher | MIT |
| Vulkan-Headers | Apache-2.0 / MIT |
| Vulkan Memory Allocator | MIT |
| TinyGLTF | MIT |
| Bochs disassembler | LGPL-2.1-or-later (see `LICENSES/LGPL-2.1.txt`) |
| FreeSurround | GPL-2.0-or-later (see `LICENSES/GPL-2.0-or-later.txt`) |

Where a library offers several licenses, a license permitted for the combined
work (GPL-2.0-or-later) is used. The statically linked LGPL-2.1 libraries
(libusb, the Bochs disassembler) can be replaced by modified versions by
rebuilding `DolphinRVZ.dll` from the provided source.

### Qt (LGPL-3.0)

The Qt GUI (`emucompress-qt`, built by the root `CMakeLists.txt`) uses the Qt
6 framework (Qt 6.9.3 in the release packages) under the **GNU Lesser
General Public License version 3** (`LICENSES/LGPL-3.0.txt`, which adds
permissions to the GNU GPL version 3 in `LICENSES/GPL-3.0.txt`). Qt is
dynamically linked: the Qt libraries are separate files next to the executable
(on macOS in the app bundle's `Contents/Frameworks` folder, in the Linux
AppImage in `usr/lib`, or in the system Qt installation) and can be replaced by
a modified version of the Qt libraries. The Qt source code is available from
https://download.qt.io and https://code.qt.io. Builds that ship Qt must keep
the Qt libraries as separate, replaceable files and must include both license
texts.

Because the emucompress code is GPL-2.0-or-later, the Qt GUI combined with
LGPL-3.0 Qt can be distributed under GPL-3.0 terms. This combination has not
been reviewed by a lawyer.

## Source code (GPL / LGPL section 3)

`emucompress_gui.exe`, `emucompress-qt`, `emucompress-cli` and DolphinRVZ are
covered by the GPL (and, for Qt, the LGPL-3.0 applies to Qt itself). The
corresponding source code, including the emucompress changes to Dolphin and the
build files needed to rebuild the binaries, is available at

> https://github.com/chrisis123/emucompress

The Dolphin and MAME source trees used for the build are in `source/dolphin`
(a submodule; the emucompress additions are in `source/dolphin-patches`) and
`source/mame` (reduced to the files needed to build chdman and to supply
zstd); unmodified upstream versions are at
https://github.com/dolphin-emu/dolphin and https://github.com/mamedev/mame.

If you received a binary release without the source code, you may request it
for at least three years after you received the binary, for a charge no more
than the cost of physically performing the distribution, by opening an issue at
the repository above. Anyone who redistributes these binaries must pass on this
notice and the license files, and either provide the source with the binaries
or pass on this offer.

## Disclaimer

All software is provided "as is", without warranty of any kind. The emucompress
authors are not affiliated with MAMEdev, the Dolphin Emulator Project,
antangelo, Microsoft, Nintendo or Xbox. Trademarks are property of their
owners. Use emucompress only with disc images you are legally entitled to copy.
