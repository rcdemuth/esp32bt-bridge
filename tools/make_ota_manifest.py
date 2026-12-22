#!/usr/bin/env python3
"""Build the firmware update manifest published with each GitHub release.

The firmware (src/Ota/OtaGithub.h) downloads
  https://github.com/<repo>/releases/latest/download/esp32bt-bridge-ota.json
and installs the entry whose "Board" matches its board id. Format is the ESP32-OTA-Pull JSON format plus
"SHA256" (checked while flashing) and "Size".

Usage:
  make_ota_manifest.py --repo rcdemuth/esp32bt-bridge --tag v2.0 --out esp32bt-bridge-ota.json \
      bluesmirf-v2=build/bluesmirf-v2/esp32bt-bridge_bluesmirf-v2_v2.0.bin esp32-devkit=...
"""

import argparse
import hashlib
import json
import os
import re
import sys

BOARD_RE = re.compile(r"^[a-z0-9][a-z0-9-]*$")
TAG_RE = re.compile(r"^v?(\d+)\.(\d+)")


def version_from_tag(tag):
    match = TAG_RE.match(tag)
    if not match:
        raise ValueError(f"tag '{tag}' is not vMAJOR.MINOR")
    return f"{int(match.group(1))}.{int(match.group(2))}"


def build_manifest(repo, tag, images):
    """images: list of (board, path). Returns the manifest dict."""
    version = version_from_tag(tag)
    configurations = []
    seen = set()
    for board, path in images:
        if not BOARD_RE.match(board):
            raise ValueError(f"bad board id '{board}'")
        if board in seen:
            raise ValueError(f"board '{board}' listed twice")
        seen.add(board)
        with open(path, "rb") as handle:
            data = handle.read()
        if len(data) == 0:
            raise ValueError(f"{path} is empty")
        configurations.append(
            {
                "Board": board,
                "Version": version,
                "URL": f"https://github.com/{repo}/releases/download/{tag}/{os.path.basename(path)}",
                "SHA256": hashlib.sha256(data).hexdigest(),
                "Size": len(data),
            }
        )
    if not configurations:
        raise ValueError("no images given")
    return {"Configurations": configurations}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--repo", required=True, help="owner/name")
    parser.add_argument("--tag", required=True, help="release tag, e.g. v2.0")
    parser.add_argument("--out", required=True, help="output JSON path")
    parser.add_argument("images", nargs="+", help="board=path/to/app.bin")
    args = parser.parse_args(argv)

    images = []
    for item in args.images:
        if "=" not in item:
            parser.error(f"expected board=path, got '{item}'")
        board, path = item.split("=", 1)
        images.append((board, path))

    manifest = build_manifest(args.repo, args.tag, images)
    with open(args.out, "w") as handle:
        json.dump(manifest, handle, indent=2)
        handle.write("\n")
    print(f"Wrote {args.out} with {len(manifest['Configurations'])} board(s), version {version_from_tag(args.tag)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
