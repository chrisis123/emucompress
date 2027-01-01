#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Installs a pinned ccache release on a GitHub Actions runner and makes CMake
# use it for the following steps. The cache is kept in .ccache in the workspace.
set -euo pipefail

version=4.14.4
case "$RUNNER_OS-$RUNNER_ARCH" in
Linux-X64)
	name=linux-x86_64-musl-static archive=tar.gz
	sha=0bc8e7d2f7f23a9c31d824955d51e6b61eb4ffbe32ae2615696769d87c3a07a2 ;;
Linux-ARM64)
	name=linux-aarch64-musl-static archive=tar.gz
	sha=9d0232495e07dc10ba498b33a3650db339b8970ed022f254af6d8270250be490 ;;
macOS-*)
	name=darwin archive=tar.gz
	sha=de1429cbcd37d761c5b01153aa99f6f7df7b9a6796d0bd6661bea72782954c72 ;;
Windows-X64)
	name=windows-x86_64 archive=zip
	sha=e3084bd3660319dd27d561edb95e33a926b11ca1617985ea50ed8a2ec24fe80e ;;
Windows-ARM64)
	name=windows-aarch64 archive=zip
	sha=e69a95ddc9772eb14dda60fd1e0cbb7b4b16f8a92f130654139f7f3edebc2b15 ;;
*)
	echo "Unsupported runner: $RUNNER_OS-$RUNNER_ARCH" >&2
	exit 1 ;;
esac

dir="$RUNNER_TEMP/ccache"
file="$dir/ccache-$version-$name.$archive"
mkdir -p "$dir"
curl -fsSL -o "$file" "https://github.com/ccache/ccache/releases/download/v$version/ccache-$version-$name.$archive"
if command -v sha256sum >/dev/null; then
	echo "$sha *$file" | sha256sum -c -
else
	echo "$sha *$file" | shasum -a 256 -c -
fi
if [ "$archive" = zip ]; then
	# Git Bash has no unzip; Windows' own tar (bsdtar) reads zip files.
	"$(cygpath -u "$SYSTEMROOT")/System32/tar.exe" -xf "$(cygpath -w "$file")" -C "$(cygpath -w "$dir")"
else
	tar -xzf "$file" -C "$dir"
fi

echo "$dir/ccache-$version-$name" >> "$GITHUB_PATH"
{
	echo "CCACHE_DIR=$GITHUB_WORKSPACE/.ccache"
	echo "CCACHE_BASEDIR=$GITHUB_WORKSPACE"
	echo "CCACHE_COMPILERCHECK=content"
	echo "CCACHE_MAXSIZE=200M"
	echo "CMAKE_C_COMPILER_LAUNCHER=ccache"
	echo "CMAKE_CXX_COMPILER_LAUNCHER=ccache"
} >> "$GITHUB_ENV"
