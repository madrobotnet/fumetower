#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
"""Builds the installer page (https://madrobotnet.github.io/fumetower/) into site/.

    python3 installer/build.py                       # firmware from the latest GitHub release
    python3 installer/build.py firmware/release      # firmware from a local folder (make_release.py writes it)
    python3 -m http.server -d installer/site 8080    # then open http://localhost:8080

.github/workflows/installer.yml runs it and publishes the result. A browser may not read the files of a GitHub
release from another address, so the firmware is copied next to the page.

The image for a new board is one piece from 0x0 and would clear the saved settings. It is cut into its four
parts here, and the space between them, where the settings are, is not written.
"""
import base64
import hashlib
import io
import json
import pathlib
import re
import shutil
import sys
import tarfile
import time
import urllib.error
import urllib.request

HERE = pathlib.Path(__file__).resolve().parent
SITE = HERE / "site"
RELEASE = "https://github.com/madrobotnet/fumetower/releases/latest/download/"   # the address the towers use
BOARD = "jc8048w550"

# ESP Web Tools writes the flash from the browser. One version, checked against npm's checksum.
TOOLS = "https://registry.npmjs.org/esp-web-tools/-/esp-web-tools-10.5.2.tgz"
TOOLS_SHA512 = "i5qsHv1bnrb/9gmKEN7qIaDTMOMy6OctrgFVXStrU2s79erY2Z7IKydveNk0eDhQTarfwyR4eXspOUIF6kYawg=="

# Name, start, end. The end of the program comes from firmware.json.
PARTS = [("bootloader", 0x0, 0x8000), ("partitions", 0x8000, 0x9000), ("boot_app0", 0xE000, 0x10000), ("firmware", 0x10000, None)]
SETTINGS = (0x9000, 0xE000)


def fetch(url):
    """A release is not always complete in the first seconds after it is published: try a few times."""
    for wait in (10, 20, 40, 0):
        try:
            with urllib.request.urlopen(url, timeout=60) as answer:
                return answer.read()
        except (urllib.error.URLError, TimeoutError) as error:
            if not wait:
                sys.exit(f"{url}: {error}")
            print(f"{url}: {error}; again in {wait} s")
            time.sleep(wait)


def firmware(read):
    """The version and the four parts, or an exit when a file is not what the release says it is."""
    listed = json.loads(read("firmware.json"))
    version, update = listed["version"], listed["boards"][BOARD]
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        sys.exit(f"firmware.json: odd version {version!r}")
    name = f"fumetower-{version}-{BOARD}-factory.bin"
    image = read(name)
    sums = dict(reversed(line.split()) for line in read("SHA256SUMS.txt").decode().splitlines() if line.strip())
    if hashlib.sha256(image).hexdigest() != sums.get(name):
        sys.exit(f"{name}: does not match SHA256SUMS.txt")
    if len(image) != 0x10000 + update["size"] or hashlib.sha256(image[0x10000:]).hexdigest() != update["sha256"]:
        sys.exit(f"{name}: holds another program than the one towers get over Wi-Fi")
    if image[0] != 0xE9 or image[0x8000:0x8002] != b"\xaa\x50" or image[0x10000] != 0xE9:
        sys.exit(f"{name}: the parts are not where they should be")
    if image[slice(*SETTINGS)].strip(b"\xff"):
        sys.exit(f"{name}: has data where the settings are")
    return version, [(part, start, image[start:end]) for part, start, end in PARTS]


def tools():
    data = fetch(TOOLS)
    if base64.b64encode(hashlib.sha512(data).digest()).decode() != TOOLS_SHA512:
        sys.exit(f"{TOOLS}: checksum does not match")
    files = {}
    with tarfile.open(fileobj=io.BytesIO(data)) as tar:
        for member in tar.getmembers():
            path = pathlib.PurePosixPath(member.name)
            if member.isfile() and (str(path.parent) == "package/dist/web" or member.name == "package/LICENSE"):
                files[path.name] = tar.extractfile(member).read()
    if not {"install-button.js", "LICENSE"} <= files.keys():
        sys.exit(f"{TOOLS}: files are missing")
    return files


def main(folder=None):
    read = (lambda name: (pathlib.Path(folder) / name).read_bytes()) if folder else (lambda name: fetch(RELEASE + name))
    version, parts = firmware(read)
    files = {f"esp-web-tools/{name}": data for name, data in tools().items()}
    # The version is in the address of the parts, so a page a browser still has never mixes two versions.
    files |= {f"firmware/{version}/{part}.bin": data for part, _, data in parts}
    files["manifest.json"] = json.dumps({
        "name": "FumeTower",
        "version": version,
        "new_install_prompt_erase": True,        # without it the whole flash, settings included, is erased
        "new_install_improv_wait_time": 0,       # Wi-Fi is set up on the tower's screen
        "builds": [{"chipFamily": "ESP32-S3",
                    "parts": [{"path": f"firmware/{version}/{part}.bin", "offset": start} for part, start, _ in parts]}],
    }, indent=1).encode()
    files["index.html"] = (HERE / "index.html").read_text(encoding="utf-8").replace("{{VERSION}}", version).encode()
    for name in ("page.css", "page.js"):
        files[name] = (HERE / name).read_bytes()
    files["icon.svg"] = (HERE.parent / "icon/fumetower-tile.svg").read_bytes()

    if SITE.exists():
        shutil.rmtree(SITE)
    for name, data in files.items():
        (SITE / name).parent.mkdir(parents=True, exist_ok=True)
        (SITE / name).write_bytes(data)
    print(f"FumeTower {version}: {len(files)} files, {sum(map(len, files.values())) / 1e6:.1f} MB in {SITE}")


if __name__ == "__main__":
    main(*sys.argv[1:2])
