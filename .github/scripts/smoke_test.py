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


def cd_sectors(count):
    # Raw 2352-byte MODE2 sectors: sync pattern, BCD header and random content.
    return b"".join(
        b"\x00" + b"\xff" * 10 + b"\x00"
        + bytes([0, 2, int(f"{number % 75:02d}", 16), 2]) + os.urandom(2336)
        for number in range(count))


def test_cd(cli):
    data = cd_sectors(100)
    audio = os.urandom(200 * 2352)
    write("data.bin", data)
    write("audio.bin", audio)

    # One session (the usual game disc) and two sessions (for example Blue Book CDs).
    for name, sessions in (("single", False), ("multi", True)):
        with open(f"{name}.cue", "w") as cue:
            for track, file, mode in ((1, "data.bin", "MODE2/2352"), (2, "audio.bin", "AUDIO")):
                if sessions:
                    cue.write(f"REM SESSION {track:02d}\n")
                cue.write(f'FILE "{file}" BINARY\n  TRACK {track:02d} {mode}\n'
                          "    INDEX 01 00:00:00\n")
        run(cli, "chdman", "createcd", "-i", f"{name}.cue", "-o", f"{name}.chd")
        run(cli, "chdman", "verify", "-i", f"{name}.chd")
        run(cli, "chdman", "extractcd", "-i", f"{name}.chd",
            "-o", f"{name}-out.cue", "-ob", f"{name}-out.bin")
        with open(f"{name}-out.bin", "rb") as stream:
            if stream.read() != data + audio:
                sys.exit(f"FAILED: {name}-out.bin differs from the source tracks")
        with open(f"{name}-out.cue") as stream:
            if ("REM SESSION 02" in stream.read()) != sessions:
                sys.exit(f"FAILED: wrong sessions in {name}-out.cue")

    # Dreamcast GD-ROM layout.
    write("gd.gdi", b"3\n1 0 4 2352 data.bin 0\n2 450 0 2352 audio.bin 0\n"
                    b"3 45000 4 2352 data.bin 0\n")
    run(cli, "chdman", "createcd", "-i", "gd.gdi", "-o", "gd.chd")
    run(cli, "chdman", "verify", "-i", "gd.chd")
    run(cli, "chdman", "extractcd", "-i", "gd.chd", "-o", "gd-out.gdi")
    for track in ("gd-out01.bin", "gd-out03.bin"):
        require_identical("data.bin", track)


def test_wii_containers(cli):
    # Two stored 2 MiB blocks with an unused one between them, as WBFS and CISO.
    block = 2 * 1024 * 1024
    first = b"RTEST0".ljust(32, b"\x00") + os.urandom(block - 32)
    third = os.urandom(block)
    write("expected.iso", first + bytes(block) + third)

    clusters = (143432 * 2 * 0x8000 + block - 1) // block
    table = bytearray(clusters * 2)
    table[0:2] = (1).to_bytes(2, "big")
    table[4:6] = (2).to_bytes(2, "big")
    header = bytearray(block)
    header[0:4] = b"WBFS"
    header[4:8] = (3 * block // 512).to_bytes(4, "big")
    header[8:10] = bytes((9, 21))  # 512 byte and 2 MiB sectors
    header[12] = 1
    header[768:768 + len(table)] = table
    write("disc.wbfs", bytes(header) + first + third)

    ciso = bytearray(0x8000)
    ciso[0:4] = b"CISO"
    ciso[4:8] = block.to_bytes(4, "little")
    ciso[8], ciso[10] = 1, 1
    write("disc.ciso", bytes(ciso) + first + third)

    for container in ("wbfs", "ciso"):
        run(cli, "dolphin", "iso", f"disc.{container}", f"from-{container}.iso")
        require_identical("expected.iso", f"from-{container}.iso")


def test_wiiu(cli):
    titles = {"base": ("0005000010101A00", "0000", "0005000010101a00_v0"),
              "update": ("0005000E10101A00", "0020", "0005000e10101a00_v32")}
    for folder, (title_id, version, _) in titles.items():
        for part in ("code", "content", "meta"):
            os.makedirs(os.path.join(folder, part))
        write(os.path.join(folder, "code", "app.xml"), (
            f'<app><title_version type="hexBinary" length="2">{version}</title_version>'
            f'<title_id type="hexBinary" length="8">{title_id}</title_id></app>').encode())
        write(os.path.join(folder, "content", "data.bin"), os.urandom(3 * 1024 * 1024 + 123))
        write(os.path.join(folder, "content", "empty.bin"), b"")
        write(os.path.join(folder, "meta", "meta.xml"), b"<menu/>")
    run(cli, "wiiu", "pack", "game.wua", "base", "update")
    run(cli, "wiiu", "unpack", "game.wua", "wua-out")
    for folder, (_, _, name) in titles.items():
        for file in ("code/app.xml", "content/data.bin", "content/empty.bin", "meta/meta.xml"):
            require_identical(os.path.join(folder, file), os.path.join("wua-out", name, file))

    # Repeated sectors and a size that is not a multiple of the WUX sector size.
    sector = os.urandom(0x8000)
    write("disc.wud", sector * 50 + os.urandom(0x8000 * 3) + bytes(0x8000 * 40) + sector + b"tail")
    run(cli, "wiiu", "compress", "disc.wud", "disc.wux")
    run(cli, "wiiu", "decompress", "disc.wux", "restored.wud")
    require_identical("disc.wud", "restored.wud")
    if os.path.getsize("disc.wux") >= os.path.getsize("disc.wud") // 4:
        sys.exit("FAILED: disc.wux is not deduplicated")


def test_cli(cli):
    run(cli, "--version")
    test_cd(cli)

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

    test_wii_containers(cli)
    test_wiiu(cli)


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
