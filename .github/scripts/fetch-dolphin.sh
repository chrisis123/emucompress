#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Checks out the Dolphin submodule and the few of its submodules DolphinRVZ uses.
set -euo pipefail

cd "$(dirname "$0")/../.."
git submodule update --init --depth 1 source/dolphin
git -C source/dolphin submodule update --init --depth 1 \
	Externals/fmt/fmt Externals/zstd/zstd Externals/bzip2/bzip2
