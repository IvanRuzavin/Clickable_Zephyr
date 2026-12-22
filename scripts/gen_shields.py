# SPDX-License-Identifier: Apache-2.0
"""MIKROE click shields on Zephyr boards that have no mikroBUS socket, for gen_boards.py.

A shield is a Zephyr shield (west build --shield <id>, or -DSHIELD=<id>). Its sockets end up on
other MCU pins on every board, so each board gets:

  boards/shields/<shield>/boards/<board>.overlay          the peripherals on the socket pins
  mikrosdk/boards/<board>/shields/<shield>/board.h        mikroSDK pin names of the sockets
  mikrosdk/boards/<board>/shields/<shield>/mikrosdk_board_map.h
  scripts/boards/shields.json                             which boards take which shields

Where the pins come from: mikroSDK's shield.h (socket pin -> header pin) and board.h (header pin
-> MCU pin), and Zephyr's arduino_header nodes for the Arduino connector. Boards whose own
mikroBUS connector only Zephyr knows (mikrobus_header) get a mapping without a shield.
"""
import json
import multiprocessing
import re
from pathlib import Path

import gen_socs

SOCKET_PINS = ["AN", "RST", "CS", "SCK", "MISO", "MOSI", "PWM", "INT", "RX", "TX", "SCL", "SDA"]
BUS_PINS = {"spi": [("SCK", "sck"), ("MISO", "miso"), ("MOSI", "mosi")],
            "i2c": [("SCL", "scl"), ("SDA", "sda")], "uart": [("TX", "tx"), ("RX", "rx")]}
# Without these a socket is not usable.
ESSENTIAL = ["CS", "SCK", "MISO", "MOSI", "SCL", "SDA"]

# In the order they are offered: the shield made for the board first.
SHIELDS = [
    {"id": "mikroe_click_shield_nucleo_64", "name": "Click Shield for Nucleo-64",
     "mikrosdk": "shield_nucleo_64", "boards": "nucleo_64"},
    {"id": "mikroe_click_shield_nucleo_144", "name": "Click Shield for Nucleo-144",
     "mikrosdk": "shield_nucleo_144", "boards": "nucleo_144"},
    {"id": "mikroe_click_shield_nucleo_32", "name": "Click Shield for Nucleo-32",
     "mikrosdk": "shield_nucleo_32", "boards": "nucleo_32"},
    {"id": "mikroe_discovery_f3_shield", "name": "STM32F3 Discovery Shield",
     "mikrosdk": "shield_discovery_stm32f3", "boards": "discovery_with_stm32f303"},
    {"id": "mikroe_discovery_f4_shield", "name": "STM32F4 Discovery Shield",
     "mikrosdk": "shield_discovery_stm32f4", "boards": "discovery_with_stm32f407"},
    {"id": "mikroe_click_shield_arduino_uno", "name": "Click Shield for Arduino UNO",
     "hint": "RST on D2 and D3", "mikrosdk": "shield_for_arduino_uno", "arduino": True},
    {"id": "mikroe_arduino_uno_click_shield", "name": "Arduino UNO Click Shield",
     "hint": "RST on A3 and A2", "mikrosdk": "shield_arduino_uno_rev3", "arduino": True},
]
ARDUINO_PINS = [f"A{n}" for n in range(6)] + [f"D{n}" for n in range(16)]
# Zephyr vendor directory -> mikroSDK pin naming in gen_boards.Upstream.CFG
VENDORS = {"renesas": "renesas_ra", "arduino": "renesas_ra", "nuvoton": "nuvoton"}


def defines(path):
    return dict(re.findall(r"^\s*#define\s+(\w+)[ \t]+(\w+)", path.read_text(errors="ignore"), re.M))


def gpio_map(dts, label):
    """child pin -> (GPIO controller label, pin) of a connector node."""
    node = dts.node(label)
    if node is None or "gpio-map" not in node.props:
        return {}
    raw = node.props["gpio-map"].value
    cells = [int.from_bytes(raw[i:i + 4], "big") for i in range(0, len(raw), 4)]
    out = {}
    for i in range(0, len(cells) - 4, 5):                # <pin flags &gpio pin flags>
        parent = dts.dt.phandle2node.get(cells[i + 2])
        if parent is None or not parent.labels:
            return {}
        out[cells[i]] = (parent.labels[0], cells[i + 3])
    return out


def find_dts(zephyr, entry):
    """The .dts of the board target: nucleo_h755zi_q/stm32h755xx/m7 -> nucleo_h755zi_q_..._m7.dts."""
    target = entry.get("target", entry["zephyr"]).replace("/", "_")
    names = [target, entry["zephyr"]]
    parts = entry.get("target", "").split("/")
    if len(parts) == 3:
        names.insert(1, f"{parts[0]}_{parts[2]}")
    for name in names:
        hits = sorted(zephyr.glob(f"boards/**/{name}.dts"))
        if hits:
            return hits[0]
    return None


class Stm32Board:
    """Peripheral choice on an STM32 board of Zephyr's: what the board already routes to the
    pins, then peripherals it leaves off, then ones it enables on other pins but does not need."""
    name = "stm32"
    PORTS = "abcdefghijkz"

    def __init__(self, dts, mcu):
        self.dts, self.family = dts, mcu.lower()[5:7]
        labels = {}                                      # node -> {(signal, pin): label}
        for label in dts.dt.label2node:
            m = re.fullmatch(r"((?:lp)?u?s?art\d+|spi\d|i2c\d|adc\d?|tim\d+)_(\w+)_p([a-z])(\d+)", label)
            if m:
                node, signal, pin = m[1], m[2], (m[3], int(m[4]))
                if signal.endswith(("_slave", "_pwm_in")):
                    continue
                signal = re.sub(r"_(master|pwm_out)$|_master(?=_)", "", signal)
                labels.setdefault(node, {})[(signal, pin)] = label
        self.labels = labels
        chosen = dts.dt.root.nodes.get("chosen")
        self.chosen = set()
        for prop in (chosen.props.values() if chosen else []):
            try:
                self.chosen.add(prop.to_path())
            except Exception:                            # a string, not a node
                pass

    # --- pins ---
    def pin_names_h(self):
        ports = [p for p in self.PORTS if p != "z"]
        lines = ["#define MIKROSDK_GPIO_PORTS(X) " + " ".join(f"X(gpio{p})" for p in ports)]
        for i, p in enumerate(ports):
            lines += [f"#define GPIO_P{p.upper()}{n} MIKROSDK_PIN({i}, {n})" for n in range(16)]
            lines.append(f"#define GPIO_PORT_{p.upper()} ({i})")
        return lines

    @staticmethod
    def split(pin):
        m = re.fullmatch(r"GPIO_P([A-K])(\d+)", pin or "")
        return (m[1].lower(), int(m[2])) if m else None

    @staticmethod
    def pin_name(controller, pin):
        return f"GPIO_P{controller[4:].upper()}{pin}"

    # --- nodes ---
    def exists(self, node):
        return self.dts.node(node) is not None

    def routed(self, node):
        """pinctrl labels an enabled node has, None when it is off."""
        n = self.dts.node(node)
        if n is None or not self.dts.okay(n):
            return None
        return [x.labels[0] for x in n.props["pinctrl-0"].to_nodes()] if "pinctrl-0" in n.props else []

    def needed(self, node):
        """The board needs the node as it is: console, or a device on the bus."""
        n = self.dts.node(node)
        return n in self.chosen or any("compatible" in c.props and self.dts.okay(c)
                                       for c in n.nodes.values())

    def bus(self, kind, sock):
        """[(rank, node, labels)], best first."""
        roles = [(self.split(sock[r]), s) for r, s in BUS_PINS[kind] if self.split(sock[r])]
        if len(roles) < len(BUS_PINS[kind]):
            return []
        prefix = {"spi": r"spi", "i2c": r"i2c", "uart": r"(lp)?us?art"}[kind]
        hits = []
        for node, table in self.labels.items():
            if not re.fullmatch(prefix + r"\d+", node) or not self.exists(node):
                continue
            for remap in ("", "_remap1", "_remap2", "_remap3"):
                want = [table.get((s + remap, pin)) for pin, s in roles]
                if not all(want):
                    continue
                have = self.routed(node)
                if have is not None and set(want) <= set(have):
                    rank = 0
                elif have is None:
                    rank = 1
                elif not self.needed(node):
                    rank = 2
                elif kind == "i2c" and self.dts.node(node) not in self.chosen:
                    rank = 3                             # costs the board's own chips
                else:
                    continue
                hits.append(((rank, node.startswith("lp"), node), node, want))
        return sorted(hits)

    def adc(self, pin, used):
        """(node, label, channel): an ADC a socket already uses, one the board runs, any other."""
        hits = []
        for node in sorted(n for n in self.labels if n.startswith("adc")):
            real = node if self.exists(node) else node + "1"
            if self.exists(real):
                for (signal, p), label in sorted(self.labels[node].items()):
                    m = re.fullmatch(r"inp?(\d+)", signal)
                    if m and p == pin and int(m[1]) < 32:
                        hits.append(((real not in used, self.routed(real) is None, real),
                                     (real, label, int(m[1]))))
        return min(hits)[1] if hits else None

    def adc_clock(self, node):
        """Overlay lines that start an ADC the board leaves off: bus clock / 4, as Zephyr's
        boards of the same families do."""
        common = self.dts.node(node).parent
        if not common.labels or not common.labels[0].startswith("adc"):
            return None
        body = []
        own = "st,stm32f1-adc" in common.props["compatible"].to_strings()   # F1, F37x: no such properties
        if not own and self.family not in ("f2", "f4", "f7", "l1") and "st,adc-clock-source" not in common.props:
            body.append('st,adc-clock-source = "SYNC";')
        if not own and "st,adc-prescaler" not in common.props:
            body.append("st,adc-prescaler = <4>;")
        if not self.dts.okay(common):
            body.append('status = "okay";')
        return f"&{common.labels[0]} {{\n\t" + "\n\t".join(body) + "\n};" if body else None

    def timers(self, pin):
        """[(node, pwm child, label, channel, routed by the board)], best first."""
        hits = []
        for node, table in self.labels.items():
            if not node.startswith("tim"):
                continue
            timer = self.dts.node("timers" + node[3:])
            if timer is None or "pwm" not in timer.nodes:
                continue
            for (signal, p), label in table.items():
                m = re.fullmatch(r"ch(\d)(?:_remap\d)?", signal)
                if m and p == pin:
                    child = timer.nodes["pwm"]
                    on = self.dts.okay(child)
                    have = [x.labels[0] for x in child.props["pinctrl-0"].to_nodes()] if on else []
                    n = int(node[3:])
                    hits.append(((label not in have, on, n in (1, 8, 20), not self.wide(n), n),
                                 (n, label, int(m[1]), have if on else None)))
        return [h for _, h in sorted(hits)]

    def wide(self, n):
        """32-bit counter?"""
        return n in {"f0": (2,), "f1": (), "f3": (2,), "g0": (2,), "c0": (2,), "l0": (), "l1": (5,),
                     "u5": (2, 3, 4, 5), "h7": (2, 5, 23, 24)}.get(self.family, (2, 5))

    def prescaler(self, n):
        """About 8 MHz for 16-bit timers: 122 Hz .. 4 MHz."""
        if self.wide(n):
            return 0
        rcc = self.dts.node("rcc")

        def num(*names, default=1):
            return next((rcc.props[p].to_num() for p in names if p in rcc.props), default)
        fast = n in (1, 8, 9, 10, 11, 15, 16, 17, 20)
        div = num("apb2-prescaler", "d2ppre2", "ppre2", "apb1-prescaler", "apb-prescaler") if fast \
            else num("apb1-prescaler", "d2ppre1", "ppre1", "apb-prescaler")
        clock = num("clock-frequency", default=8000000) / num("ahb-prescaler", "hpre") / div
        return max(0, round(clock * (1 if div == 1 else 2) / 8e6) - 1)


def plan_stm32(v, socks):
    """Peripherals of the sockets: (overlay blocks, maps, notes)."""
    maps = {"spi": [], "i2c": [], "uart": [], "adc": [], "pwm": []}
    blocks, notes, used, adcs, pwms, claimed = [], [], {}, {}, {}, set()
    for sock in socks:
        i = sock["index"]
        for kind in ("spi", "i2c", "uart"):
            hits = [h for h in v.bus(kind, sock) if used.get(h[1], h[2]) == h[2]]
            if not hits:
                if v.split(sock[BUS_PINS[kind][0][0]]):
                    notes.append(f"mikroBUS {i}: no {kind.upper()} on " + "/".join(
                        f"{r}={sock[r]}" for r, _ in BUS_PINS[kind]))
                continue
            (rank, _, _), node, labels = hits[0]
            if node not in used and rank:
                body = [f"pinctrl-0 = <{' '.join('&' + x for x in labels)}>;",
                        'pinctrl-names = "default";']
                if kind == "uart":
                    body.append("current-speed = <115200>;")
                if kind == "i2c":
                    body.append("clock-frequency = <I2C_BITRATE_STANDARD>;")
                    # GPIOs for bus recovery on the board's pins
                    body += [f"/delete-property/ {p};" for p in ("scl-gpios", "sda-gpios")
                             if p in v.dts.node(node).props]
                blocks.append(f"&{node} {{\n\t" + "\n\t".join(body) + '\n\tstatus = "okay";\n};')
            if node not in used and rank == 3:
                notes.append(f"{node} moves to the sockets: the board's own chips on it stop working")
            used[node] = labels
            claimed |= {v.split(sock[r]) for r, _ in BUS_PINS[kind]}
            entry = (sock[BUS_PINS[kind][0][0]], node)
            if entry not in maps[kind]:
                maps[kind].append(entry)
            if v.dts.node(node) in v.chosen:
                notes.append(f"mikroBUS {i}: its UART is also the board's console")
        pin = v.split(sock["AN"])
        hit = v.adc(pin, adcs) if pin else None
        if hit:
            node, label, channel = hit
            adcs.setdefault(node, []).append(label)
            maps["adc"].append((sock["AN"], node, channel))
        elif pin:
            notes.append(f"mikroBUS {i}: no ADC on AN={sock['AN']}")
        pin = v.split(sock["PWM"])
        taken = {(n, ch) for n, items in pwms.items() for _, ch, _ in items}
        hits = [h for h in v.timers(pin) if (h[0], h[2]) not in taken] if pin else []
        hits.sort(key=lambda h: h[0] in pwms)            # one timer per socket: own frequency
        if hits:
            n, label, channel, have = hits[0]
            pwms.setdefault(n, []).append((label, channel, have))
            maps["pwm"].append((sock["PWM"], f"mikrosdk_pwm_tim{n}", channel, label))
        elif pin:
            notes.append(f"mikroBUS {i}: no timer channel on PWM={sock['PWM']}")
    for node, labels in adcs.items():
        on = v.routed(node) is not None
        have = v.routed(node) or []
        labels = [x for x in dict.fromkeys(labels) if x not in have]
        if not on and v.adc_clock(node):
            blocks.append(v.adc_clock(node))
        if labels:
            blocks.append(f"&{node} {{\n\tpinctrl-0 = <{' '.join('&' + x for x in have + labels)}>;\n"
                          '\tpinctrl-names = "default";\n' + ("" if on else '\tstatus = "okay";\n') + "};")
    order = {}
    for n, items in pwms.items():
        have = items[0][2] or []
        labels = have + [x[0] for x in items if x[0] not in have]
        order[n] = labels
        body = [f"\tmikrosdk_pwm_tim{n}: pwm {{"]
        if labels != have:
            body += [f"\t\tpinctrl-0 = <{' '.join('&' + x for x in labels)}>;",
                     '\t\tpinctrl-names = "default";', '\t\tstatus = "okay";']
        head = [] if have else [f"\tst,prescaler = <{v.prescaler(n)}>;", '\tstatus = "okay";', ""]
        blocks.append(f"&timers{n} {{\n" + "\n".join(head + body) + "\n\t};\n};")
    maps["pwm"] = [(p, node, ch, order[int(node[16:])].index(label)) for p, node, ch, label in maps["pwm"]]

    # Peripherals of the board on the sockets' pins that the shield does not use.
    pins = claimed | {v.split(s[p]) for s in socks for p in SOCKET_PINS} - {None}
    for node in sorted(v.labels):
        if node in used or node.startswith(("adc", "tim")):
            continue
        have = v.routed(node) if v.exists(node) else None
        mine = {pin for (_, pin), label in v.labels[node].items() if label in (have or [])}
        if mine & pins:
            if v.needed(node):
                notes.append(f"{node} of the board stays on " + ", ".join(
                    f"P{a.upper()}{b}" for a, b in sorted(mine & pins)))
            else:
                blocks.append(f"&{node} {{ /* on socket pins */\n\tstatus = \"disabled\";\n}};")
    for timer, node in [(n, v.dts.node("timers" + n[3:])) for n in sorted(v.labels) if n.startswith("tim")]:
        if node is None or "pwm" not in node.nodes or not v.dts.okay(node.nodes["pwm"]):
            continue
        have = [x.labels[0] for x in node.nodes["pwm"].props["pinctrl-0"].to_nodes()]
        mine = {pin for (_, pin), label in v.labels[timer].items() if label in have}
        if mine & claimed and int(timer[3:]) not in pwms:
            blocks.append(f"&timers{timer[3:]} {{ /* on bus pins of a socket */\n\tstatus = \"disabled\";\n}};")
    return blocks, maps, notes


# ----------------------------------------------------------------------------------------

def shield_pins(sdk, shield):
    """[{socket pin: header name}] of a shield: CN1_D38, or A0/D13 for the Arduino ones."""
    values = defines(sdk / "bsp/board/include/shields" / shield["mikrosdk"] / "shield.h")

    def resolve(name):
        for _ in range(8):
            if name not in values:
                break
            name = values[name]
        m = re.fullmatch(r"(?:HEADER|ARDUINO)_CONNECTOR_(\w+)", name)
        if not m:
            return None
        if shield["mikrosdk"] == "shield_arduino_uno_rev3":
            n = int(m[1][1:])                            # the UNO's own numbers: D14 is A0
            return m[1] if n < 14 else f"A{n - 14}"
        return {"SDA": "D14", "SCL": "D15"}.get(m[1], m[1])
    count = len({k for k in values if re.fullmatch(r"MIKROBUS_\d", k)})
    return [{p: resolve(f"MIKROBUS_{i}_{p}") for p in SOCKET_PINS} for i in range(1, count + 1)]


def board_header(sdk, entry, dts, v):
    """header name -> mikroSDK pin name of a board."""
    out = {}
    path = sdk / "bsp/board/include/boards" / entry.get("mikrosdk", "-") / "board.h"
    if path.exists():
        for name, pin in defines(path).items():
            m = re.fullmatch(r"(HEADER|ARDUINO)_CONNECTOR_(\w+)", name)
            if m and v.split(pin):
                key = {"SDA": "D14", "SCL": "D15"}.get(m[2], m[2]) if m[1] == "ARDUINO" else \
                    re.sub(r"^P(\d)_", r"CN\1_", m[2])
                if m[1] == "HEADER" and re.fullmatch(r"[AD]\d+", key):
                    continue                             # a numbering of the board's own
                out[key] = pin
    for i, (controller, pin) in gpio_map(dts, "arduino_header").items():
        if i < len(ARDUINO_PINS):
            out[ARDUINO_PINS[i]] = v.pin_name(controller, pin)
    for i, (controller, pin) in gpio_map(dts, "st_morpho_header").items():
        out[f"CN{1 if i < 72 else 2}_D{i % 72 + 1}"] = v.pin_name(controller, pin)
    # mikroSDK swaps two pin pairs on some Nucleo-144 boards; PH0 and PH1 are the oscillator's.
    if out.get("CN11_D51") == "GPIO_PH1":
        for a, b in (("CN11_D29", "CN11_D53"), ("CN11_D31", "CN11_D51")):
            out[a], out[b] = out.get(b), out.get(a)
    # Nucleo-64: which pins A4 and A5 are is a solder bridge option; Zephyr has ST's default.
    if "CN1_D38" in out and "A5" in out:
        out["CN1_D38"], out["CN1_D36"] = out["A5"], out["A4"]
    return out


_worker = None


def _run(entry):
    return _worker(entry)


class Generator:
    """gen: the gen_boards module (its writers and its non-STM32 board class)."""

    def __init__(self, gen, sdk):
        self.gen, self.sdk = gen, sdk
        self.shields = [(s, shield_pins(sdk, s)) for s in SHIELDS]
        self.index = {}                                  # zephyr board -> [{id, name, sockets}]
        self.report = []
        self.onboard = {}

    def vendor(self, entry, dts, path):
        if entry["vendor"] == "st":
            return Stm32Board(dts, entry["mcu"])
        key = VENDORS.get(entry["vendor"]) or \
            ("nxp_mcx" if "mcxa" in entry["zephyr"] else "nxp_lpc")
        v = self.gen.Upstream({**entry, "vendor": key, "dts": path.stem}, self.sdk)
        if key in ("nxp_lpc", "nxp_mcx"):                # two to six ports, depending on the part
            v.ports = "".join(n for n in "012345" if dts.node("gpio" + n))
        # ioport2 / gpioc / gpio0 -> port character of the pin name
        v.pin_name = lambda controller, pin: v.fmt.format(
            P=(re.sub(r"\D", "", controller) and f"{int(re.sub(r'[^0-9]', '', controller)):X}")
            or controller[-1].upper(), n=pin)
        return v

    def plan(self, entry, dts, path, socks):
        v = self.vendor(entry, dts, path)                # fresh: planning keeps state
        if isinstance(v, Stm32Board):
            return v, *plan_stm32(v, socks)

        def attempt(v):
            nodes, maps, notes, _ = self.gen.plan(v, socks)
            return v, v.overlay_blocks(nodes, socks), maps, notes, nodes
        first = attempt(v)
        if v.pins and any(": no " in n for n in first[3]):
            # Again with what the board enables but does not need, unless a socket uses it.
            chosen = Stm32Board(dts, " " * 8).chosen
            again = self.vendor(entry, dts, path)
            nodes = [n for n in dts.dt.node_iter() if n.labels and "pinctrl-0" in n.props and dts.okay(n)]
            again.take = [x for n in nodes for x in n.labels
                          if x not in first[4] and not {n, *n.nodes.values()} & chosen
                          and not any("compatible" in c.props and dts.okay(c) and c.labels[:1] != [x]
                                      and c.name.split("@")[0] not in ("uart", "spi", "i2c", "pwm")
                                      for c in n.nodes.values())]
            again.busy = again._busy_pins()
            second = attempt(again)
            if sum(": no " in n for n in second[3]) < sum(": no " in n for n in first[3]):
                first = second
        return first[:4]

    def board(self, entry):
        name = entry["zephyr"]
        path = find_dts(self.gen.ZEPHYR, entry)
        text = path.read_text() if path else ""
        if not path or entry["vendor"] not in ("st", "nxp", *VENDORS):
            return
        dts = gen_socs.Dts(path, unused=True)
        v = self.vendor(entry, dts, path)
        header = board_header(self.sdk, entry, dts, v)
        order, values = [], {}
        board_h = self.sdk / "bsp/board/include/boards" / entry.get("mikrosdk", "-") / "board.h"
        if board_h.exists():
            order, values = self.gen.parse_board_h(board_h)
            order = [n for n in order if n.startswith(("BOARD_", "LED", "BUTTON", "USB_UART_"))]
        base = self.gen.ROOT / "mikrosdk/boards" / name

        own = gpio_map(dts, "mikrobus_header")
        if own:
            sock = {p: v.pin_name(*own[i]) if i in own else None for i, p in enumerate(SOCKET_PINS)}
            vv, blocks, maps, notes = self.plan(entry, dts, path, [{**sock, "index": 1}])
            if maps["spi"] or maps["i2c"]:
                self.write(entry, base, None, [sock], vv, blocks, maps, order, values)
                self.onboard[name] = (maps, notes, 1)
                self.report.append((name, "own mikroBUS connector" + "".join("; " + n for n in notes)))
                return                                   # has a socket: no shield needed
            else:
                self.report.append((name, "own mikroBUS connector: not mapped, no SPI and no I2C"))

        flash = dts.node("flash0")
        if flash is not None and "reg" in flash.props and flash.props["reg"].to_nums()[-1] < 32 * 1024:
            self.report.append((name, "no click shield: less than 32 KB of flash, too small for a Click example"))
            return
        for shield, sockets in self.shields:
            if shield.get("boards") and shield["boards"] not in entry.get("mikrosdk", ""):
                continue
            socks = [{p: header.get(h) for p, h in s.items()} for s in sockets]
            missing = [f"{i}_{p}" for i, s in enumerate(socks, 1) for p in SOCKET_PINS if not s[p]]
            if any(m.split("_")[1] in ESSENTIAL for m in missing):
                if len(missing) < 12 * len(socks):
                    self.report.append((name, f"{shield['id']}: not offered, unknown pins {' '.join(missing)}"))
                continue
            vv, blocks, maps, notes = self.plan(
                entry, dts, path, [{**s, "index": i} for i, s in enumerate(socks, 1)])
            if missing:
                notes.append("not routed: " + " ".join(missing))
            if not maps["spi"] and not maps["i2c"]:
                self.report.append((name, f"{shield['id']}: not offered, no SPI and no I2C"))
                continue
            self.write(entry, base / "shields" / shield["id"], shield, socks, vv, blocks, maps, order, values)
            item = {"id": shield["id"], "name": shield["name"], "sockets": len(socks),
                    "works": {k: len(m) for k, m in maps.items()}}
            if shield.get("hint"):
                item["hint"] = shield["hint"]
            self.index.setdefault(name, []).append(item)
            self.report.append((name, shield["id"] + "".join("; " + n for n in notes)))

    def boards(self, entries):
        """All boards, several at a time: each writes only files of its own."""
        global _worker
        _worker = self._one                              # inherited by the forked processes
        with multiprocessing.get_context("fork").Pool(min(6, multiprocessing.cpu_count())) as pool:
            for index, onboard, report in pool.imap(_run, entries):
                self.index.update(index)
                self.onboard.update(onboard)
                self.report += report

    def _one(self, entry):
        self.index, self.onboard, self.report = {}, {}, []
        self.board(entry)
        return self.index, self.onboard, self.report

    def write(self, entry, mdir, shield, socks, v, blocks, maps, order, values):
        gen, name = self.gen, entry["zephyr"]
        title = f"{shield['name']} on {entry['name']}" if shield else entry["name"]
        mdir.mkdir(parents=True, exist_ok=True)
        gen.write_pins(gen.ROOT / "mikrosdk/boards" / name / "mikrosdk_pins.h", v)
        order, values = list(order), dict(values)
        for i, sock in enumerate(socks, 1):
            order.append(f"MIKROBUS_{i}")
            values[f"MIKROBUS_{i}"] = (str(i), "")
            for p in SOCKET_PINS:
                order.append(f"MIKROBUS_{i}_{p}")
                values[f"MIKROBUS_{i}_{p}"] = (sock[p] or "HAL_PIN_NC", "" if sock[p] else "// not routed")
        source = shield.get("source") or f"bsp/board/include/shields/{shield['mikrosdk']}/shield.h" if shield else \
            "the board's mikrobus_header in Zephyr"
        gen.write_board_h(mdir / "board.h", source, title, order, values)
        gen.write_map(mdir / "mikrosdk_board_map.h", title, maps)
        body = f"/*\n * {title}: the peripherals on its mikroBUS pins.\n * {gen.GENERATED}.\n" \
               f" * {gen.HEADER}\n */\n\n" + "\n\n".join(dict.fromkeys(blocks)) + "\n"
        if shield:
            target = entry.get("target", name).replace("/", "_")
            ov = gen.ROOT / "boards/shields" / shield["id"] / "boards" / f"{target}.overlay"
        else:
            ov = gen.SNIPPET_DIR / "boards" / f"{name}.overlay"
        ov.parent.mkdir(parents=True, exist_ok=True)
        if blocks or shield:
            ov.write_text(body)

    def finish(self):
        """The shields themselves and the index."""
        gen = self.gen
        for shield, sockets in self.shields:
            if not any(s["id"] == shield["id"] for items in self.index.values() for s in items):
                continue
            d = gen.ROOT / "boards/shields" / shield["id"]
            symbol = "SHIELD_" + shield["id"].upper()
            (d / "Kconfig.shield").write_text(
                f"# {gen.HEADER}\n\nconfig {symbol}\n\tdef_bool $(shields_list_contains,{shield['id']})\n")
            (d / "shield.yml").write_text(
                f"shield:\n  name: {shield['id']}\n  full_name: {shield['name']}\n  vendor: mikroe\n"
                "  supported_features:\n    - gpio\n    - spi\n    - i2c\n    - uart\n    - adc\n    - pwm\n")
            (d / f"{shield['id']}.overlay").write_text(
                f"/*\n * {shield['name']}: {len(sockets)} mikroBUS sockets for Click boards.\n"
                " * Which MCU pins they are depends on the board: see boards/ and, for the mikroSDK\n"
                f" * layer, mikrosdk/boards/<board>/shields/.\n * {gen.HEADER}\n */\n")
        out = gen.ROOT / "scripts/boards/shields.json"
        index = {b: [{k: v for k, v in s.items() if k != "works"} for s in items]
                 for b, items in sorted(self.index.items())}
        out.write_text(json.dumps({"shields": index,
                                   "own_mikrobus": sorted(self.onboard)}, indent=1) + "\n")
