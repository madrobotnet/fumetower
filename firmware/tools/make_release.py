#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
"""Collects the files of a firmware release from what `pio run` built.

    pio run -e jc8048w550
    python3 tools/make_release.py            # writes release/

For each board:
  fumetower-<version>-<board>-update.bin   for the settings page; towers fetch the same file from GitHub
  fumetower-<version>-<board>-factory.bin  the whole flash for a new board over USB, written to 0x0 (erases the settings)
and for all of them:
  firmware.json    the list towers read: the version, and size and checksum of each board's update file
  SHA256SUMS.txt

All of them go into one GitHub release. Towers look at .../releases/latest/download/firmware.json, so every later
release needs these files as well, also one that changes nothing in the firmware.
"""
import hashlib
import json
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
HALF = 0x640000                       # size of app0 and app1 in the partition table


def version():
    text = (ROOT / "src/settings.h").read_text(encoding="utf-8")
    return [v for v in re.findall(r'#define FW_VERSION\s+"([^"]+)"', text) if "-bench" not in v][0]


def check(image, want, board):
    """The same things a tower checks before it writes the image, so that a mistake shows here."""
    magic, chip = image[0], struct.unpack_from("<H", image, 12)[0]
    field = lambda at: image[at:at + 32].split(b"\0")[0].decode()
    if magic != 0xE9 or chip != 9 or image[32:36] != b"\x32\x54\xcd\xab":
        return "not a program for the ESP32-S3"
    if field(48) != want:
        return f"built as version {field(48)!r}, settings.h says {want!r}: run pio again"
    if field(80) != f"FumeTower {board}":
        return f"built for {field(80)!r}"
    if hashlib.sha256(image[:-32]).digest() != image[-32:]:
        return "its checksum does not match"
    if len(image) > HALF:
        return "too large for its half of the flash"
    return ""


def main(boards):
    ver, out = version(), ROOT / "release"
    if not re.fullmatch(r"\d+\.\d+\.\d+", ver):
        sys.exit(f"{ver} is a test version: towers only take plain versions such as 0.8.0 from GitHub")
    files, listed = {}, {}
    for board in boards:
        build = ROOT / ".pio/build" / board
        image = (build / "firmware.bin").read_bytes()
        wrong = check(image, ver, board)
        if wrong:
            sys.exit(f"{build / 'firmware.bin'}: {wrong}")
        name = f"fumetower-{ver}-{board}-update.bin"
        files[name] = image
        listed[board] = {"file": name, "size": len(image), "sha256": hashlib.sha256(image).hexdigest()}
        whole = build / "firmware.factory.bin"          # only the pioarduino platform (5 inch board) makes one
        if whole.exists():
            data = whole.read_bytes()
            if data[0x10000:0x10000 + len(image)] != image:
                sys.exit(f"{whole}: holds another build than firmware.bin: run pio again")
            files[f"fumetower-{ver}-{board}-factory.bin"] = data
    files["firmware.json"] = (json.dumps({"version": ver, "boards": listed}, indent=1) + "\n").encode()
    files["SHA256SUMS.txt"] = "".join(f"{hashlib.sha256(d).hexdigest()}  {n}\n" for n, d in sorted(files.items())).encode()
    out.mkdir(exist_ok=True)
    old = sorted(p.name for p in out.iterdir() if p.name not in files)
    if old:
        sys.exit(f"{out} still holds {', '.join(old)}: move them away first")
    for name, data in files.items():
        (out / name).write_bytes(data)
        print(f"{len(data):>9}  release/{name}")


if __name__ == "__main__":
    main(sys.argv[1:] or ["jc8048w550"])
