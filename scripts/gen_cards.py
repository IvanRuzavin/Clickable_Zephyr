# SPDX-License-Identifier: Apache-2.0
"""MCU cards and the boards that take them (UNI-DS, Fusion, UNI Clicker...), for gen_boards.py.

Which MCU a card board has depends on the card, so the card is the Zephyr board and the board it
is plugged into is a Zephyr shield:

  west build -b mikroe_mcu_card_for_stm32_stm32f407zg --shield mikroe_uni_ds_v8

  boards/mikroe/<card>/                                   the MCU: clock, memory, watchdog
  boards/shields/<base>/boards/<card>.overlay             the peripherals on the socket pins, console
  mikrosdk/boards/<card>/shields/<base>/board.h, mikrosdk_board_map.h

Which card fits where is in scripts/boards/cards.json (match_necto.py). The pins come from
mikroSDK: board.h of the base (socket pin -> connector pin) and mcu_card.h (connector pin -> MCU).
"""
import json
import multiprocessing
import re

import gen_shields
import gen_socs

# STM32F1 and F37x ADCs run from APB2 through a prescaler of their own: at most 14 MHz.
STM32_ADC_CLOCK = {
    line: "&adc1 {\n\tclocks = <&rcc STM32_CLOCK(APB2, 9)>, <&rcc STM32_SRC_SYSCLK ADC_PRE(ADC_PRE_DIV_"
          f"{div})>;\n\tclock-names = \"adcx\", \"adc_pre\";\n}};"
    for line, div in (("f100", 2), ("f103", 6), ("f107", 4), ("f373", 4))}


def kconfig_defaults(header, board, more=""):
    """The base board has the UART: a console only when its shield chooses one."""
    chosen = "$(dt_chosen_enabled,zephyr$(comma)console)"
    return (f"# {header}\n\nif BOARD_{board.upper()}\n\n{more}{chr(10) if more else ''}"
            "# The console UART is on the board the card is plugged into (its shield).\n"
            "DT_CHOSEN_Z_CONSOLE := zephyr,console\n\n"
            + "\n".join(f"config {s}\n\tdefault y if $(dt_chosen_enabled,$(DT_CHOSEN_Z_CONSOLE))\n"
                        for s in ("SERIAL", "CONSOLE", "UART_CONSOLE"))
            + f"\nendif # BOARD_{board.upper()}\n")


_worker = None


def _run(card):
    return _worker(card)


class Cards:
    def __init__(self, shields, spec):
        """shields: gen_shields.Generator, which writes the maps and the index."""
        self.shields, self.gen, self.sdk = shields, shields.gen, shields.sdk
        data = json.loads((self.gen.ROOT / "scripts/boards/cards.json").read_text())
        self.cards = [{**c, "card": True, "codegrip": c["mcu"]} for c in data["cards"]]
        self.later = data["later"]
        self.bases, self.sockets = {}, {}
        for e in (e for e in spec["boards"] if e["kind"] == "base"):
            path = self.sdk / "bsp/board/include/boards" / e["mikrosdk"] / "board.h"
            order, _ = self.gen.parse_board_h(path)
            count = len({n for n in order if re.fullmatch(r"MIKROBUS_\d+", n)})
            shield = {"id": e["shield"], "name": e["name"], "necto": e["necto"], "sockets": count,
                      "source": f"bsp/board/include/boards/{e['mikrosdk']}/board.h", "base": True}
            if e.get("hint"):
                shield["hint"] = e["hint"]
            self.bases[e["shield"]] = (shield, gen_shields.defines(path), order)
            self.sockets[e["shield"]] = count

    def boards(self):
        global _worker
        _worker = self._one
        with multiprocessing.get_context("fork").Pool(min(6, multiprocessing.cpu_count())) as pool:
            for card, (index, report) in zip(self.cards, pool.imap(_run, self.cards)):
                self.shields.index[card["zephyr"]] = index
                self.shields.report += report
        for shield, _, _ in self.bases.values():         # finish() writes the shield files
            self.shields.shields.append((shield, [None] * shield["sockets"]))

    def _one(self, card):
        gen, name, index, report = self.gen, card["zephyr"], [], []
        stm32 = card["vendor"] == "stm32"
        if stm32:
            gen.gen_stm32_board(card, gen.Stm32(card), [], {}, {}, {}, [])
            path = gen.ROOT / "boards/mikroe" / card["dir"] / f"{name}.dts"
            dts = gen_socs.Dts(path, unused=True)
        else:
            gen.gen_soc_board(card, gen.Generated({**card, "kind": "generated"}, self.sdk), [], {}, {}, {})
        pins = gen_shields.defines(self.sdk / "bsp/board/include/mcu_cards" / card["mikrosdk"] / "mcu_card.h")
        for ident in card["bases"]:
            shield, base, order = self.bases[ident]

            def resolve(pin, base=base):
                for _ in range(8):
                    pin = base.get(pin) or pins.get(pin) or pin
                return pin if re.fullmatch(r"GPIO_\w+", pin) else None
            socks = [{p: resolve(f"MIKROBUS_{i}_{p}") for p in gen_shields.SOCKET_PINS} | {"index": i}
                     for i in range(1, shield["sockets"] + 1)]
            usb = {p: resolve(f"USB_UART_{p}") for p in ("TX", "RX")}
            if stm32:
                v = gen_shields.Stm32Board(dts, card["mcu"])
                blocks, maps, notes = gen_shields.plan_stm32(v, socks)
            else:
                v = gen.Generated({**card, "kind": "generated"}, self.sdk)
                nodes, maps, notes, _ = gen.plan(v, socks)
                blocks = v.overlay_blocks(nodes, socks) if hasattr(v, "enable") else \
                    v.port_blocks(socks) + [v.pins.block(n, i["kind"], i["pins"]) for n, i in nodes.items()]
            console, why = self.console(v, stm32, usb, maps, socks, blocks)
            if console:
                blocks.insert(0, f"/ {{\n\tchosen {{\n\t\t/* Console: {why}. */\n"
                                 f"\t\tzephyr,console = &{console};\n\t\tzephyr,shell-uart = &{console};\n\t}};\n}};")
            missing = [f"{s['index']}_{p}" for s in socks for p in gen_shields.SOCKET_PINS if not s[p]]
            if missing:
                notes.append("not routed: " + " ".join(missing))
            _, values = gen.parse_board_h(self.sdk / "bsp/board/include/boards" / shield["source"].split("/")[-2] / "board.h")
            keep = [n for n in order if n.startswith(("BOARD_", "LED", "BUTTON", "USB_UART_"))]
            values = {n: values[n] if n.startswith("BOARD_") else (resolve(n) or "HAL_PIN_NC", values[n][1])
                      for n in keep}
            self.shields.write(card, gen.ROOT / "mikrosdk/boards" / name / "shields" / ident, shield,
                               [{k: s[k] for k in gen_shields.SOCKET_PINS} for s in socks],
                               v, blocks, maps, keep, values)
            index.append({**{k: shield[k] for k in ("id", "name", "sockets", "necto", "hint", "base") if k in shield},
                          "works": {k: len(m) for k, m in maps.items()}})
            report.append((name, ident + "".join("; " + n for n in notes)))
        return index, report

    @staticmethod
    def console(v, stm32, usb, maps, socks, blocks):
        """(node, why): the base's USB-UART, else the last mikroBUS UART like on other boards."""
        used = dict((node, pin) for pin, node in maps["uart"])
        buses = {node for kind in ("spi", "i2c") for _, node in maps[kind]}
        if usb["TX"] and usb["RX"]:
            if stm32:
                hits = [(node, labels) for _, node, labels in v.bus("uart", usb)]
            else:
                hits = [(node, muxes) for node, muxes, _ in v.pins.bus("uart", {p: v.split(usb[p]) for p in usb})]
            for node, pins in hits:
                if node in used and used[node] != usb["TX"] or node in buses:
                    continue                             # a socket has it on other pins
                if node not in used:
                    blocks.append(f"&{node} {{\n\tpinctrl-0 = <{' '.join('&' + x for x in pins)}>;\n"
                                  '\tpinctrl-names = "default";\n\tcurrent-speed = <115200>;\n'
                                  '\tstatus = "okay";\n};' if stm32 else v.pins.block(node, "uart", pins))
                return node, "the base board's USB-UART"
        if maps["uart"]:
            pin, node = maps["uart"][-1]
            n = next(s["index"] for s in socks if s["TX"] == pin)
            return node, f"mikroBUS {n} UART: plug a USB UART click there, or build with -S rtt-console"
        return None, ""

    def markdown(self, bases):
        """docs/BOARDS.md section."""
        index = self.shields.index
        names = {k: s["name"] for k, (s, _, _) in self.bases.items()}
        rows = []
        for c in self.cards:
            works = {k: sum(s["works"][k] for s in index[c["zephyr"]]) for k in ("spi", "i2c", "uart", "adc", "pwm")}
            rows.append(f"| {c['name']} | `{c['zephyr']}` | {', '.join(names[s['id']] for s in index[c['zephyr']])} "
                        f"| GPIO, {', '.join(k.upper() for k, n in works.items() if n)} |")
        reasons = {}
        for c in self.later:
            reasons.setdefault(c["reason"], []).append(c["mcu"])
        return [f"## MCU cards ({len(self.cards)}) on the boards that take them ({len(bases)})", "",
                "The card is the Zephyr board, the board it is plugged into is a shield: "
                "`west build -b <card> --shield <board>`. The clock comes from the MCU's internal "
                "oscillator. The console is the board's USB-UART where the card reaches it, else the "
                "UART of the last mikroBUS socket that has one (see the overlay in `boards/shields/`). "
                "None has been run on hardware.", "",
                "| Board | `--shield` | mikroBUS | Cards |", "|---|---|---|---|", *bases, "",
                "| Card | `west build -b` | Fits | Works |", "|---|---|---|---|", *rows, "",
                f"Cards left out for now ({len(self.later)}):", "",
                *[f"- {why}: {', '.join(sorted(mcus))}." for why, mcus in reasons.items()], "",
                "Cards with PIC, dsPIC, AVR, TM4C, MSP432 and CEC1702 MCUs, and STM32 lines Zephyr does "
                "not have, cannot get a Zephyr board."]
