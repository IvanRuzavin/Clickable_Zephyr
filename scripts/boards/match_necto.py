#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Link NECTO boards to Zephyr boards in scripts/boards/boards.json.

Every entry gets "necto": [board uids] so a tool that knows a NECTO board (the VS Code
extension's setups) finds its Zephyr board. NECTO boards that Zephyr ships but that have no
mikroBUS mapping are added as kind "zephyr" (Zephyr's board as is, no Click mapping).

  python scripts/boards/match_necto.py --db <necto_db.db>

Boards that take MCU cards (kind "base") become Zephyr shields, and every card + MCU that Zephyr
has the exact chip for becomes a Zephyr board: scripts/boards/cards.json lists them with their
NECTO device uid and the bases they fit ("cards"), and the ones left out with the reason ("later").

Matching is by MCU plus a per-family naming rule (Nucleo, Discovery, ST eval, EK-RA, FPB,
GD32 eval/start, LPCXpresso, Silicon Labs STK, Xplained, NuMaker, FRDM...), never by name
similarity alone: two boards with the same MCU are often different PCBs.
"""
import argparse
import json
import re
import sqlite3
import sys
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[2]
ZEPHYR = ROOT / "deps" / "zephyr"
SPEC = ROOT / "scripts" / "boards" / "boards.json"
CARDS = ROOT / "scripts" / "boards" / "cards.json"
sys.path.insert(0, str(ROOT / "scripts"))
import gen_socs  # noqa: E402


def zephyr_boards():
    out = {}
    for f in (ZEPHYR / "boards").rglob("board.yml"):
        d = yaml.safe_load(f.read_text())
        for b in d.get("boards") or ([d["board"]] if "board" in d else []):
            if "extend" not in b:
                out[b["name"]] = {"full": b.get("full_name", ""),
                                  "socs": [s["name"] for s in b.get("socs", [])],
                                  "vendor": b.get("vendor", ""), "dir": f.parent}
    return out


# Main core of a multi-core board, the one NECTO's MCU entry programs and debugs.
MAIN_CORE = ("/m7", "/cm85", "/cpu0", "/m4", "/cm33")


def build_target(board, zb, mcu=""):
    """The -b value: the board name, or board/soc/core when Zephyr needs the core named."""
    ids = set()
    for f in zb[board]["dir"].glob("*.yaml"):
        try:
            d = yaml.safe_load(f.read_text())
        except yaml.YAMLError:
            continue
        if isinstance(d, dict) and d.get("identifier"):
            ids.add(d["identifier"])
    if not ids or board in ids:
        return board
    # Boards made with several SoCs: the one NECTO's board has.
    mine = [i for i in ids if mcu and soc_matches([i.split("/")[1]], mcu)]
    ids = mine or ids
    if len(ids) == 1:
        return next(iter(ids))
    for core in MAIN_CORE:
        hit = sorted(i for i in ids if i.endswith(core))
        if hit:
            return hit[0]
    return sorted(ids)[0]


def soc_matches(socs, dev):
    d = re.sub(r"^at(?=sam)", "", dev.lower().replace("-", ""))
    return any(re.match("^" + re.escape(s.lower()).replace("x", "."), d) for s in socs)


def rule_target(name, dev, zb):
    """Zephyr board for a NECTO board, or None. Only exact naming rules."""
    n = name.lower()
    d = dev.lower()
    cands = {z for z, v in zb.items() if soc_matches(v["socs"], dev)}

    def pick(*names):
        for z in names:
            if z in cands or (z in zb and not zb[z]["socs"]):
                return z
        return None
    m = re.search(r"nucleo[ -]?(?:32|64|144)?.*?stm32(\w+?)(?:-p)?\s+mcu", n) or \
        re.search(r"nucleo-144 development board with stm32(\w+)", n)
    if m:
        p = re.sub(r"(t6|t7|u6)$", "", m.group(1))
        return pick(f"nucleo_{p}", f"nucleo_{p}_p", f"nucleo_{p}_q", f"nucleo_{p}_q")
    m = re.match(r"discovery kit with stm32(\w+?)\s+mcu", n)
    if m:
        p = m.group(1)                                   # f469ni
        series = p[:-1]                                  # f469n
        hits = [z for z in cands if re.search(r"(disco|disc1|_dk)", z)]
        exact = [z for z in hits if p[:4] in z]
        return sorted(exact or hits)[0] if (exact or hits) else None
    m = re.match(r"evaluation board with stm32(\w+?)\s+mcu", n)
    if m:
        hits = sorted(z for z in cands if z.endswith("_eval") and m.group(1)[:4] in z)
        return hits[0] if hits else None
    m = re.match(r"evaluation kit for (r[ax]\w+?) mcu group", n)
    if m:
        return pick(f"ek_{m.group(1)}")
    m = re.match(r"fast prototyping board for (ra\w+?) mcu group", n) or \
        re.match(r"(ra\w+) fast prototyping board", n)
    if m:
        return pick(f"fpb_{m.group(1)}")
    m = re.match(r"renesas flexible motor control cpu board for (ra\w+)", n)
    if m:
        return pick(f"mck_{m.group(1)}")
    m = re.match(r"capacitive touch evaluation system for (ra\w+)", n)
    if m:
        return pick(f"rssk_{m.group(1)}")
    m = re.match(r"ai kit development platform with (ra\w+)", n)
    if m:
        return pick(f"aik_{m.group(1)}")
    m = re.match(r"gigadevice gd32(\w+?) (eval|start) board", n)
    if m:
        p = m.group(1)
        if not p.startswith(("e", "l", "vf", "a", "c", "f")):
            p = "f" + p                                  # GD32350R -> f350r
        if m.group(2) == "eval":
            return pick(f"gd32{p}_eval", f"gd32{p}v_eval" if p == "vf103" else "")
        return pick(f"gd32{p}_start", f"gd32{p}_starter")
    m = re.match(r"lpcxpresso\s*(\w+?)(?: development)? board", n) or \
        re.match(r"lpcxpresso board for lpc(\w+)", n)
    if m:
        return pick(f"lpcxpresso{m.group(1)}")
    m = re.match(r"frdm-(\w+) development board", n)
    if m:
        return pick(f"frdm_{m.group(1)}")
    stk = {"efm32wg starter kit": "efm32wg_stk3800", "efm32gg11 starter kit": "slstk3701a",
           "efm32 pg1 starter kit": "slstk3401a", "efm32pg12 starter kit": "slstk3402a",
           "efm32hg starter kit": "slstk3400a", "max32690 evaluation kit": "max32690evkit",
           "arduino uno r4 minima": "arduino_uno_r4"}
    if n in stk:
        return pick(stk[n])
    m = re.match(r"(sam \w+|samc21n|sam e70|sam v71) xplained (pro|ultra) evaluation kit", n)
    if m:
        chip = m.group(1).replace(" ", "")
        return pick(f"{chip}_xpro" if m.group(2) == "pro" else f"{chip}_xult",
                    f"{chip}_xplained" if m.group(2) == "ultra" else "")
    m = re.match(r"(mspm0\w+) launchpad development kit", n)
    if m:
        return pick(f"lp_{m.group(1)}")
    m = re.match(r"numaker (pfm m487|m2l31ki|m3351ki|m3334ki|gestureai m55m1|m55m1)$", n)
    if m:
        return pick({"pfm m487": "numaker_pfm_m487", "gestureai m55m1": "numaker_gai_m55m1"}
                    .get(m.group(1), "numaker_" + m.group(1)))
    return None


def card_support(mcu):
    """(gen_boards vendor, '') for an MCU Zephyr has the exact chip for, else (None, why not)."""
    m = mcu.lower()
    if m.startswith("stm32"):
        files = {f.name.lower() for f in (ZEPHYR / "dts/arm/st" / m[5:7]).glob("*.dtsi")}
        if len(m) > 10 and f"{m[:9]}x{m[10]}.dtsi" in files:
            return "stm32", ""
        if any(f.startswith(m[:9]) for f in files):
            return None, "Zephyr has this STM32 line, but not with this flash size"
    for vendor in ("nxp_kinetis", "gigadevice"):
        if any(mcu.startswith(p) for p in gen_socs.BOARDS[vendor].PARTS):
            return vendor, ""
    if m.startswith("mk"):
        return None, "Zephyr has no support for this Kinetis part"
    return None, None


def write_cards(db, spec):
    """cards.json: MCU cards of the base boards."""
    cards, later = {}, {}
    for base in (e for e in spec["boards"] if e["kind"] == "base"):
        for uid in base["necto"]:
            for device, name, cfg in db.execute(
                    "select d.uid, d.name, d.sdk_config from BoardToDevice b join Devices d "
                    "on d.uid = b.device_uid where b.board_uid = ?", (uid,)):
                cfg = json.loads(cfg or "{}")
                card, mcu = cfg.get("_MSDK_MCU_CARD_NAME_", "").lower(), cfg.get("MCU_NAME", "")
                if not card or not mcu:
                    continue
                vendor, why = card_support(mcu)
                if not vendor:
                    if why:
                        later[device] = {"name": name, "mcu": mcu, "reason": why}
                    continue
                ident = card if mcu.lower() in card else f"{card}_{mcu.lower()}"
                item = cards.setdefault(device, {
                    "mikrosdk": card, "name": name, "vendor": vendor, "mcu": mcu,
                    "zephyr": f"mikroe_{ident}", "dir": ident, "necto": device, "bases": []})
                if base["shield"] not in item["bases"]:
                    item["bases"].append(base["shield"])
    out = {"cards": sorted(cards.values(), key=lambda c: c["zephyr"]),
           "later": [later[d] for d in sorted(later)]}
    CARDS.write_text(json.dumps(out, indent=1) + "\n")
    print(f"{len(out['cards'])} MCU cards on {sum(len(c['bases']) for c in out['cards'])} base boards")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("--db", required=True, type=Path, help="NECTO necto_db.db")
    ap.add_argument("--mikrosdk", required=True, type=Path, help="mikrosdk_v2 checkout")
    args = ap.parse_args()
    folder_of = {}                                       # _MSDK_BOARD_NAME_ -> bsp folder
    for f in (args.mikrosdk / "bsp" / "board" / "include" / "boards").glob("*/board.cmake"):
        for m in re.finditer(r'STREQUAL\s+"(\w+)"', f.read_text(errors="ignore")):
            folder_of.setdefault(m.group(1), f.parent.name)
    zb = zephyr_boards()
    spec = json.loads(SPEC.read_text())
    db = sqlite3.connect(args.db)
    rows = db.execute("select uid, name, soldered_device, default_device, sdk_config from Boards")
    by_folder, by_target = {}, {}
    for e in spec["boards"]:
        by_folder[e["mikrosdk"].lower()] = e
        if e.get("zephyr"):
            by_target.setdefault(e["zephyr"], e)
    added = 0
    for uid, name, sold, dflt, cfg in rows:
        dev = sold or dflt or ""
        try:
            msdk = json.loads(cfg or "{}").get("_MSDK_BOARD_NAME_", "")
            folder = folder_of.get(msdk, "").lower()
        except ValueError:
            folder = ""
        entry = by_folder.get(folder)
        target = rule_target(name, dev, zb) if dev else None
        if entry is None and target and target in by_target and \
                by_target[target]["kind"] in ("upstream", "generated", "manual", "zephyr"):
            entry = by_target[target]                    # same Zephyr board, other NECTO name
        if entry is None and target:
            entry = {"mikrosdk": folder or uid, "name": name, "kind": "zephyr",
                     "vendor": zb[target]["vendor"], "zephyr": target, "mcu": dev,
                     "codegrip": dev}
            spec["boards"].append(entry)
            by_target[target] = entry
            added += 1
        if entry is not None:
            uids = entry.setdefault("necto", [])
            if uid not in uids:
                uids.append(uid)
    for entry in spec["boards"]:
        if entry["kind"] == "zephyr" and "target" not in entry:
            target = build_target(entry["zephyr"], zb, entry.get("mcu", ""))
            if target != entry["zephyr"]:
                entry["target"] = target
    SPEC.write_text(json.dumps(spec, indent=1) + "\n")
    write_cards(db, spec)
    linked = sum(1 for e in spec["boards"] if e.get("necto"))
    print(f"{added} Zephyr-only boards added; {linked} entries linked to NECTO boards")


if __name__ == "__main__":
    main()
