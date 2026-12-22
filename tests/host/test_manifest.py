"""Tests for tools/make_ota_manifest.py (run by tests/host/run.sh)."""

import hashlib
import json
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "..", "..", "tools", "make_ota_manifest.py")
sys.path.insert(0, os.path.dirname(TOOL))

import make_ota_manifest  # noqa: E402


class ManifestTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.bin_a = os.path.join(self.tmp.name, "esp32bt-bridge_bluesmirf-v2_v2.0.bin")
        self.bin_b = os.path.join(self.tmp.name, "esp32bt-bridge_esp32c3-devkit_v2.0.bin")
        with open(self.bin_a, "wb") as f:
            f.write(b"\xe9" + b"A" * 1000)
        with open(self.bin_b, "wb") as f:
            f.write(b"\xe9" + b"B" * 500)

    def tearDown(self):
        self.tmp.cleanup()

    def test_entries(self):
        manifest = make_ota_manifest.build_manifest(
            "rcdemuth/esp32bt-bridge", "v2.0", [("bluesmirf-v2", self.bin_a), ("esp32c3-devkit", self.bin_b)]
        )
        configs = manifest["Configurations"]
        self.assertEqual(len(configs), 2)
        first = configs[0]
        self.assertEqual(first["Board"], "bluesmirf-v2")
        self.assertEqual(first["Version"], "2.0")
        self.assertEqual(
            first["URL"],
            "https://github.com/rcdemuth/esp32bt-bridge/releases/download/v2.0/esp32bt-bridge_bluesmirf-v2_v2.0.bin",
        )
        with open(self.bin_a, "rb") as f:
            self.assertEqual(first["SHA256"], hashlib.sha256(f.read()).hexdigest())
        self.assertEqual(first["Size"], 1001)
        # Never points at SparkFun
        for config in configs:
            self.assertNotIn("sparkfun", config["URL"].lower())

    def test_version_from_tag(self):
        self.assertEqual(make_ota_manifest.version_from_tag("v2.10"), "2.10")
        self.assertEqual(make_ota_manifest.version_from_tag("3.4"), "3.4")
        self.assertEqual(make_ota_manifest.version_from_tag("v2.1-rc1"), "2.1")
        with self.assertRaises(ValueError):
            make_ota_manifest.version_from_tag("latest")

    def test_rejects_bad_input(self):
        with self.assertRaises(ValueError):
            make_ota_manifest.build_manifest("r/x", "v1.0", [("Bad Board", self.bin_a)])
        with self.assertRaises(ValueError):
            make_ota_manifest.build_manifest("r/x", "v1.0", [("a", self.bin_a), ("a", self.bin_b)])
        with self.assertRaises(ValueError):
            make_ota_manifest.build_manifest("r/x", "v1.0", [])

    def test_stack_rules(self):
        manifest = make_ota_manifest.build_manifest(
            "o/r",
            "v2.0",
            [
                ("bluesmirf-v2", self.bin_a, "Bluedroid+NimBLE"),
                ("esp32c3-devkit", self.bin_b),
                ("esp32c3-devkit-nimble", self.bin_b, "NimBLE"),
            ],
        )
        stacks = {c["Board"]: c["Stack"] for c in manifest["Configurations"]}
        self.assertEqual(stacks, {"bluesmirf-v2": "Bluedroid+NimBLE", "esp32c3-devkit": "Bluedroid",
                                  "esp32c3-devkit-nimble": "NimBLE"})
        # A NimBLE id must never point at an image with Bluedroid, and the reverse
        with self.assertRaises(ValueError):
            make_ota_manifest.build_manifest("o/r", "v2.0", [("esp32c3-devkit-nimble", self.bin_b, "Bluedroid")])
        with self.assertRaises(ValueError):
            make_ota_manifest.build_manifest("o/r", "v2.0", [("esp32c3-devkit", self.bin_b, "NimBLE")])
        with self.assertRaises(ValueError):
            make_ota_manifest.build_manifest("o/r", "v2.0", [("esp32c3-devkit", self.bin_b, "Fluoride")])

    def test_cli(self):
        out = os.path.join(self.tmp.name, "m.json")
        subprocess.run(
            [sys.executable, TOOL, "--repo", "o/r", "--tag", "v2.0", "--out", out,
             f"bluesmirf-v2@Bluedroid+NimBLE={self.bin_a}", f"esp32c3-devkit-nimble={self.bin_b}"],
            check=True,
            capture_output=True,
        )
        with open(out) as f:
            data = json.load(f)
        self.assertEqual(data["Configurations"][0]["Board"], "bluesmirf-v2")
        self.assertEqual(data["Configurations"][0]["Stack"], "Bluedroid+NimBLE")
        self.assertEqual(data["Configurations"][1]["Stack"], "NimBLE")


if __name__ == "__main__":
    unittest.main()
