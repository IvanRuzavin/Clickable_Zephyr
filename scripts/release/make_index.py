#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Merge per-version manifests (zephyr-<ver>.json) into index.json for the VS Code extension.

  python scripts/release/make_index.py --out index.json manifests/*.json
"""
import argparse
import json
from datetime import datetime, timezone
from pathlib import Path


def key(version):
    return tuple(int(p) if p.isdigit() else 0 for p in version.split("."))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("--out", required=True, type=Path)
    ap.add_argument("manifests", nargs="+", type=Path)
    args = ap.parse_args()
    versions = [json.loads(p.read_text()) for p in args.manifests]
    versions.sort(key=lambda m: key(m["version"]), reverse=True)
    index = {"schema": 1, "updated": datetime.now(timezone.utc).isoformat(timespec="seconds"),
             "latest": versions[0]["version"], "versions": versions}
    args.out.write_text(json.dumps(index, indent=1) + "\n")
    print(f"{args.out}: {', '.join(m['version'] for m in versions)}")


if __name__ == "__main__":
    main()
