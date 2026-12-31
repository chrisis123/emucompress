#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Checks out the Dolphin submodule and adds the DolphinRVZ library to it.
set -euo pipefail

cd "$(dirname "$0")/../.."
git submodule update --init --depth 1 source/dolphin
cd source/dolphin
# Prebuilt Windows-only dependencies that DolphinRVZ does not use.
git config submodule.Externals/Qt.update none
git config submodule.Externals/FFmpeg-bin.update none
git submodule update --init --recursive --depth 1
cp ../dolphin-patches/DolphinRVZ.cpp ../dolphin-patches/DolphinRVZ.h Source/Core/DiscIO/
# Skip the patch if an earlier run already applied it.
git apply --reverse --check ../dolphin-patches/DiscIO-CMakeLists.patch 2>/dev/null ||
    git apply ../dolphin-patches/DiscIO-CMakeLists.patch
