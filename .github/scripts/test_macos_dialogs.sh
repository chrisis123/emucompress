#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Checks that the file and folder buttons of emucompress-qt open native panels.
#
# usage: test_macos_dialogs.sh <probe.dylib> <emucompress-qt.app>
# Build the probe first with: test_macos_dialogs.sh --build <probe.dylib>
# (needs QT_ROOT_DIR).
set -euo pipefail

if [ "$1" = --build ]; then
    include=()
    for module in QtCore QtGui QtWidgets; do
        include+=(-I"$QT_ROOT_DIR/lib/$module.framework/Headers")
    done
    # Qt symbols come from the frameworks that the application has loaded.
    clang++ -std=c++17 -fobjc-arc -dynamiclib -undefined dynamic_lookup -F"$QT_ROOT_DIR/lib" "${include[@]}" \
        "$(dirname "$0")/macos_dialog_probe.mm" -framework Cocoa -o "$2"
    exit
fi

probe=$1
program=$2/Contents/MacOS/emucompress-qt
failed=0
for button in 'Choose files...' 'Change...'; do
    echo "+ $button"
    # perl provides the timeout that macOS lacks. It has to set DYLD_INSERT_LIBRARIES itself
    # because macOS removes that variable when a system program is started.
    EMUCOMPRESS_PROBE_BUTTON=$button QT_QPA_PLATFORM=cocoa \
        perl -e 'alarm 180; $ENV{DYLD_INSERT_LIBRARIES} = shift; exec @ARGV' "$probe" "$program" &
    pid=$!
    for _ in $(seq 90); do
        kill -0 $pid 2>/dev/null || break
        sleep 1
    done
    # Show where the program is stuck if it has not finished yet.
    if kill -0 $pid 2>/dev/null; then
        sample $pid 2 -mayDie || true
    fi
    wait $pid || failed=1
done
exit $failed
