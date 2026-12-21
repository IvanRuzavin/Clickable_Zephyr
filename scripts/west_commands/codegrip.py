"""
`west codegrip`: program a Zephyr build with a MIKROE CODEGRIP (USB) using CodegripCmd.

  west codegrip                       # build/ -> zephyr.hex, auto-detect CODEGRIP
  west codegrip -d build/ips          # another build directory
  west codegrip --serial ME2020...    # pick a specific CODEGRIP
  west codegrip --target STM32F407VG     # override the MCU name
"""
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

from west.commands import WestCommand

# Zephyr board -> MCU name CODEGRIP knows. Written by scripts/gen_boards.py.
_TARGETS = Path(__file__).with_name("codegrip_targets.json")
BOARD_MCU = json.loads(_TARGETS.read_text()) if _TARGETS.exists() else {}

CANDIDATES = [
    Path.home() / "CODEGRIP/CODEGRIP_Suite/bin/CodegripCmd",
    Path("C:/Program Files/Mikroe/CODEGRIP/CodegripCmd.exe"),
    Path("C:/Program Files/MikroElektronika/CODEGRIP/CodegripCmd.exe"),
    Path("C:/MikroElektronika/CODEGRIP/CodegripCmd.exe"),
]


def find_cli():
    exe = shutil.which("CodegripCmd") or shutil.which("CodegripCmd.exe")
    if exe:
        return exe
    for c in CANDIDATES:
        if c.exists():
            return str(c)
    return None


class Codegrip(WestCommand):
    def __init__(self):
        super().__init__("codegrip", "flash with a MIKROE CODEGRIP", __doc__)

    def do_add_parser(self, parser_adder):
        p = parser_adder.add_parser(self.name, help=self.help, description=self.description)
        p.add_argument("-d", "--build-dir", default="build", help="Zephyr build directory")
        p.add_argument("--serial", help="CODEGRIP serial number (default: first one found)")
        p.add_argument("--target", help="MCU name as CODEGRIP knows it, e.g. STM32F407VG")
        p.add_argument("--cli", help="path to CodegripCmd")
        p.add_argument("--no-verify", action="store_true", help="skip verification")
        return p

    def do_run(self, args, unknown):
        cli = args.cli or os.environ.get("CODEGRIP_CLI") or find_cli()
        if not cli:
            self.die("CodegripCmd not found. Install the CODEGRIP Suite or pass --cli / set CODEGRIP_CLI.")

        build = Path(args.build_dir)
        hexfile = build / "zephyr" / "zephyr.hex"
        if not hexfile.exists():
            self.die(f"{hexfile} not found. Run `west build` first.")

        mcu = args.target
        if not mcu:
            cache = (build / "CMakeCache.txt").read_text(errors="ignore")
            m = re.search(r"^BOARD:STRING=([^/\n]+)", cache, re.M)
            board = m.group(1) if m else ""
            mcu = BOARD_MCU.get(board)
            if not mcu:
                self.die(f"Unknown MCU for board '{board}'. Pass --target.")

        serial = args.serial
        if not serial:
            out = subprocess.run([cli, "scan"], capture_output=True, text=True).stdout
            serials = re.findall(r"\b(ME\d{10,})\b", out)
            if not serials:
                self.die("No CODEGRIP found over USB. Is it connected?\n" + out)
            serial = serials[0]
            self.inf(f"Using CODEGRIP {serial}")

        cmd = [cli, "--comm", "USB", "--serialNo", serial, "--target", mcu, "--protocol", "SWD",
               "program", str(hexfile.resolve())]
        if not args.no_verify:
            cmd.append("--verify")
        self.inf(" ".join(cmd))
        rc = subprocess.run(cmd).returncode
        if rc != 0:
            self.die(f"CodegripCmd failed with exit code {rc}")
        self.inf("Done. Reset the board if the application does not start by itself.")
