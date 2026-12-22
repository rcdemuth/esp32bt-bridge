#!/usr/bin/env python3
"""Build the firmware update manifest published with each GitHub release.

The firmware (src/Ota/OtaGithub.h) downloads
  https://github.com/<repo>/releases/latest/download/esp32bt-bridge-ota.json
and installs the entry whose "Board" matches its update id and whose "Stack" matches the BLE stacks in the running
image. Format is the ESP32-OTA-Pull JSON format plus "SHA256" (checked while flashing), "Size" and "Stack".

Update ids: the board id (bluesmirf-v2, esp32-devkit, ...) for images that contain Bluedroid, and
<board>-nimble for NimBLE-only images. The generator refuses a mismatch so a NimBLE unit never gets a Bluedroid
image or the reverse.

Usage:
  make_ota_manifest.py --repo rcdemuth/esp32bt-bridge --tag v2.0 --out esp32bt-bridge-ota.json \
      bluesmirf-v2@Bluedroid+NimBLE=build/bluesmirf-v2/esp32bt-bridge_bluesmirf-v2_v2.0.bin \
      esp32c3-devkit-nimble@NimBLE=build/esp32c3-devkit-nimble/esp32bt-bridge_esp32c3-devkit-nimble_v2.0.bin
  The "@stack" part is optional: without it, -nimble ids are "NimBLE" and others "Bluedroid".
"""

import argparse
import hashlib
import json
import os
import re
import sys

BOARD_RE = re.compile(r"^[a-z0-9][a-z0-9-]*$")
STACKS = ("Bluedroid", "NimBLE", "Bluedroid+NimBLE")
TAG_RE = re.compile(r"^v?(\d+)\.(\d+)")


def version_from_tag(tag):
    match = TAG_RE.match(tag)
    if not match:
        raise ValueError(f"tag '{tag}' is not vMAJOR.MINOR")
    return f"{int(match.group(1))}.{int(match.group(2))}"


def default_stack(board):
    return "NimBLE" if board.endswith("-nimble") else "Bluedroid"


def check_stack(board, stack):
    """A -nimble update id must be a NimBLE-only image; every other id must contain Bluedroid."""
    if stack not in STACKS:
        raise ValueError(f"unknown stack '{stack}' for {board} (expected one of {', '.join(STACKS)})")
    if board.endswith("-nimble") and stack != "NimBLE":
        raise ValueError(f"{board} must be a NimBLE-only image, got {stack}")
    if not board.endswith("-nimble") and "Bluedroid" not in stack:
        raise ValueError(f"{board} must contain Bluedroid (NimBLE-only images use the -nimble id), got {stack}")


def build_manifest(repo, tag, images):
    """images: list of (board, path) or (board, path, stack). Returns the manifest dict."""
    version = version_from_tag(tag)
    configurations = []
    seen = set()
    for image in images:
        board, path = image[0], image[1]
        stack = image[2] if len(image) > 2 and image[2] else default_stack(board)
        if not BOARD_RE.match(board):
            raise ValueError(f"bad board id '{board}'")
        check_stack(board, stack)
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
                "Stack": stack,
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
    parser.add_argument("images", nargs="+", help="board[@stack]=path/to/app.bin")
    args = parser.parse_args(argv)

    images = []
    for item in args.images:
        if "=" not in item:
            parser.error(f"expected board[@stack]=path, got '{item}'")
        target, path = item.split("=", 1)
        board, _, stack = target.partition("@")
        images.append((board, path, stack))

    manifest = build_manifest(args.repo, args.tag, images)
    with open(args.out, "w") as handle:
        json.dump(manifest, handle, indent=2)
        handle.write("\n")
    print(f"Wrote {args.out} with {len(manifest['Configurations'])} board(s), version {version_from_tag(args.tag)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
