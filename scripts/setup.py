#!/usr/bin/env python3
"""
One-shot installer for the Clickable Zephyr workspace.

Works on Windows, Linux and macOS. Uses only the Python standard library,
so it runs on a fresh machine with nothing but Python >= 3.10 installed.

What it does (every step is idempotent: re-running is safe and fast):
  1. Checks host tools (git, cmake, ninja, dtc) and offers to install
     missing ones with the OS package manager (winget / apt / dnf /
     pacman / brew).
  2. Creates a Python virtual environment in ./.venv
  3. Installs `west` (Zephyr's meta-tool) into it.
  4. Turns this repository into a west workspace (.west/config).
  5. `west update`  -> clones Zephyr + needed modules into ./deps
  6. `west packages pip --install` -> Zephyr's Python requirements.
  7. `west sdk install` -> Zephyr SDK with the ARM toolchain only.
  8. `west zephyr-export` -> lets CMake find Zephyr.

Usage:
  python scripts/setup.py              # everything
  python scripts/setup.py --yes        # do not ask before installing host tools
  python scripts/setup.py --skip-sdk   # skip toolchain download (e.g. already installed)
  python scripts/setup.py --toolchains arm-zephyr-eabi riscv64-zephyr-elf
"""
from __future__ import annotations

import argparse
import os
import platform
import shutil
import subprocess
import sys
import venv
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VENV = ROOT / ".venv"
IS_WIN = os.name == "nt"
IS_MAC = sys.platform == "darwin"
SDK_VERSION = "1.0.1"   # Zephyr SDK matching Zephyr v4.5.x

MIN_PY = (3, 10)
MIN_CMAKE = (3, 20, 5)


# --------------------------------------------------------------------------- helpers
def info(msg: str) -> None:
    print(f"\n\033[1;36m==> {msg}\033[0m" if not IS_WIN else f"\n==> {msg}", flush=True)


def warn(msg: str) -> None:
    print(f"\033[1;33m[!] {msg}\033[0m" if not IS_WIN else f"[!] {msg}", flush=True)


def die(msg: str) -> None:
    print(f"\033[1;31m[x] {msg}\033[0m" if not IS_WIN else f"[x] {msg}", flush=True)
    sys.exit(1)


def run(cmd: list[str], **kw) -> None:
    print("   $ " + " ".join(str(c) for c in cmd), flush=True)
    subprocess.run([str(c) for c in cmd], check=True, **kw)


def venv_bin(name: str) -> Path:
    sub = "Scripts" if IS_WIN else "bin"
    exe = name + (".exe" if IS_WIN else "")
    return VENV / sub / exe


def ask(question: str, assume_yes: bool) -> bool:
    if assume_yes:
        return True
    try:
        return input(f"{question} [Y/n] ").strip().lower() in ("", "y", "yes")
    except EOFError:
        return True


def tool_version(tool: str) -> tuple[int, ...] | None:
    path = shutil.which(tool)
    if not path:
        return None
    try:
        out = subprocess.run([path, "--version"], capture_output=True, text=True).stdout
    except OSError:
        return None
    import re
    m = re.search(r"(\d+)\.(\d+)(?:\.(\d+))?", out)
    return tuple(int(x) for x in m.groups() if x is not None) if m else (0,)


# --------------------------------------------------------------------------- step 1
HOST_PACKAGES = {
    # tool:   {package manager: package name}
    "git":   {"winget": "Git.Git", "apt": "git", "dnf": "git", "pacman": "git", "brew": "git"},
    "cmake": {"winget": "Kitware.CMake", "apt": "cmake", "dnf": "cmake", "pacman": "cmake", "brew": "cmake"},
    "ninja": {"winget": "Ninja-build.Ninja", "apt": "ninja-build", "dnf": "ninja-build", "pacman": "ninja", "brew": "ninja"},
    # dtc is optional on Windows (Zephyr uses its Python devicetree library)
    "dtc":   {"apt": "device-tree-compiler", "dnf": "dtc", "pacman": "dtc", "brew": "dtc"},
}
OPTIONAL_TOOLS = {"dtc": "extra devicetree lint checks only"}

# Extra Linux packages Zephyr's docs list as host deps (needed by some samples/tools).
LINUX_EXTRAS = {
    "apt": ["gperf", "ccache", "dfu-util", "wget", "xz-utils", "file", "make", "libmagic1"],
    "dnf": ["gperf", "ccache", "dfu-util", "wget", "xz", "file", "make"],
    "pacman": ["gperf", "ccache", "dfu-util", "wget", "xz", "file", "make"],
}


def package_manager() -> str | None:
    if IS_WIN:
        return "winget" if shutil.which("winget") else None
    if IS_MAC:
        return "brew" if shutil.which("brew") else None
    for pm in ("apt", "dnf", "pacman"):
        if shutil.which(pm if pm != "apt" else "apt-get"):
            return pm
    return None


def check_host_tools(assume_yes: bool) -> None:
    info("Checking host tools")
    if sys.version_info < MIN_PY:
        die(f"Python {'.'.join(map(str, MIN_PY))}+ required, found {platform.python_version()}")
    print(f"   python  {platform.python_version()}  ok")

    missing = []
    optional_missing = []
    for tool in HOST_PACKAGES:
        if tool == "dtc" and IS_WIN:
            continue
        ver = tool_version(tool)
        if ver is None and tool in OPTIONAL_TOOLS:
            optional_missing.append(tool)
            print(f"   {tool:<7} missing (optional: {OPTIONAL_TOOLS[tool]})")
        elif ver is None:
            missing.append(tool)
            print(f"   {tool:<7} MISSING")
        elif tool == "cmake" and ver < MIN_CMAKE:
            missing.append(tool)
            print(f"   {tool:<7} {'.'.join(map(str, ver))}  too old (need {'.'.join(map(str, MIN_CMAKE))}+)")
        else:
            print(f"   {tool:<7} {'.'.join(map(str, ver))}  ok")

    pm = package_manager()
    if optional_missing and pm:
        pkgs = [HOST_PACKAGES[t][pm] for t in optional_missing if pm in HOST_PACKAGES[t]]
        sudo = "" if pm in ("winget", "brew") else "sudo "
        verb = {"apt": "apt-get install", "dnf": "dnf install", "pacman": "pacman -S", "brew": "install", "winget": "install"}[pm]
        warn(f"Optional, install later with: {sudo}{'brew ' if pm == 'brew' else ''}{verb} {' '.join(pkgs)}")
    if not missing:
        return

    pkgs = [HOST_PACKAGES[t][pm] for t in missing if pm and pm in HOST_PACKAGES[t]]
    if not pm or not pkgs:
        die("Missing tools: " + ", ".join(missing) + ". Please install them and re-run.")

    if pm == "winget":
        cmds = [["winget", "install", "--id", p, "-e", "--accept-source-agreements",
                 "--accept-package-agreements"] for p in pkgs]
    elif pm == "brew":
        cmds = [["brew", "install", *pkgs]]
    elif pm == "apt":
        cmds = [["sudo", "apt-get", "update"],
                ["sudo", "apt-get", "install", "-y", *pkgs, *LINUX_EXTRAS["apt"]]]
    elif pm == "dnf":
        cmds = [["sudo", "dnf", "install", "-y", *pkgs, *LINUX_EXTRAS["dnf"]]]
    else:
        cmds = [["sudo", "pacman", "-S", "--needed", "--noconfirm", *pkgs, *LINUX_EXTRAS["pacman"]]]

    print("\n   Will run:\n" + "\n".join("     " + " ".join(c) for c in cmds))
    if not ask("   Install missing host tools now?", assume_yes):
        die("Cannot continue without: " + ", ".join(missing))
    for c in cmds:
        run(c)

    if IS_WIN:
        warn("Tools installed with winget are on PATH only in NEW terminals.\n"
             "    Close this window, open a new one and run setup.bat again.")
        sys.exit(0)


# --------------------------------------------------------------------------- steps 2-8
def create_venv() -> None:
    info(f"Python virtual environment: {VENV}")
    if not venv_bin("python").exists():
        venv.EnvBuilder(with_pip=True, upgrade_deps=True).create(VENV)
    run([venv_bin("python"), "-m", "pip", "install", "-q", "--upgrade", "pip", "west"])


def west(*args: str) -> None:
    run([venv_bin("west"), *args], cwd=ROOT)


def init_workspace() -> None:
    info("Configuring west workspace (this repo = workspace root)")
    cfg = ROOT / ".west" / "config"
    cfg.parent.mkdir(exist_ok=True)
    cfg.write_text("[manifest]\npath = .\nfile = west.yml\n\n[zephyr]\nbase = deps/zephyr\n")
    print(f"   wrote {cfg.relative_to(ROOT)}")


def update_workspace() -> None:
    info("Fetching Zephyr and modules into ./deps (first run takes a few minutes)")
    west("update", "--narrow", "--fetch-opt=--depth=1")


def python_requirements() -> None:
    info("Installing Zephyr Python requirements")
    west("packages", "pip", "--install")


def install_sdk(toolchains: list[str]) -> None:
    info(f"Installing Zephyr SDK {SDK_VERSION} (toolchains: {', '.join(toolchains)})")
    west("sdk", "install", "--version", SDK_VERSION, "--toolchains", *toolchains)


def export_zephyr() -> None:
    info("Registering Zephyr with CMake")
    west("zephyr-export")


def print_next_steps() -> None:
    act = r".venv\Scripts\activate" if IS_WIN else "source .venv/bin/activate"
    print(f"""
============================================================================
 Done! Next steps (from {ROOT}):

   {act}
   west build -b mikroe_clicker_4_stm32f407vg samples/hello_world -p
   west codegrip          (CODEGRIP)   or   west flash   (J-Link)

 See README.md for flashing/debugging details.
============================================================================""")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-y", "--yes", action="store_true", help="install host tools without asking")
    ap.add_argument("--skip-host-check", action="store_true", help="do not check/install host tools")
    ap.add_argument("--skip-sdk", action="store_true", help="do not download the Zephyr SDK")
    ap.add_argument("--toolchains", nargs="+", default=["arm-zephyr-eabi"],
                    help="SDK toolchains to install (default: arm-zephyr-eabi)")
    args = ap.parse_args()

    os.chdir(ROOT)
    if not args.skip_host_check:
        check_host_tools(args.yes)
    create_venv()
    init_workspace()
    update_workspace()
    python_requirements()
    if not args.skip_sdk:
        install_sdk(args.toolchains)
    export_zephyr()
    print_next_steps()


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as e:
        die(f"Command failed (exit {e.returncode}): {' '.join(map(str, e.cmd))}")
    except KeyboardInterrupt:
        die("Interrupted")
