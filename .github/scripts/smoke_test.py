# SPDX-License-Identifier: GPL-2.0-or-later
"""Round-trip test of emucompress-cli, plus optional GUI start-up checks.

usage: smoke_test.py <emucompress-cli> [<gui> ...]

Qt GUIs start with the offscreen platform unless SMOKE_GUI_PLATFORM is set.
"""

import filecmp
import os
import signal
import subprocess
import sys
import tempfile
import time


def run(cli, *args):
    print("+ emucompress-cli", " ".join(args), flush=True)
    result = subprocess.run([cli, *args], capture_output=True)
    if result.returncode != 0:
        sys.stdout.buffer.write(result.stdout + result.stderr)
        sys.exit(f"FAILED: exit code {result.returncode}")


def require_identical(first, second):
    if not filecmp.cmp(first, second, shallow=False):
        sys.exit(f"FAILED: {first} and {second} differ")


def write(path, data):
    with open(path, "wb") as stream:
        stream.write(data)


def gamecube_image():
    # Game ID, the GameCube magic word at 0x1C and a partly random payload.
    image = bytearray(16 * 1024 * 1024)
    image[0:7] = b"GTEST01"
    image[28:32] = bytes.fromhex("c2339f3d")
    image[1048576:4194304] = os.urandom(3 * 1048576)
    return bytes(image)


def test_cli(cli):
    run(cli, "--version")

    write("disc.iso", os.urandom(4 * 1024 * 1024))
    run(cli, "chdman", "createdvd", "-i", "disc.iso", "-o", "disc.chd")
    run(cli, "chdman", "extractdvd", "-i", "disc.chd", "-o", "restored.iso")
    require_identical("disc.iso", "restored.iso")

    os.mkdir("game")
    write(os.path.join("game", "default.xbe"), os.urandom(100000))
    run(cli, "xdvdfs", "pack", "game", "game.xiso.iso")
    run(cli, "xdvdfs", "unpack", "game.xiso.iso", "unpacked")
    require_identical(os.path.join("game", "default.xbe"), os.path.join("unpacked", "default.xbe"))

    write("gc.iso", gamecube_image())
    for disc_format in ("rvz", "wia", "gcz"):
        run(cli, "dolphin", disc_format, "gc.iso", f"gc.{disc_format}")
        run(cli, "dolphin", "iso", f"gc.{disc_format}", f"back-{disc_format}.iso")
        require_identical("gc.iso", f"back-{disc_format}.iso")


def test_gui(gui):
    print("+ starting", gui, flush=True)
    env = {**os.environ, "QT_QPA_PLATFORM": os.environ.get("SMOKE_GUI_PLATFORM", "offscreen")}
    # A new session lets the child processes of an AppImage be killed with it.
    process = subprocess.Popen([gui], env=env, start_new_session=True)
    time.sleep(5)
    if process.poll() is not None:
        sys.exit(f"FAILED: the GUI exited with code {process.returncode}")
    if os.name == "posix":
        os.killpg(process.pid, signal.SIGKILL)
    else:
        process.kill()
    process.wait()


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    programs = [os.path.abspath(path) for path in sys.argv[1:]]
    if sys.platform == "win32":
        # Missing DLLs fail the start instead of opening a dialog (inherited by children).
        import ctypes
        ctypes.windll.kernel32.SetErrorMode(0x8003)
    with tempfile.TemporaryDirectory() as directory:
        previous = os.getcwd()
        os.chdir(directory)
        try:
            test_cli(programs[0])
        finally:
            os.chdir(previous)
    for gui in programs[1:]:
        test_gui(gui)
    print("All tests passed.")


if __name__ == "__main__":
    main()
