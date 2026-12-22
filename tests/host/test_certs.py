"""Pinned GitHub root CAs: PEM file and generated header agree, and every pinned root is the Mozilla store's copy."""

import base64
import hashlib
import json
import os
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, "..", "..", "tools")
sys.path.insert(0, TOOLS)

import github_roots  # noqa: E402


class CertTest(unittest.TestCase):
    def test_header_in_sync(self):
        result = subprocess.run([sys.executable, os.path.join(TOOLS, "github_roots.py"), "check"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_roots_match_mozilla_store(self):
        try:
            import certifi  # noqa: F401
            store = github_roots.certifi_roots()
        except ImportError:
            self.skipTest("certifi/cryptography not installed")
        for label, block in github_roots.parse_pem_file(github_roots.PEM_PATH):
            if label not in store:
                # Mozilla dropped a pinned root: devices may still need it, so it stays pinned (weekly check reports)
                print(f"warning: pinned root {label} is no longer in the Mozilla store (certifi)", file=sys.stderr)
                continue
            self.assertEqual(github_roots.der_of(block), github_roots.der_of(store[label]), label)

    def test_hosts_use_pinned_roots(self):
        hosts = json.load(open(os.path.join(os.path.dirname(github_roots.PEM_PATH), "github-hosts.json")))
        pinned = [label for label, _ in github_roots.parse_pem_file(github_roots.PEM_PATH)]
        for host, root in hosts["hosts"].items():
            self.assertIn(root, pinned, host)
        for root in hosts["backup_roots"]:
            self.assertIn(root, pinned)
        self.assertIn("github.com", hosts["hosts"])
        # Self-test roots must be pinned, and no host may use them (else the TLS failure test would pass TLS)
        for root in hosts["selftest_roots"]:
            self.assertIn(root, pinned)
            self.assertNotIn(root, hosts["hosts"].values())
            self.assertNotIn("Sectigo Public Server Authentication Root E46", hosts["selftest_roots"])


if __name__ == "__main__":
    unittest.main()
