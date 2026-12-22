#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build from the packaged Zephyr SDK exactly as the VS Code extension does.

  python scripts/release/check_packages.py --dist dist --version 4.5.0 [--set quick|all]

Extracts zephyr-<ver>-base.7z and the HAL archives into dist/check/, then configures and
builds with plain CMake + Ninja (no west, no workspace): ZEPHYR_BASE, -DBOARD and
-DZEPHYR_MODULES. The toolchain is the Zephyr SDK (ZEPHYR_SDK_INSTALL_DIR).

  quick  hello_world once per (HALs, architecture, board kind), and a Click example
         once per HAL set on boards with a mikroBUS mapping, and once per click shield
         and per board that takes MCU cards
  all    hello_world on every board
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

CLICK = "temphum5"          # I2C Click: builds on every mikroBUS mapping that has I2C


def extract(archive, dest):
    if not dest.exists():
        subprocess.run(["7z", "x", "-y", "-bd", "-bso0", str(archive), f"-o{dest}"], check=True)


def plan(boards, which):
    jobs, seen, seen_click = [], set(), set()
    # Kits with the same pins share a target: build it once.
    for b in {b["target"]: b for b in reversed(boards)}.values():
        key = (tuple(b["hals"]), b["arch"], b["kind"])
        if which == "all" or key not in seen:
            jobs.append((b, "hello_world", None))
            seen.add(key)
        if which == "quick" and b["mikrobus"] and tuple(b["hals"]) not in seen_click:
            jobs.append((b, "click_example", None))
            seen_click.add(tuple(b["hals"]))
        for s in b.get("shields", []) if which == "quick" else []:
            if s["id"] not in seen_click:
                jobs.append((b, "click_example", s["id"]))
                seen_click.add(s["id"])
    return jobs


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("--dist", required=True, type=Path)
    ap.add_argument("--version", required=True)
    ap.add_argument("--set", default="quick", choices=("quick", "all"))
    ap.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    args = ap.parse_args()
    dist = args.dist.resolve()
    manifest = json.loads((dist / f"zephyr-{args.version}.json").read_text())
    work = dist / "check"
    base = work / "base"
    extract(dist / manifest["assets"]["base"]["file"], base)
    for hal, asset in manifest["assets"].items():
        if hal != "base":
            extract(dist / asset["file"], work / hal)
    zephyr_base = base / manifest["base"]["zephyr"]
    common = [str(base / m) for m in manifest["base"]["modules"]]
    clicks = work / "clicks"
    env = dict(os.environ, ZEPHYR_BASE=str(zephyr_base), ZEPHYR_TOOLCHAIN_VARIANT="zephyr")

    def build(job):
        board, app, shield = job
        modules = common + [str(work / h) for h in board["hals"]]
        name = f"{board['target'].replace('/', '_')}-{app}{'-' + shield if shield else ''}"
        out = work / "builds" / name
        src = zephyr_base / "samples" / "hello_world" if app == "hello_world" \
            else base / "clickable" / "samples" / "click_example"
        cmd = ["cmake", "-G", "Ninja", "-S", str(src), "-B", str(out), f"-DBOARD={board['target']}",
               f"-DZEPHYR_MODULES={';'.join(modules)}", f"-DPython3_EXECUTABLE={sys.executable}"]
        if app == "click_example":
            cmd += [f"-DCLICK={CLICK}", f"-DMIKROSDK_CLICKS_DIR={clicks}"]
        if shield:
            cmd.append(f"-DSHIELD={shield}")
        log = work / "builds" / f"{name}.log"
        log.parent.mkdir(parents=True, exist_ok=True)
        with open(log, "w") as f:
            ok = subprocess.run(cmd, env=env, stdout=f, stderr=subprocess.STDOUT).returncode == 0 and \
                subprocess.run(["cmake", "--build", str(out)], env=env, stdout=f, stderr=subprocess.STDOUT).returncode == 0
        shutil.rmtree(out, ignore_errors=True)
        return board["target"], f"{app} {shield or ''}".strip(), ok, log

    # Click sources are fetched once before parallel builds would race for them.
    subprocess.run([sys.executable, str(base / "clickable" / "scripts" / "fetch_click.py"), CLICK,
                    "--repo-dir", str(clicks)], check=True)
    # A local try may pack only some HALs (package.py --only): skip boards that need others.
    packed = [b for b in manifest["boards"] if all(h in manifest["assets"] for h in b["hals"])]
    if len(packed) < len(manifest["boards"]):
        print(f"{len(manifest['boards']) - len(packed)} boards skipped: their HALs are not packed")
    jobs = plan(packed, args.set)
    print(f"{len(jobs)} builds, {args.jobs} at a time", flush=True)
    failed = []
    with ThreadPoolExecutor(args.jobs) as pool:
        for target, app, ok, log in pool.map(build, jobs):
            print(f"{'OK  ' if ok else 'FAIL'} {target} {app}", flush=True)
            if not ok:
                failed.append(log)
    for log in failed:
        print(f"\n===== {log.name}\n" + "\n".join(log.read_text(errors="ignore").splitlines()[-25:]))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
