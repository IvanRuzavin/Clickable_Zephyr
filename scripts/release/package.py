#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Package a west workspace as the Zephyr SDK of the MikroBUS VS Code extension.

  python scripts/release/package.py --version 4.5.0 --out dist --base-url <release download url>

Writes to --out:
  zephyr-<ver>-base.7z        zephyr/ (kernel, without docs and tests), modules/<cmsis, cmsis_6,
                              picolibc, segger>, clickable/ (this repository: boards, mikroSDK
                              layer, snippets, samples, boards.json)
  zephyr-<ver>-<hal>.7z       one per HAL module (hal_stm32, hal_renesas...), its tree at the top
  zephyr-<ver>.json           manifest: assets with sha256, the boards and what each one needs

The extension downloads the base plus the HALs of the board a setup is for, and builds with
plain CMake + Ninja (no west): -DBOARD=<target> -DZEPHYR_MODULES=<modules>.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[2]
DEPS = ROOT / "deps"
SPEC = ROOT / "scripts" / "boards" / "boards.json"

# Modules every board needs, packed into the base archive (west name -> workspace path).
BASE_MODULES = {"cmsis": "modules/hal/cmsis", "cmsis_6": "modules/hal/cmsis_6",
                "picolibc": "modules/lib/picolibc", "segger": "modules/debug/segger"}
# HAL modules, one archive each (west name -> workspace path).
HALS = {"hal_stm32": "modules/hal/stm32", "hal_renesas": "modules/hal/renesas",
        "hal_silabs": "modules/hal/silabs", "hal_nxp": "modules/hal/nxp",
        "hal_nuvoton": "modules/hal/nuvoton", "hal_microchip": "modules/hal/microchip",
        "hal_atmel": "modules/hal/atmel", "hal_gigadevice": "modules/hal/gigadevice",
        "hal_ti": "modules/hal/ti", "hal_adi": "modules/hal/adi"}
# zephyr/soc/<vendor> -> the HAL modules its SoCs build with.
SOC_VENDOR_HALS = {"st": ["hal_stm32"], "renesas": ["hal_renesas"], "silabs": ["hal_silabs"],
                   "nxp": ["hal_nxp"], "nuvoton": ["hal_nuvoton"],
                   "microchip": ["hal_microchip", "hal_atmel"], "atmel": ["hal_atmel"],
                   "gd": ["hal_gigadevice"], "ti": ["hal_ti"], "adi": ["hal_adi"]}
# Never needed for a firmware build; MPU parts (Cortex-A) are not NECTO targets.
SKIP = {
    "zephyr": ["doc", "tests", ".github", ".git"],
    "hal_stm32": ["stm32cube/stm32mp1xx", "stm32cube/stm32mp13xx", "stm32cube/stm32mp2xx"],
}
# Files of this repository that make the Zephyr layer.
LAYER = ["CMakeLists.txt", "Kconfig", "zephyr", "boards", "mikrosdk", "snippets", "samples",
         "scripts/boards/boards.json", "scripts/fetch_click.py", "README.md"]
# Zephyr SDK GNU toolchains for architectures NECTO's GCCs cannot build Zephyr for (NECTO's
# RISC-V GCC 10.2 lacks the zicsr/zifencei ISA extensions Zephyr selects).
ZEPHYR_SDK = "1.0.1"
SDK_TOOLCHAINS = {"riscv": "riscv64-zephyr-elf"}
SDK_HOSTS = {"linux-x64": ("linux-x86_64", "tar.xz"), "linux-arm64": ("linux-aarch64", "tar.xz"),
             "darwin-arm64": ("macos-aarch64", "tar.xz"), "win32-x64": ("windows-x86_64", "7z")}

EPOCH = 1577836800  # 2020-01-01, the date of every packed file


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def copy_tree(src, dst, skip=()):
    skip = {src / s for s in skip}

    def ignore(directory, names):
        d = Path(directory)
        return [n for n in names if n == ".git" or (d / n) in skip]
    shutil.copytree(src, dst, symlinks=True, ignore=ignore)


def seven_zip(stage, archive):
    """Pack a tree so that the same files always give the same archive: the extension offers an
    update when an archive's sha256 changes. So no checkout dates, umask or directory order, and
    a fixed thread count (it decides how LZMA2 splits the data)."""
    archive.unlink(missing_ok=True)
    names = []
    for path in sorted(stage.rglob("*")):
        if not path.is_symlink():
            executable = path.is_dir() or path.stat().st_mode & 0o100
            path.chmod(0o755 if executable else 0o644)
        os.utime(path, (EPOCH, EPOCH), follow_symlinks=False)
        if path.is_symlink() or not path.is_dir():
            names.append(path.relative_to(stage).as_posix())
    listing = archive.with_suffix(".list")
    listing.write_text("\n".join(names) + "\n")
    subprocess.run(["7z", "a", "-t7z", "-mx=7", "-mmt=4", "-bd", "-bso0", "-scsUTF-8", str(archive.resolve()),
                    f"@{listing.resolve()}"], cwd=stage, check=True)
    listing.unlink()


def board_dirs():
    """Zephyr board name -> its directory (Zephyr's boards and this repository's)."""
    out = {}
    for base in (DEPS / "zephyr" / "boards", ROOT / "boards"):
        for f in base.rglob("board.yml"):
            d = yaml.safe_load(f.read_text())
            for b in d.get("boards") or ([d["board"]] if "board" in d else []):
                out.setdefault(b["name"], (f.parent, [s["name"] for s in b.get("socs", [])]))
    return out


def soc_vendors():
    """SoC name -> zephyr/soc/<vendor>."""
    out = {}
    for f in (DEPS / "zephyr" / "soc").rglob("soc.yml"):
        vendor = f.relative_to(DEPS / "zephyr" / "soc").parts[0]
        for m in re.finditer(r"^\s*-?\s*name:\s*([\w.-]+)", f.read_text(), re.M):
            out.setdefault(m.group(1), vendor)
    return out


def board_arch(directory, target, name):
    """'arm', 'riscv', 'rx'... from the board's twister yaml."""
    fallback = None
    for f in sorted(directory.glob("*.yaml")):
        try:
            d = yaml.safe_load(f.read_text()) or {}
        except yaml.YAMLError:
            continue
        if not isinstance(d, dict) or "arch" not in d:
            continue
        if d.get("identifier") in (target, name):
            return d["arch"]
        fallback = fallback or d["arch"]
    return fallback


def boards_manifest():
    spec = json.loads(SPEC.read_text())["boards"]
    # An MCU card is a board; the boards it plugs into are its shields, each with their own
    # "necto" uids. A tool finds the card by "devices", then the shield by the board uid.
    cards = json.loads((SPEC.parent / "cards.json").read_text())["cards"]
    spec += [{**c, "kind": "card", "necto": [], "devices": [c["necto"]]} for c in cards]
    shields = json.loads((SPEC.parent / "shields.json").read_text())
    dirs, vendors = board_dirs(), soc_vendors()
    out = []
    for e in spec:
        if e["kind"] not in ("generated", "upstream", "manual", "zephyr", "card"):
            continue
        name = e["zephyr"]
        target = e.get("target", name)
        if name not in dirs:
            sys.exit(f"{name}: no board.yml in Zephyr or in boards/")
        directory, socs = dirs[name]
        hals = sorted({h for s in socs for h in SOC_VENDOR_HALS.get(vendors.get(s, ""), [])})
        out.append({"target": target, "zephyr": name, "name": e["name"], "kind": e["kind"],
                    "mcu": e.get("mcu", ""), "socs": socs, "arch": board_arch(directory, target, name),
                    "hals": hals, "necto": e.get("necto", []),
                    **({"devices": e["devices"]} if "devices" in e else {}),
                    "mikrobus": e["kind"] not in ("zephyr", "card") or name in shields["own_mikrobus"],
                    "shields": shields["shields"].get(name, [])})
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("--version", required=True, help="Zephyr version, e.g. 4.5.0")
    ap.add_argument("--out", required=True, type=Path)
    ap.add_argument("--base-url", required=True, help="where the assets will be downloadable")
    ap.add_argument("--only", nargs="*", help="pack only these HALs (for a quick local try)")
    args = ap.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    stage_root = out / "stage"
    shutil.rmtree(stage_root, ignore_errors=True)
    assets = {}

    def finish(key, stage):
        archive = out / f"zephyr-{args.version}-{key}.7z"
        print(f"packing {archive.name}", flush=True)
        seven_zip(stage, archive)
        shutil.rmtree(stage)
        assets[key] = {"file": archive.name, "url": f"{args.base_url.rstrip('/')}/{archive.name}",
                       "sha256": sha256(archive), "size": archive.stat().st_size}

    stage = stage_root / "base"
    copy_tree(DEPS / "zephyr", stage / "zephyr", SKIP["zephyr"])
    for name, rel in BASE_MODULES.items():
        copy_tree(DEPS / rel, stage / "modules" / name)
    for rel in LAYER:
        src = ROOT / rel
        dst = stage / "clickable" / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        copy_tree(src, dst) if src.is_dir() else shutil.copy2(src, dst)
    finish("base", stage)
    for name, rel in HALS.items():
        if args.only is not None and name not in args.only:
            continue
        stage = stage_root / name
        copy_tree(DEPS / rel, stage, SKIP.get(name, ()))
        finish(name, stage)
    shutil.rmtree(stage_root, ignore_errors=True)

    layer = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT, capture_output=True, text=True).stdout.strip()
    sdk_base = f"https://github.com/zephyrproject-rtos/sdk-ng/releases/download/v{ZEPHYR_SDK}"
    manifest = {
        "schema": 1,
        "version": args.version,
        "layerCommit": layer,
        "created": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "assets": assets,
        # Paths below the base archive's root; HAL modules are separate packages.
        "base": {"zephyr": "zephyr", "layer": "clickable",
                 "modules": [f"modules/{m}" for m in BASE_MODULES] + ["clickable"],
                 "requirements": "zephyr/scripts/requirements-base.txt"},
        "toolchains": {arch: {"sdk": ZEPHYR_SDK, "prefix": f"{tc}-",
                              "assets": {host: f"{sdk_base}/toolchain_gnu_{h}_{tc}.{ext}"
                                         for host, (h, ext) in SDK_HOSTS.items()}}
                       for arch, tc in SDK_TOOLCHAINS.items()},
        "boards": boards_manifest(),
    }
    path = out / f"zephyr-{args.version}.json"
    path.write_text(json.dumps(manifest, indent=1) + "\n")
    print(f"{path.name}: {len(manifest['boards'])} boards, {len(assets)} archives")


if __name__ == "__main__":
    main()
