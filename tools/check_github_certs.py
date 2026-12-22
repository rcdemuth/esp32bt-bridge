#!/usr/bin/env python3
"""Check which root CAs GitHub's update hosts chain to, and update the pinned roots when that changes.

Used by .github/workflows/check-github-certs.yml (weekly). Steps:
  1. Follow the real redirect chains of the firmware update manifest URL and of a real release asset (found through
     the GitHub API, so the asset host is never hard-coded) and collect every host on the way.
  2. For each host (found now or recorded before), fetch the certificate chain with openssl and identify the root:
     the Mozilla store (certifi) certificate that issued the top certificate, or the top certificate itself if the
     server sends the root.
  3. Compare with Firmware/BlueSMiRF-v2/certs/github-hosts.json and github-roots.pem.
     No change: print one line, write changed=false. Change: update both files (add new roots; a root no host uses
     any more is reported but kept, because one observation from one runner is not enough to drop a pin devices may
     still need), regenerate src/Ota/GithubRoots.h, write changed=true, release_needed=true/false (whether the pins
     changed) and a Markdown summary for the pull request and issue.
     A recorded host that no longer appears in any redirect chain and cannot be reached (GitHub retired it) is
     reported, not treated as a failure.

  check_github_certs.py [--repo owner/name] [--summary FILE] [--github-output FILE] [--dry-run]
Environment: GH_TOKEN (optional, for the API and draft releases).
"""

import argparse
import json
import os
import re
import subprocess
import sys
import urllib.error
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import github_roots  # noqa: E402

HOSTS_PATH = os.path.join(ROOT, "Firmware", "BlueSMiRF-v2", "certs", "github-hosts.json")
MANIFEST_ASSET = "esp32bt-bridge-ota.json"
# Used only when this repository has no release with assets yet: any public GitHub release asset shows which host
# GitHub currently serves release downloads from.
FALLBACK_ASSET_URL = "https://github.com/arduino/arduino-cli/releases/download/v1.6.1/arduino-cli_1.6.1_checksums.txt"


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def redirect_chain(url, headers=None, limit=8):
    """Hosts visited while following redirects (no body download)."""
    opener = urllib.request.build_opener(NoRedirect)
    hosts = []
    for _ in range(limit):
        parsed = urllib.parse.urlparse(url)
        if parsed.hostname not in hosts:
            hosts.append(parsed.hostname)
        request = urllib.request.Request(url, headers=headers or {}, method="GET")
        request.add_header("User-Agent", "esp32bt-bridge-cert-check")
        try:
            response = opener.open(request, timeout=30)
            response.close()
            return hosts, response.status
        except urllib.error.HTTPError as error:
            if error.code in (301, 302, 303, 307, 308) and error.headers.get("Location"):
                url = urllib.parse.urljoin(url, error.headers["Location"])
                headers = {}  # Never forward the API token to the storage host
                continue
            return hosts, error.code
    return hosts, None


def api_json(url, token):
    request = urllib.request.Request(url, headers={"Accept": "application/vnd.github+json"})
    if token:
        request.add_header("Authorization", f"Bearer {token}")
    with urllib.request.urlopen(request, timeout=30) as response:
        return json.load(response)


def release_asset_requests(repo, token):
    """(label, url, headers) for one real asset of this repository, newest release first (drafts need a token)."""
    try:
        releases = api_json(f"https://api.github.com/repos/{repo}/releases?per_page=20", token)
    except Exception as error:  # noqa: BLE001
        print(f"warning: release list failed: {error}")
        return []
    for release in releases:
        for asset in release.get("assets", []):
            if release.get("draft"):
                # Drafts are only reachable through the API; it redirects to the same storage host as public assets
                return [(f"draft {release['tag_name']} asset {asset['name']} (API)", asset["url"],
                         {"Accept": "application/octet-stream", "Authorization": f"Bearer {token}"})]
            return [(f"{release['tag_name']} asset {asset['name']}", asset["browser_download_url"], {})]
    return []


def fetch_chain(host):
    """PEM certificates the server sends, leaf first."""
    result = subprocess.run(
        ["openssl", "s_client", "-connect", f"{host}:443", "-servername", host, "-showcerts"],
        input=b"", capture_output=True, timeout=60,
    )
    blocks = github_roots.CERT_RE.findall(result.stdout.decode(errors="replace"))
    if not blocks:
        raise RuntimeError(f"no certificates from {host}: {result.stderr.decode(errors='replace')[-300:]}")
    return blocks


def identify_root(host, store):
    """Common name of the Mozilla-store root the host's chain ends at."""
    from cryptography import x509

    chain = [x509.load_pem_x509_certificate(b.encode()) for b in fetch_chain(host)]
    top = chain[-1]
    if top.subject == top.issuer:
        # Server sent a self-signed root
        for name, root in store.items():
            if root.subject == top.subject and root.public_key().public_bytes(
                *_spki()) == top.public_key().public_bytes(*_spki()):
                return name
    # The root is the store certificate that issued the top certificate (for github.com today: Sectigo E46,
    # cross-signed by USERTrust ECC, so the root is USERTrust ECC)
    for name, root in store.items():
        if root.subject != top.issuer:
            continue
        try:
            top.verify_directly_issued_by(root)
            return name
        except Exception:  # noqa: BLE001 - wrong key with the same name
            continue
    raise RuntimeError(f"{host}: top certificate issuer {top.issuer.rfc4514_string()} is not in the Mozilla store")


def _spki():
    from cryptography.hazmat.primitives import serialization

    return (serialization.Encoding.DER, serialization.PublicFormat.SubjectPublicKeyInfo)


def load_store():
    return {name: cert for name, (cert, _block) in github_roots.mozilla_store().items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--repo", default=os.environ.get("GITHUB_REPOSITORY", "rcdemuth/esp32bt-bridge"))
    parser.add_argument("--summary", help="Write a Markdown summary here when something changed")
    parser.add_argument("--github-output", default=os.environ.get("GITHUB_OUTPUT"))
    parser.add_argument("--dry-run", action="store_true", help="Report only, do not edit files")
    args = parser.parse_args()
    token = os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN")

    recorded = json.load(open(HOSTS_PATH))
    recorded_hosts = recorded["hosts"]
    backups = recorded.get("backup_roots", [])

    # 1. Real redirect chains
    requests_to_follow = [(f"update manifest", f"https://github.com/{args.repo}/releases/latest/download/{MANIFEST_ASSET}", {})]
    assets = release_asset_requests(args.repo, token)
    requests_to_follow += assets or [("public release asset (fallback)", FALLBACK_ASSET_URL, {})]

    seen_hosts = []
    for label, url, headers in requests_to_follow:
        hosts, status = redirect_chain(url, headers)
        print(f"{label}: {' -> '.join(hosts)} (final HTTP {status})")
        for host in hosts:
            if host != "api.github.com" and host not in seen_hosts:
                seen_hosts.append(host)

    # 2. Root per host. Hosts in today's redirect chains must work; a recorded host that is no longer in any chain
    # and fails (retired hostname) is only reported.
    store = load_store()
    observed = {}
    retired = []
    for host in sorted(set(seen_hosts) | set(recorded_hosts)):
        try:
            observed[host] = identify_root(host, store)
        except Exception as error:  # noqa: BLE001
            if host in seen_hosts:
                raise
            retired.append(host)
            print(f"  {host}: not in today's redirect chains and not reachable ({error}); kept as recorded")
            continue
        print(f"  {host}: root {observed[host]}")

    # 3. Compare
    pinned_names = [label for label, _ in github_roots.parse_pem_file(github_roots.PEM_PATH)]
    changes = []
    for host, root in observed.items():
        if host not in recorded_hosts:
            changes.append(f"New host `{host}` (root {root})")
        elif recorded_hosts[host] != root:
            changes.append(f"`{host}` root changed: {recorded_hosts[host]} -> {root}")

    selftest = recorded.get("selftest_roots", [])
    clashes = [name for name in selftest if name in observed.values()]
    if clashes:
        # Needs a person: the -DOTA_TLS_SELFTEST build would no longer fail. Not a file change, so fail the run (the
        # workflow then opens or updates one "check failed" issue instead of a new one every week).
        print(f"error: self-test root(s) now used by a GitHub host: {', '.join(clashes)}. Pick other roots for "
              "selftest_roots in Firmware/BlueSMiRF-v2/certs/github-hosts.json.")
        return 1
    needed = []
    for name in list(observed.values()) + backups + selftest:
        if name not in needed:
            needed.append(name)
    missing_pins = [name for name in needed if name not in pinned_names]
    unused_pins = [name for name in pinned_names if name not in needed]
    for name in missing_pins:
        changes.append(f"Root `{name}` added to github-roots.pem")
    notes = [f"Root `{name}` is pinned but no host or backup entry uses it now. Kept; remove it by hand once "
             "GitHub's change has settled." for name in unused_pins]
    notes += [f"Recorded host `{host}` is no longer in GitHub's redirect chains and did not answer; kept in "
              "github-hosts.json with its last root." for host in retired]

    changed = bool(changes)
    release_needed = bool(missing_pins)  # Devices only need new firmware if the pinned set grew
    for note in notes:
        print("Note: " + note.replace("`", ""))
    if not changed:
        print("No change: GitHub update hosts still chain to the pinned roots.")
    else:
        print("Changes:\n  " + "\n  ".join(changes))
        if not args.dry_run:
            recorded["hosts"] = dict(sorted({**recorded_hosts, **observed}.items()))
            with open(HOSTS_PATH, "w") as handle:
                json.dump(recorded, handle, indent=2)
                handle.write("\n")
            order = pinned_names + [n for n in needed if n not in pinned_names]
            github_roots.cmd_build(order)
            github_roots.cmd_header()
        if args.summary:
            with open(args.summary, "w") as handle:
                handle.write("The weekly certificate check found a change in the root CAs of GitHub's firmware update "
                             "hosts.\n\n")
                handle.write("\n".join(f"- {c}" for c in changes + notes) + "\n\n")
                handle.write("Host roots now:\n\n" + "\n".join(f"- `{h}`: {r}" for h, r in sorted(observed.items())))
                if release_needed:
                    handle.write("\n\nNew roots were pinned. Devices only get them with a new firmware release. A unit "
                                 "that has not updated before GitHub switches roots needs one USB flash "
                                 "(docs/TESTING.md).\n")
                else:
                    handle.write("\n\nEvery root in use was already pinned, so released firmware keeps updating; no "
                                 "release is needed for this change.\n")

    if args.github_output:
        with open(args.github_output, "a") as handle:
            handle.write(f"changed={'true' if changed else 'false'}\n")
            handle.write(f"release_needed={'true' if release_needed else 'false'}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
