#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Prints the emucompress version from the root CMakeLists.txt.
sed -n 's/^project(emucompress VERSION \([0-9.]*\).*/\1/p' "$(dirname "$0")/../../CMakeLists.txt"
