#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Packages the Qt GUI and the CLI from a finished CMake build as AppImages.
#
# usage: build-appimages.sh <build-dir> <output-dir> <version>
# Needs QT_ROOT_DIR (the Qt installation used for the build) and network access.
set -euo pipefail

build=$(realpath "$1")
mkdir -p "$2"
out=$(realpath "$2")
version=$3
root=$(cd "$(dirname "$0")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

fetch() {
    curl -fsSL -o "$work/$1" "$2"
    echo "$3  $work/$1" | sha256sum -c -
    chmod +x "$work/$1"
}
arch=$(uname -m)
case $arch in
x86_64)
    deploy_sha=c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d
    qt_plugin_sha=15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724
    ;;
aarch64)
    deploy_sha=620095110d693282b8ebeb244a95b5e911cf8f65f76c88b4b47d16ae6346fcff
    qt_plugin_sha=bf1c24aff6d749b5cf423afad6f15abd4440f81dec1aab95706b25f6667cdcf1
    ;;
*)
    echo "Unsupported architecture: $arch" >&2
    exit 1
    ;;
esac
fetch "linuxdeploy-$arch.AppImage" \
    "https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-$arch.AppImage" \
    "$deploy_sha"
fetch "linuxdeploy-plugin-qt-$arch.AppImage" \
    "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-$arch.AppImage" \
    "$qt_plugin_sha"

# linuxdeploy is itself an AppImage; this also works where FUSE is missing.
export APPIMAGE_EXTRACT_AND_RUN=1
export LD_LIBRARY_PATH="$QT_ROOT_DIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QMAKE="$QT_ROOT_DIR/bin/qmake"
# Lets the smoke test start the GUI without a display.
export EXTRA_PLATFORM_PLUGINS=libqoffscreen.so

cp "$root/build/emucompress_icon.png" "$work/emucompress.png"

# linuxdeploy misses the copyright files of system libraries installed under /lib.
add_copyright_files() {
    local lib owner
    for lib in "$1"/usr/lib/*.so*; do
        owner=$(dpkg-query -S "*/$arch-linux-gnu/$(basename "$lib")" 2>/dev/null | head -n 1 | cut -d: -f1) || true
        if [ -n "$owner" ]; then
            install -D -m 644 "/usr/share/doc/$owner/copyright" "$1/usr/share/doc/$owner/copyright"
        fi
    done
}

# package <AppDir name> <executable> <desktop file> <output name> [linuxdeploy options...]
package() {
    local dir="$work/$1" program=$2 desktop=$3 name=$4 output="$out/$4"
    shift 4
    cmake --install "$build" --prefix "$dir/usr"
    # Each AppImage only needs its own program.
    find "$dir/usr/bin" -maxdepth 1 -name 'emucompress-*' -type f ! -name "$program" -delete
    local deploy=("./linuxdeploy-$arch.AppImage"
        --appdir "$dir"
        --executable "$dir/usr/bin/$program"
        --desktop-file "$root/packaging/linux/$desktop"
        --icon-file "$work/emucompress.png"
        --exclude-library 'libudev.so*')
    (cd "$work" && "${deploy[@]}" "$@")
    add_copyright_files "$dir"
    (cd "$work" && LDAI_OUTPUT="$output" OUTPUT="$output" "${deploy[@]}" --output appimage)
    echo "Bundled libraries in $name:"
    find "$dir/usr/lib" -maxdepth 1 -name '*.so*' -printf '  %f\n' | sort
    echo "Copyright files in $name:"
    find "$dir/usr/share/doc" -name copyright -printf '  %h\n' 2>/dev/null | sort || true
}

package gui emucompress-qt emucompress.desktop "emucompress-$version-linux-$arch.AppImage" --plugin qt
package cli emucompress-cli emucompress-cli.desktop "emucompress-cli-$version-linux-$arch.AppImage"
