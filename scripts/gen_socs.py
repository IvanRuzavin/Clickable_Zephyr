# SPDX-License-Identifier: Apache-2.0
"""Pin functions and board parts of the non-STM32 vendors, for gen_boards.py.

Two layers:

  Pins subclasses   which peripheral reaches a pin, read from the vendor's own tables (the pinctrl
                    headers of the HAL modules; mikroSDK's mcu_definitions.h for Renesas RA, whose
                    HAL has no such table), and the devicetree text that routes and enables it.
                    Used for PWM/ADC on Zephyr's own boards and for everything on generated ones.
  Board subclasses  what a generated board needs besides: SoC dtsi, clocks, Kconfig, runners.
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEPS = ROOT / "deps"
ZEPHYR = DEPS / "zephyr"
HAL = DEPS / "modules/hal"
sys.path.insert(0, str(ZEPHYR / "scripts/dts/python-devicetree/src"))
from devicetree import dtlib  # noqa: E402

ROLES = {"spi": [("SCK", "sck"), ("MISO", "miso"), ("MOSI", "mosi")],
         "i2c": [("SCL", "scl"), ("SDA", "sda")], "uart": [("TX", "tx"), ("RX", "rx")]}


# ----------------------------------------------------------------------------------------
# Devicetree and C preprocessor
# ----------------------------------------------------------------------------------------

def _cpp(source, *flags):
    """Run the C preprocessor on devicetree source with Zephyr's and the HALs' include paths."""
    dirs = [ZEPHYR / d for d in ("include", "include/zephyr", "dts/common", "dts/vendor",
                                 "dts/arm", "dts/rx", "dts/riscv", "dts")]
    dirs += [d for hal in sorted(HAL.iterdir()) for d in (hal / "dts", hal / "include")]
    cmd = ["gcc", "-E", "-nostdinc", "-undef", "-D__DTS__", "-x", "assembler-with-cpp", *flags,
           *(f"-I{d}" for d in dirs if d.is_dir())]
    if isinstance(source, Path):
        r = subprocess.run([*cmd, str(source)], capture_output=True, text=True)
    else:
        r = subprocess.run([*cmd, "-"], input=source, capture_output=True, text=True)
    if r.returncode:
        raise SystemExit(f"cpp failed:\n{r.stderr[:2000]}")
    return r.stdout


class Dts:
    """A board's (or SoC's) devicetree: node lookup by label, and the macros it can use."""

    def __init__(self, source, unused=False):
        text = _cpp(source, "-P")
        if unused:                                       # STM32's pinctrl lists every pin
            text = text.replace("/omit-if-no-ref/", "")
        with tempfile.NamedTemporaryFile("w", suffix=".dts") as f:
            f.write(text)
            f.flush()
            self.dt = dtlib.DT(f.name)
        self.macros = re.findall(r"^#define (\w+)", _cpp(source, "-dM"), re.M)

    def node(self, label):
        return self.dt.label2node.get(label)

    def compat(self, label):
        n = self.node(label)
        return n.props["compatible"].to_strings() if n and "compatible" in n.props else []

    def num(self, label, prop, default=None):
        n = self.node(label)
        return n.props[prop].to_num() if n and prop in n.props else default

    def okay(self, node):
        """True if the node and everything above it is enabled."""
        node = self.node(node) if isinstance(node, str) else node
        while node is not None:
            if "status" in node.props and node.props["status"].to_string() not in ("okay", "ok"):
                return False
            node = node.parent
        return True

    def free_irqs(self, count, taken=()):
        """RA interrupt (ICU) slots nothing in the devicetree uses, else nothing enabled uses.
        The highest ones, which boards hand out last."""
        used_any, used_on = set(taken), set(taken)
        for n in self.dt.node_iter():
            if "interrupts" in n.props and n.parent and n.name != "timer":
                nums = set(n.props["interrupts"].to_nums()[::2])
                used_any |= nums
                if self.okay(n):
                    used_on |= nums
        for used in (used_any, used_on):
            free = [i for i in range(self.irq_slots - 1, -1, -1) if i not in used]
            if len(free) >= count:
                return sorted(free[:count])
        raise SystemExit("no free interrupt slots")

    irq_slots = 96


def refs(names):
    return ", ".join(f"<{n}>" for n in names)


# ----------------------------------------------------------------------------------------
# Pin functions
# ----------------------------------------------------------------------------------------

class Pins:
    """funcs: (port, pin) -> [(kind, node label, signal, pinmux value)]."""
    pinmux = "pinmux"                                    # property that holds the pins of a group
    group = "group0"
    group_props = {}                                     # kind ("" = any) -> extra properties
    adc_ok = ()                                          # ADC drivers mikrosdk/src/adc.c can set up

    def __init__(self, dts, mcu, sdk=None):
        self.dts, self.mcu, self.sdk = dts, mcu, sdk
        self.irqs = []
        self.funcs = {}
        for pin, kind, node, signal, mux in self.table():
            if dts.node(node) is not None:
                self.funcs.setdefault(pin, []).append((kind, node, signal, mux))

    def table(self):
        raise NotImplementedError

    # --- lookup: [(node, [pinmux values], channel or None)], best first ---
    def bus(self, kind, pins):
        """Nodes of a kind that reach all the socket's pins. pins: role -> (port, pin)."""
        roles = [(pins[r], sig) for r, sig in ROLES[kind] if pins.get(r)]
        if len(roles) < 2:
            return []
        per_role = [{n: m for k, n, s, m in self.funcs.get(p, []) if k == kind and s == sig}
                    for p, sig in roles]
        return [(n, [r[n] for r in per_role], None) for n in sorted(per_role[0])
                if all(n in r for r in per_role)]

    def pwm(self, pin):
        hits = [(n, [m], int(s)) for k, n, s, m in self.funcs.get(pin, []) if k == "pwm"]
        return sorted(hits, key=lambda h: (self.pwm_rank(h[0]), h[0]))

    def pwm_rank(self, node):
        return 0

    def adc(self, pin):
        return [(n, [m], int(s)) for k, n, s, m in self.funcs.get(pin, [])
                if k == "adc" and set(self.dts.compat(n)) & set(self.adc_ok)]

    # --- devicetree text ---
    def label(self, node, kind):
        """Label the maps use for a node (a child node on some vendors)."""
        return node

    def pin_group(self, node, kind, muxes, name=None):
        name = name or f"mikrosdk_{node}_default"
        props = [p + ";" for p in self.group_props.get("", []) + self.group_props.get(kind, [])]
        body = f"{self.pinmux} = " + ",\n\t\t\t\t ".join(f"<{m}>" for m in muxes) + ";"
        return (f"&pinctrl {{\n\t{name}: {name} {{\n\t\t{self.group} {{\n\t\t\t"
                + "\n\t\t\t".join([body, *props]) + "\n\t\t};\n\t};\n};")

    def props(self, node, kind, muxes):
        """Vendor properties of an enabled node."""
        return []

    def block(self, node, kind, muxes, keep=()):
        """Pin group and enabled node. keep: pin groups the board already gives the node."""
        name = f"mikrosdk_{node}_default"
        groups = " ".join(f"&{g}" for g in [*keep, name])
        lines = [f"pinctrl-0 = <{groups}>;", 'pinctrl-names = "default";']
        if not keep:
            lines += self.props(node, kind, muxes)
            if kind == "uart":
                lines.append("current-speed = <115200>;")
            if kind == "i2c":
                lines.append("clock-frequency = <I2C_BITRATE_STANDARD>;")
        lines.append('status = "okay";')
        return (self.pin_group(node, kind, muxes) + f"\n\n&{node} {{\n\t"
                + "\n\t".join(lines) + "\n};")


class ChildPins(Pins):
    """Vendors whose driver binds to a child of the peripheral node (uart, spi, pwm)."""

    def child(self, node, kind):
        return None

    def label(self, node, kind):
        return f"{node}_{self.child(node, kind)}" if self.child(node, kind) else node

    def block(self, node, kind, muxes, keep=()):
        child = self.child(node, kind)
        text = super().block(node, kind, muxes, keep)
        if not child:
            return text
        inner = "\t\tcurrent-speed = <115200>;\n" if kind == "uart" else ""
        text = text.replace("\tcurrent-speed = <115200>;\n", "")
        return text[:-3] + (f"\n\n\t{self.label(node, kind)}: {child} {{\n{inner}"
                            '\t\tstatus = "okay";\n\t};\n};')


class KinetisPins(Pins):
    group_props = {"": ['drive-strength = "low"', 'slew-rate = "fast"'],
                   "i2c": ["drive-open-drain"]}
    adc_ok = ("nxp,kinetis-adc16",)
    SIGNALS = {"SCK": "sck", "SIN": "miso", "SOUT": "mosi", "SCL": "scl", "SDA": "sda",
               "TX": "tx", "RX": "rx"}
    KINDS = {"SPI": "spi", "I2C": "i2c", "UART": "uart", "LPUART": "uart"}
    FTM_GATES = {"k2x": {"ftm3": "0x103C, 6"},           # SIM gate of each FTM's bus clock
                 "": {"ftm0": "0x103C, 24", "ftm1": "0x103C, 25", "ftm2": "0x103C, 26",
                      "ftm3": "0x1030, 25"}}

    def table(self):
        for m in self.dts.macros:
            f = re.fullmatch(r"([A-Z0-9]+?)(\d+)_(\w+)_PT([A-E])(\d+)", m)
            if not f:
                continue
            base, n, sig, pin = f[1], f[2], f[3], (f[4].lower(), int(f[5]))
            if base in self.KINDS and sig in self.SIGNALS:
                yield pin, self.KINDS[base], f"{base.lower()}{n}", self.SIGNALS[sig], m
            elif base == "FTM" and re.fullmatch(r"CH\d", sig):
                yield pin, "pwm", f"ftm{n}", sig[2:], m
            elif base == "ADC" and re.fullmatch(r"SE\d+", sig):   # SE4a/SE4b need channel mux
                yield pin, "adc", f"adc{n}", sig[2:], m

    def props(self, node, kind, muxes):
        if kind != "pwm":
            return []
        line = "k2x" if self.mcu.startswith("MK22") else ""
        gate = self.FTM_GATES[line].get(node) or self.FTM_GATES[""][node]
        return ['compatible = "nxp,ftm-pwm";', "#pwm-cells = <3>;",
                "/* Bus clock / 8: 16-bit counter, about 115 Hz and up at 60 MHz. */",
                'clock-source = "system";',
                f"clocks = <&sim KINETIS_SIM_CLOCK(KINETIS_SIM_BUS_CLK, {gate})>;",
                "prescaler = <8>;"]


class RaPins(ChildPins):
    """Renesas RA: functions from mikroSDK's mcu_definitions.h (SCI0_SCK_P412_AF4)."""
    pinmux = "psels"
    group = "group1"
    group_props = {"i2c": ['drive-strength = "medium"'], "adc": ["renesas,analog-enable"]}
    adc_ok = ("renesas,ra-adc12",)

    def __init__(self, dts, mcu, sdk=None):
        series = f"ra{mcu[4:7].lower()}"
        dts.irq_slots = int(re.search(r"config NUM_IRQS\s+default (\d+)", (
            ZEPHYR / "soc/renesas/ra" / series / "Kconfig.defconfig").read_text())[1])
        super().__init__(dts, mcu, sdk)

    def table(self):
        path = self.sdk / "targets/arm/mikroe/common/include/mcu_definitions/RENESAS" / self.mcu \
            / "mcu_definitions.h"
        for f in re.finditer(r"^#define (TIM|SCI|SPI|I2C|ADC)(\d+)_(?:(\w+)_)?P([0-9A-F])(\d\d)"
                             r"_(\w+)", path.read_text(), re.M):
            base, n, sig, port, num, rest = f.groups()
            pin = (port.lower(), int(num))
            sel = f"{int(port, 16)}, {int(num)}"
            if base == "TIM" and (t := re.fullmatch(r"CH([AB])_AF([23])", rest)):
                yield (pin, "pwm", f"pwm{n}", str("AB".index(t[1])),
                       f"RA_PSEL(RA_PSEL_GPT{int(t[2]) - 2}, {sel})")
            elif base == "SCI" and rest == ("AF4", "AF5")[int(n) % 2]:   # RA_PSEL_SCI_n
                mux = f"RA_PSEL(RA_PSEL_SCI_{n}, {sel})"
                if sig in ("SCK", "MISO", "MOSI"):
                    yield pin, "spi", f"sci{n}", sig.lower(), mux
                elif sig in ("TX", "RX"):
                    yield pin, "uart", f"sci{n}", sig.lower(), mux
            elif base == "SPI" and rest == "AF6" and sig in ("SCK", "MISO", "MOSI"):
                yield pin, "spi", f"spi{n}", sig.lower(), f"RA_PSEL(RA_PSEL_SPI, {sel})"
            elif base == "I2C" and rest == "AF7" and sig in ("SCL", "SDA"):
                yield pin, "i2c", f"iic{n}", sig.lower(), f"RA_PSEL(RA_PSEL_I2C, {sel})"
            elif base == "ADC" and (t := re.fullmatch(r"AN(\d+)", rest)):
                ch = int(t[1]) % 100
                if self.dts.num(f"adc{n}", "channel-available-mask", ~0) >> ch & 1:
                    yield pin, "adc", f"adc{n}", str(ch), f"RA_PSEL(RA_PSEL_ADC, {sel})"

    def child(self, node, kind):
        return kind if node.startswith("sci") else None

    def _irqs(self, count):
        got = self.dts.free_irqs(count, self.irqs)
        self.irqs += got
        return got

    def props(self, node, kind, muxes):
        out = []
        if kind == "i2c":
            out += ["#address-cells = <1>;", "#size-cells = <0>;"]
        names = [] if kind == "adc" else ["gtioca", "overflow"] if kind == "pwm" else \
            ["rxi", "txi", "tei", "eri"]
        if names and "interrupts" not in self.dts.node(node).props:
            out += ["interrupts = " + ", ".join(f"<{i} 1>" for i in self._irqs(len(names))) + ";",
                    "interrupt-names = " + ", ".join(f'"{n}"' for n in names) + ";"]
        if kind == "pwm":
            out.append("divider = <RA_PWM_SOURCE_DIV_16>;")
        return out


class NuvotonPins(Pins):
    """M46x / M55M1 (PG0MFP_UART1_TXD) and M48x (UART2_TXD_PE14)."""
    adc_ok = ("nuvoton,numaker-adc",)
    SIGNALS = {"spi": {"CLK": "sck", "MISO": "miso", "MOSI": "mosi"},
               "i2c": {"SCL": "scl", "SDA": "sda"}, "uart": {"TXD": "tx", "RXD": "rx"}}

    def table(self):
        for m in self.dts.macros:
            f = re.fullmatch(r"P([A-J])(\d+)MFP_([A-Z0-9]+?)(\d+)_(\w+)", m)
            if f:
                port, num, base, n, sig = f.groups()
            elif f := re.fullmatch(r"([A-Z0-9]+?)(\d+)_(\w+)_P([A-J])(\d+)", m):
                base, n, sig, port, num = f.groups()
            else:
                continue
            pin, kind = (port.lower(), int(num)), base.lower()
            if sig in self.SIGNALS.get(kind, {}):
                yield pin, kind, f"{kind}{n}", self.SIGNALS[kind][sig], m
            elif base in ("EPWM", "EADC") and re.fullmatch(r"CH\d+", sig):
                yield pin, base[1:].lower(), f"{kind}{n}", sig[2:], m


class SamD21Pins(Pins):
    """SERCOM pads take any role; which pads work together depends on the driver."""
    group = "group1"
    DOPO = {(0, 1): 0, (2, 3): 1, (3, 1): 2, (0, 3): 3}  # (MOSI pad, SCK pad) -> DOPO

    def table(self):
        for m in self.dts.macros:
            if f := re.fullmatch(r"P([AB])(\d+)([A-H])_(SERCOM|TCC)(\d)_(PAD|WO)(\d)", m):
                pin, node, k = (f[1].lower(), int(f[2])), f"{f[4].lower()}{f[5]}", int(f[7])
                if f[4] == "SERCOM":
                    yield pin, "sercom", node, str(k), m
                elif k < self.dts.num(node, "channels", 0):
                    yield pin, "pwm", node, str(k), m

    def _pads(self, pin):
        return {n: (int(s), m) for k, n, s, m in self.funcs.get(pin, []) if k == "sercom"}

    def bus(self, kind, pins):
        roles = [r for r, _ in ROLES[kind]]
        if not all(pins.get(r) for r in roles):
            return []
        per = [self._pads(pins[r]) for r in roles]
        out = []
        for n in sorted(per[0]):
            if not all(n in p for p in per):
                continue
            pad = [p[n][0] for p in per]
            fits = {"spi": lambda: (pad[2], pad[0]) in self.DOPO and pad[1] not in (pad[0], pad[2]),
                    "i2c": lambda: pad == [1, 0], "uart": lambda: pad[0] in (0, 2)}[kind]()
            if fits:
                out.append((n, [p[n][1] for p in per], None))
        return out

    def props(self, node, kind, muxes):
        pad = [int(m[-1]) for m in muxes]
        cells = ["#address-cells = <1>;", "#size-cells = <0>;"]
        if kind == "spi":
            return ['compatible = "atmel,sam0-spi";', *cells, f"dipo = <{pad[1]}>;",
                    f"dopo = <{self.DOPO[(pad[2], pad[0])]}>;"]
        if kind == "i2c":
            return ['compatible = "atmel,sam0-i2c";', *cells]
        if kind == "uart":
            return ['compatible = "atmel,sam0-uart";', f"rxpo = <{pad[1]}>;",
                    f"txpo = <{pad[0] // 2}>;"]
        return ['compatible = "atmel,sam0-tcc-pwm";', "#pwm-cells = <2>;", "prescaler = <8>;"]


class SamD5Pins(Pins):
    """SAM E54, PIC32CX SG (TCC PWM). PIC32CZ CA has no TCC node in Zephyr."""
    group = "group1"

    def table(self):
        for m in self.dts.macros:
            if f := re.fullmatch(r"P([A-D])(\d+)[A-N]_TCC(\d)_WO(\d)", m):
                node = f"tcc{f[3]}"
                if int(f[4]) < self.dts.num(node, "channels", 0):
                    yield (f[1].lower(), int(f[2])), "pwm", node, f[4], m

    def pwm_rank(self, node):
        return -self.dts.num(node, "max-bit-width")      # 24-bit counters first

    def props(self, node, kind, muxes):
        div = 8 if self.dts.num(node, "max-bit-width") == 24 else 16
        return ['compatible = "microchip,tcc-g1-pwm";', "#pwm-cells = <3>;",
                f"prescaler = <{div}>;"]


class SamE70Pins(Pins):
    group = "group1"

    def table(self):
        for m in self.dts.macros:
            if f := re.fullmatch(r"P([A-E])(\d+)[A-D]_PWMC(\d)_PWMH(\d)", m):
                yield (f[1].lower(), int(f[2])), "pwm", f"pwm{f[3]}", f[4], m


class SilabsPins(ChildPins):
    pinmux = "pins"
    group_props = {"pwm": ["drive-push-pull", "output-low"]}

    def table(self):
        for m in self.dts.macros:
            if f := re.fullmatch(r"TIMER(\d)_CC(\d)_P([A-D])(\d+)", m):
                yield (f[3].lower(), int(f[4])), "pwm", f"timer{f[1]}", f[2], m

    def pwm_rank(self, node):
        return -self.dts.num(node, "counter-size")       # 32-bit counters first

    def child(self, node, kind):
        return "pwm"

    def block(self, node, kind, muxes, keep=()):
        name = f"mikrosdk_{node}_default"
        div = "" if self.dts.num(node, "counter-size") == 32 else "\tclock-div = <16>;\n"
        return (self.pin_group(node, kind, muxes) + f"\n\n&{node} {{\n{div}\tstatus = \"okay\";\n\n"
                f"\t{node}_pwm: pwm {{\n\t\tpinctrl-0 = <&{name}>;\n"
                '\t\tpinctrl-names = "default";\n\t\tstatus = "okay";\n\t};\n};')


class LpcPins(Pins):
    group_props = {"": ['slew-rate = "standard"']}

    def table(self):
        for m in self.dts.macros:
            if f := re.fullmatch(r"CTIMER(\d)_MATCH(\d)_PIO(\d)_(\d+)", m):
                yield (f[3], int(f[4])), "pwm", f"ctimer{f[1]}", f[2], m

    def props(self, node, kind, muxes):
        return ['compatible = "nxp,ctimer-pwm";', "#pwm-cells = <3>;"]


class McxPins(Pins):
    """MCX A (LPSPI1_SCK_P3_10, PWM0_A1_P3_8 = FlexPWM0 submodule 1 output A)."""
    group_props = {"": ['drive-strength = "low"', 'slew-rate = "fast"'],
                   "spi": ["input-enable"], "uart": ["input-enable"],
                   "i2c": ["input-enable", "bias-pull-up", "drive-open-drain"]}
    SIGNALS = {"LPSPI": {"SCK": "sck", "SDI": "miso", "SDO": "mosi"},
               "LPI2C": {"SCL": "scl", "SDA": "sda"}, "LPUART": {"TXD": "tx", "RXD": "rx"}}
    KINDS = {"LPSPI": "spi", "LPI2C": "i2c", "LPUART": "uart"}

    def table(self):
        for m in self.dts.macros:
            f = re.fullmatch(r"([A-Z0-9]+?)(\d+)_([A-Z]+\d?)_P(\d)_(\d+)", m)
            if not f:
                continue
            base, n, sig, pin = f[1], f[2], f[3], (f[4], int(f[5]))
            if sig in self.SIGNALS.get(base, {}):
                yield pin, self.KINDS[base], f"{base.lower()}{n}", self.SIGNALS[base][sig], m
            elif base == "PWM" and (g := re.fullmatch(r"([AB])(\d)", sig)):
                yield pin, "pwm", f"flexpwm{n}_pwm{g[2]}", str("AB".index(g[1])), m


class Gd32vPins(Pins):
    """GD32VF103: the pins are remapped per peripheral, so all of a node's use one remap."""
    group = "group1"
    adc_ok = ("gd,gd32-adc",)
    KINDS = {"SPI": "spi", "I2C": "i2c", "USART": "uart", "UART": "uart"}
    # Master and output variants; the driver reads MISO and RX through the same settings as
    # Zephyr's own GD32VF103 boards.
    NAME = re.compile(r"(SPI|I2C|USART|UART|TIMER|ADC)(\d+)_(SCK|MISO|MOSI|SCL|SDA|TX|RX|CH\d|IN\d+)"
                      r"_P([A-E])(\d+)(_OUT)?(?:_(\w*RMP\d?|NORMP))?")

    def __init__(self, dts, mcu, sdk=None):
        self.remap = {}
        super().__init__(dts, mcu, sdk)

    def table(self):
        for m in self.dts.macros:
            f = self.NAME.fullmatch(m)
            if not f:
                continue
            base, n, sig, port, num, out, remap = f.groups()
            pin = (port.lower(), int(num))
            if (base in ("SPI", "TIMER")) != bool(out):
                continue                                 # the _INP variants are for slaves
            self.remap[m] = remap
            if base == "ADC":                            # ADC01_IN0: ADC0 and ADC1
                for unit in n:
                    yield pin, "adc", f"adc{unit}", sig[2:], m
            elif base == "TIMER":
                yield pin, "pwm", f"timer{n}", sig[2:], m
            else:
                yield pin, self.KINDS[base], f"{base.lower()}{n}", sig.lower(), m

    def bus(self, kind, pins):
        roles = [(pins[r], sig) for r, sig in ROLES[kind] if pins.get(r)]
        if len(roles) < len(ROLES[kind]):
            return []
        per_role = [{(n, self.remap[m]): m for k, n, s, m in self.funcs.get(p, []) if k == kind and s == sig}
                    for p, sig in roles]
        return [(key[0], [r[key] for r in per_role], None) for key in sorted(per_role[0], key=str)
                if all(key in r for r in per_role)]

    def pwm_rank(self, node):
        return node == "timer0"                          # the advanced timer last

    def label(self, node, kind):
        return f"mikrosdk_pwm_{node}" if kind == "pwm" else node

    def block(self, node, kind, muxes, keep=()):
        if kind != "pwm":
            return super().block(node, kind, muxes, keep)
        remaps = {self.remap[m] for m in muxes}
        if len(remaps) > 1:
            raise SystemExit(f"{node}: pins of several remaps: {muxes}")
        return (self.pin_group(node, kind, muxes) + f"\n\n&{node} {{\n"
                "\t/* About 8 MHz: 16-bit counter, 122 Hz and up. */\n\tprescaler = <13>;\n"
                f"\tstatus = \"okay\";\n\n\t{self.label(node, kind)}: pwm {{\n"
                f"\t\tpinctrl-0 = <&mikrosdk_{node}_default>;\n\t\tpinctrl-names = \"default\";\n"
                "\t\tstatus = \"okay\";\n\t};\n};")


PINS = {"gigadevice": Gd32vPins, "renesas_ra": RaPins, "silabs": SilabsPins, "nxp_lpc": LpcPins, "nxp_kinetis": KinetisPins,
        "nxp_mcx": McxPins,
        "nuvoton": NuvotonPins, "microchip_pic32c": SamD5Pins, "atmel_sam": SamE70Pins,
        "atmel_sam0": SamD21Pins}


# ----------------------------------------------------------------------------------------
# Generated boards
# ----------------------------------------------------------------------------------------

class Board:
    """What a generated non-STM32 board adds to the pin functions."""
    arch = "arm"
    includes = []                                        # SoC dtsi, pinctrl header
    kconfig = []                                         # symbols Kconfig.<board> selects
    soc = compat = clock = ""                            # soc.yml name, compatible, DTS comment
    flash_kb = 0
    dts = ""                                             # clock tree, memories
    soc_nodes = ""                                       # peripherals Zephyr's SoC dtsi lacks
    chosen = ["zephyr,sram = &sram0;", "zephyr,flash = &flash0;"]
    watchdog = None                                      # node to alias and enable
    defconfig = ["CONFIG_ARM_MPU=y", "CONFIG_HW_STACK_PROTECTION=y"]
    kconfig_defaults = ""                                # Kconfig.defconfig body
    kconfig_extra = ""                                   # after the board symbol
    files = {}                                           # extra files: name -> text
    runners = []                                         # board.cmake lines


def _runners(args, includes):
    return [f"board_runner_args({a})" for a in args] + \
        [f"include(${{ZEPHYR_BASE}}/boards/common/{i}.board.cmake)" for i in includes]


def _timebase(mhz):
    """SYS_CLOCK_HW_CYCLES_PER_SEC comes from here on SoCs without a default of their own."""
    return f"&{{/cpus}} {{\n\ttimebase-frequency = <DT_FREQ_M({mhz})>;\n}};"


KINETIS_CLOCK_C = """\
/*
 * System clock from the MCU's internal 48 MHz oscillator (IRC48M) through the PLL, so the board
 * does not depend on the crystal fitted. Replaces the SoC's weak clock_init(), which starts the
 * PLL from the crystal oscillator. {generated}.
 * {header}
 */
#include <zephyr/devicetree.h>
#include <fsl_clock.h>

#define CLOCK_DIVIDER(clk) (DT_PROP_OR(DT_CHILD(DT_NODELABEL(sim), clk), clock_div, 1) - 1)

void clock_init(void)
{{
	/* {formula} */
	const mcg_pll_config_t pll = {{
		.enableMode = 0U,
		.prdiv = CONFIG_MCG_PRDIV0,
		.vdiv = CONFIG_MCG_VDIV0,
	}};
	const sim_clock_config_t sim = {{
		.pllFllSel = DT_PROP(DT_NODELABEL(sim), pllfll_select),
		.er32kSrc = DT_PROP(DT_NODELABEL(sim), er32k_select),
		.clkdiv1 = SIM_CLKDIV1_OUTDIV1(CLOCK_DIVIDER(core_clk)) |
			   SIM_CLKDIV1_OUTDIV2(CLOCK_DIVIDER(bus_clk)) |
			   SIM_CLKDIV1_OUTDIV3(CLOCK_DIVIDER(flexbus_clk)) |
			   SIM_CLKDIV1_OUTDIV4(CLOCK_DIVIDER(flash_clk)),
	}};

	CLOCK_SetSimSafeDivs();
	CLOCK_BootToPeeMode(kMCG_OscselIrc, kMCG_PllClkSelPll0, &pll);
	CLOCK_SetInternalRefClkConfig(kMCG_IrclkEnable, kMCG_IrcSlow, CONFIG_MCG_FCRDIV);
	CLOCK_SetSimConfig(&sim);
}}
"""


class Kinetis(Board):
    # MCU prefix: soc, dtsi, flash KB, MHz, PRDIV0, VDIV0, bus/flexbus/flash dividers, formula
    PARTS = {
        "MK64FN1M0": ("mk64f12", "k6x/nxp_k6x.dtsi", 1024, 120, 15, 16, (2, 3, 5),
                      "48 MHz / 16 = 3 MHz, x 40 = 120 MHz"),
        "MK64FX512": ("mk64f12", "k6x/nxp_k6x.dtsi", 512, 120, 15, 16, (2, 3, 5),
                      "48 MHz / 16 = 3 MHz, x 40 = 120 MHz"),
        "MK66FX1M0": ("mk66f18", "k6x/nxp_k66.dtsi", 1024, 180, 3, 14, (3, 3, 7),
                      "48 MHz / 4 = 12 MHz, x 30 / 2 = 180 MHz (HSRUN)"),
        "MK22FN512": ("mk22f51212", "k2x/nxp_k22fn512.dtsi", 512, 80, 14, 1, (2, 3, 4),
                      "48 MHz / 15 = 3.2 MHz, x 25 = 80 MHz"),
    }
    SOC = {"mk64f12": "SOC_MK64F12", "mk66f18": "SOC_MK66F18", "mk22f51212": "SOC_MK22F51212"}

    def __init__(self, entry, common):
        mcu = entry["mcu"]
        part = next(k for k in self.PARTS if mcu.startswith(k))
        self.soc, dtsi, self.flash_kb, mhz, prdiv, vdiv, divs, formula = self.PARTS[part]
        self.compat = f"nxp,{self.soc}"
        fam = dtsi.split("/")[0]
        self.kconfig = [self.SOC[self.soc]]
        self.watchdog = "wdog"
        jlink = {"MK64FN1M0": "MK64FN1M0xxx12", "MK66FX1M0": "MK66FX1M0xxx18",
                 "MK64FX512": "MK64FX512xxx12",
                 "MK22FN512": "MK22FN512xxx12"}[part]
        pyocd = {"MK64FN1M0": "k64f", "MK22FN512": "k22f"}.get(part)
        self.runners = _runners([f'jlink "--device={jlink}"'] +
                                ([f'pyocd "--target={pyocd}"'] if pyocd else []),
                                ["jlink"] + (["pyocd"] if pyocd else []))
        if entry.get("base"):                            # a Zephyr board's DTS plus mikroBUS
            self.includes = [f"../boards/{entry['base']}"]
            self.kconfig.append(f"SOC_PART_NUMBER_{mcu}")
            self.clock = "as Zephyr's Hexiwear (12 MHz crystal -> PLL -> 120 MHz)"
            self.compat = "mikroe,hexiwear\", \"nxp,mk64f12"
            self.defconfig = [*self.defconfig, "CONFIG_OSC_LOW_POWER=y"]
            self.kconfig_defaults = (
                "# As Zephyr's boards/mikroe/hexiwear.\n"
                "config OSC_XTAL0_FREQ\n\tdefault 12000000\n\nconfig MCG_PRDIV0\n\tdefault 0x02\n\n"
                "config MCG_VDIV0\n\tdefault 0x06\n\nconfig MCG_FCRDIV\n\tdefault 1\n\n"
                "config REGULATOR\n\tdefault y if ADC || SENSOR\n")
            self.chosen, self.watchdog = [], None
            return
        self.clock = f"internal 48 MHz oscillator (IRC48M) -> PLL -> {mhz} MHz (no crystal needed)"
        self.includes = [f"nxp/kinetis/{dtsi}", f"nxp/kinetis/{fam}/pinctrl/{mcu}-pinctrl.h"]
        clks = "".join(f"\n\n\t{n}_clk {{\n\t\tclock-div = <{d}>;\n\t}};"
                       for n, d in zip(("bus", "flexbus", "flash"), divs))
        self.dts = ("&sim {\n\tpllfll-select = <KINETIS_SIM_PLLFLLSEL_MCGPLLCLK>;\n"
                    f"\ter32k-select = <KINETIS_SIM_ER32KSEL_LPO1KHZ>;{clks}\n}};\n\n" + _timebase(mhz))
        if fam == "k6x":                                 # the K22 dtsi has no cpu0 label
            self.dts += f"\n\n&cpu0 {{\n\tclock-frequency = <DT_FREQ_M({mhz})>;\n}};"
        if part == "MK64FX512":                          # the dtsi describes the FN1M0
            self.dts += ("\n\n&flash0 {\n\treg = <0x00000000 DT_SIZE_K(512)>;\n};"
                         "\n\n&sram0 {\n\treg = <0x20000000 DT_SIZE_K(128)>;\n};")
        if part == "MK66FX1M0":
            self.dts += "\n\n&flash0 {\n\treg = <0x00000000 DT_SIZE_M(1)>;\n};"
            # Zephyr lists only the 2 MB K66 parts; the NXP HAL knows this one.
            self.kconfig_extra = (f"\nconfig SOC_PART_NUMBER\n\tdefault \"{mcu}\" if BOARD_"
                                  f"{entry['zephyr'].upper()}\n")
        else:
            self.kconfig.append(f"SOC_PART_NUMBER_{mcu}")
        if part == "MK22FN512":                          # the K22 has no MPU
            self.defconfig = []
        # The SoC code compiles the crystal settings even though clock.c does not use them.
        self.defconfig = [*self.defconfig, "CONFIG_OSC_LOW_POWER=y"]
        self.kconfig_defaults = (
            "# Not used (see clock.c), but the SoC code needs a value.\n"
            "config OSC_XTAL0_FREQ\n\tdefault 8000000\n\n"
            f"config MCG_PRDIV0\n\tdefault {prdiv}\n\nconfig MCG_VDIV0\n\tdefault {vdiv}\n\n"
            "config MCG_FCRDIV\n\tdefault 1\n")
        self.files = {
            "CMakeLists.txt": f"# {common['header']}\nzephyr_library()\n"
                              "zephyr_library_sources(clock.c)\n",
            "clock.c": KINETIS_CLOCK_C.format(formula=formula, **common)}


class Ra(Board):
    def __init__(self, entry, common):
        mcu = entry["mcu"].lower()
        self.soc, self.compat = mcu, "renesas,ra4m2\", \"renesas,ra"
        self.kconfig = [f"SOC_{entry['mcu']}"]
        self.includes = [f"renesas/ra/ra4/{mcu}.dtsi"]
        self.flash_kb = 512
        self.clock = "internal 20 MHz oscillator (HOCO) -> PLL -> 100 MHz (no crystal needed)"
        self.dts = "&pll {\n\tclocks = <&hoco>;\n\tdiv = <2>;\n\tmul = <20 0>;\n\tstatus = \"okay\";\n};"
        self.chosen = ["zephyr,sram = &sram0;", "zephyr,flash-controller = &code_flash_ctrl;",
                       "zephyr,flash = &code_flash;", "zephyr,entropy = &trng;"]
        self.dts += "\n\n&trng {\n\tstatus = \"okay\";\n};"
        self.watchdog = "wdt"
        self.defconfig = []
        self.runners = _runners([f'jlink "--device={entry["mcu"][:9]}"',
                                 f'pyocd "--target={entry["mcu"][:9]}"'], ["jlink", "pyocd"])


class Nuvoton(Board):
    # MCU prefix: soc, Kconfig, dtsi, pinctrl header, flash KB, clock text, pyocd target
    PARTS = {
        "M467": ("m467", "SOC_M467", "m46x.dtsi", "pinctrl/m467hjhae-pinctrl.h", 1024,
                 "internal oscillators -> PLL -> 192 MHz (no crystal needed)", "m467hjhae"),
        "M55M1": ("m55m1xxx", "SOC_M55M1XXX", "m55m1h2l.dtsi", "pinctrl/m55m1h2l-pinctrl.h", 2048,
                  "internal oscillators -> PLL -> 220 MHz (no crystal needed)", "m55m1h2ljae"),
        "M487": ("m487", "SOC_M487", "m48x.dtsi", "nuvoton/numicro/M48x-pinctrl.h", 512,
                 "internal 12 MHz oscillator (HIRC) -> PLL -> 160 MHz (no crystal needed)", None),
    }

    def __init__(self, entry, common):
        part = next(k for k in self.PARTS if entry["mcu"].startswith(k))
        self.soc, sym, dtsi, header, self.flash_kb, self.clock, pyocd = self.PARTS[part]
        self.kconfig, self.compat = [sym], f"nuvoton,{part.lower()}"
        self.includes = ["freq.h", f"nuvoton/{dtsi}", header]
        lxt = 'lxt = "disable";\t/* 32 kHz crystal not assumed */'
        base = ["CONFIG_ARM_MPU=y", "CONFIG_CLOCK_CONTROL=y"]
        if part == "M487":
            self.dts = (_timebase(160) + "\n\n"
                        "&pll {\n\tclocks = <&clk_hirc>;\n\tstatus = \"okay\";\n};\n\n"
                        "&clk_lirc {\n\tstatus = \"okay\";\n};\n\n"
                        "&flash0 {\n\treg = <0x0 DT_SIZE_K(512)>;\n};\n\n"
                        "&sram0 {\n\treg = <0x20000000 DT_SIZE_K(160)>;\n};")
            self.defconfig = [*base, "CONFIG_CLOCK_CONTROL_NUMICRO_M4_SCC=y",
                              "CONFIG_BUILD_OUTPUT_HEX=y"]
            self.watchdog = "wdt"
            self.runners = _runners(['nulink "-f"'], ["openocd", "nulink"])
            return
        self.defconfig = [*base, "CONFIG_CLOCK_CONTROL_NUMAKER_SCC=y"]
        self.runners = _runners([f'pyocd "--target={pyocd}"'], ["pyocd", "openocd"])
        if part == "M467":
            self.dts = (f"&scc {{\n\t{lxt}\n\tcore-clock = <192000000>;\n}};\n\n"
                        "&sram0 {\n\treg = <0x20000000 DT_SIZE_K(512)>;\n};\n\n" + _timebase(192))
        else:
            self.dts = (f"&scc {{\n\t{lxt}\n}};\n\n"
                        "&sram0 {\n\treg = <0x20100000 DT_SIZE_K(1344)>;\n};")
            self.chosen = [*self.chosen, "zephyr,dtcm = &dtcm;", "zephyr,itcm = &itcm;"]
            self.defconfig.append("CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC=220000000")


class SamD21(Board):
    def __init__(self, entry, common):
        self.soc, self.compat = "samd21g18a", "atmel,samd21g18a\", \"atmel,samd21"
        self.kconfig = ["SOC_SAMD21G18A"]
        self.includes = ["freq.h", "atmel/samd21.dtsi", "atmel/samx2xx18.dtsi",
                         "dt-bindings/pinctrl/samd21-da1gXabcd-pinctrl.h"]
        self.flash_kb = 256
        self.clock = "internal 8 MHz oscillator (OSC8M) -> DFLL -> 48 MHz (no crystal needed)"
        self.dts = "&cpu0 {\n\tclock-frequency = <DT_FREQ_M(48)>;\n};"
        self.defconfig = ["CONFIG_SOC_ATMEL_SAMD_OSC8M=y", "CONFIG_SOC_ATMEL_SAMD_OSC8M_AS_MAIN=y",
                          "CONFIG_BUILD_OUTPUT_HEX=y"]
        self.watchdog = "wdog"
        self.runners = _runners(['jlink "--device=ATSAMD21G18A"'], ["jlink"])


GD32V_CLOCK_C = """\
/*
 * System clock from the MCU's internal 8 MHz oscillator (IRC8M) through the PLL, so the board
 * does not depend on the crystal fitted. Replaces the HAL's SystemInit(), which starts the PLL
 * from the crystal oscillator (linked with --wrap). {generated}.
 * {header}
 */
#include <gd32vf103.h>

void __wrap_SystemInit(void)
{{
	/* Run from IRC8M, everything else off (a debugger or bootloader may have left the PLL on). */
	RCU_CTL |= RCU_CTL_IRC8MEN;
	while ((RCU_CTL & RCU_CTL_IRC8MSTB) == 0U) {{
	}}
	RCU_CFG0 &= ~RCU_CFG0_SCS;
	while ((RCU_CFG0 & RCU_CFG0_SCSS) != RCU_SCSS_IRC8M) {{
	}}
	RCU_CTL &= ~(RCU_CTL_PLLEN | RCU_CTL_PLL1EN | RCU_CTL_PLL2EN | RCU_CTL_CKMEN | RCU_CTL_HXTALEN);
	RCU_CTL &= ~RCU_CTL_HXTALBPS;
	RCU_CFG0 = 0U;
	RCU_CFG1 = 0U;
	RCU_INT = 0x00FF0000U;

	/* IRC8M / 2 x 27 = 108 MHz, APB1 at half of it, ADC clock / 8 (ADCPSC = 3). */
	RCU_CFG0 = RCU_AHB_CKSYS_DIV1 | RCU_APB2_CKAHB_DIV1 | RCU_APB1_CKAHB_DIV2 | RCU_PLL_MUL27 |
		   RCU_CFG0_ADCPSC;
	RCU_CTL |= RCU_CTL_PLLEN;
	while ((RCU_CTL & RCU_CTL_PLLSTB) == 0U) {{
	}}
	RCU_CFG0 |= RCU_CKSYSSRC_PLL;
	while ((RCU_CFG0 & RCU_CFG0_SCSS) != RCU_SCSS_PLL) {{
	}}
}}
"""


class Gd32v(Board):
    PARTS = {"GD32VF103VB": 128}                         # MCU prefix: flash KB
    arch = "riscv"
    soc, compat, kconfig = "gd32vf103", "gd,gd32vf103", ["SOC_GD32VF103"]
    chosen = [*Board.chosen, "zephyr,flash-controller = &fmc;"]
    watchdog = "fwdgt"
    clock = "internal 8 MHz oscillator (IRC8M) -> PLL -> 108 MHz (no crystal needed)"
    includes = ["gd/gd32vf103Xb.dtsi", "dt-bindings/pinctrl/gd32vf103v(b-8)xx-pinctrl.h"]
    defconfig = []
    soc_nodes = """\
/ {
	soc {
		/* Not in Zephyr's gd32vf103.dtsi. */
		spi2: spi@40003c00 {
			compatible = "gd,gd32-spi";
			reg = <0x40003c00 0x400>;
			interrupts = <70 0>;
			clocks = <&cctl GD32_CLOCK_SPI2>;
			resets = <&rctl GD32_RESET_SPI2>;
			status = "disabled";
			#address-cells = <1>;
			#size-cells = <0>;
		};
	};
};
"""
    runners = _runners(['jlink "--device=GD32VF103VBT6" "--iface=jtag" "--tool-opt=-JTAGConf -1,-1"'],
                       ["jlink"])

    def __init__(self, entry, common):
        self.flash_kb = next(v for k, v in self.PARTS.items() if entry["mcu"].startswith(k))
        self.files = {"CMakeLists.txt": f"# {common['header']}\nzephyr_library()\n"
                                        "zephyr_library_sources(clock.c)\n"
                                        "zephyr_ld_options(-Wl,--wrap=SystemInit)\n",
                      "clock.c": GD32V_CLOCK_C.format(**common)}


BOARDS = {"gigadevice": Gd32v, "nxp_kinetis": Kinetis, "renesas_ra": Ra, "nuvoton": Nuvoton, "atmel_sam0": SamD21}
