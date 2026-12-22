# Clickable Zephyr

Use **MIKROE Click boards on [Zephyr RTOS](https://zephyrproject.org)** with the
existing **mikroSDK 2.0 click libraries, unmodified**.

```
 ┌──────────────────────────────┐
 │ Click example  (main.c)      │  ← official mikroSDK example, untouched
 │ Click library  (lib_xxx)     │  ← from github.com/MikroElektronika/mikrosdk_click_v2
 ├──────────────────────────────┤
 │ mikroSDK compatibility layer │  ← THIS REPO: drv_spi_master, drv_i2c_master,
 │  (mikrosdk/)                 │    drv_uart, drv_digital_in/out, drv_analog_in,
 │                              │    delays, log, board.h/mikroBUS mapping
 ├──────────────────────────────┤
 │ Zephyr drivers + kernel      │  ← SPI/I2C/UART/GPIO/ADC, threads, shell, logging…
 ├──────────────────────────────┤
 │ Board definition (boards/)   │  ← devicetree: pins, clocks, peripherals
 └──────────────────────────────┘
```

Zephyr owns the hardware (clocks, pin muxing, drivers, threads), and the
mikroSDK API is a thin translation layer on top. Nearly all clicks build
unmodified: on Clicker 4 for STM32F407VG a random sample of 150 all did, and
24 of the 2,114 are known not to (most need Ethernet or MCU-specific code).

**Supported boards:** 80 MIKROE and vendor boards with mikroBUS (Clicker 4, Clicker 2,
mikromedia, Quail, FlowPaw, Renesas EK-RA/EK-RX, Silicon Labs explorer kits, Microchip
Curiosity Ultra and SAM-IoT, NXP, Nuvoton NuMaker, Hexiwear…), and 88 boards such as Nucleo and Discovery with a
[click shield](#click-shields-boards-without-mikrobus), and 56 [MCU cards](#mcu-cards-uni-ds-fusion-uni-clicker)
on UNI-DS v8, Fusion v8, UNI Clicker and seven other boards that take them. The full list, with what works on each, is in
**[docs/BOARDS.md](docs/BOARDS.md)**. They are generated from mikroSDK 2.0 by
`scripts/gen_boards.py`.

**Verified on hardware (2026-12-07):** Clicker 4 for STM32F407VG with IPS Display 2 Click
(mikroBUS 1) and USB UART click (mikroBUS 4, console). The official, unmodified click example
runs, flashed with the on-board CODEGRIP through `west codegrip`.

> 📘 **New to Zephyr?** Follow the hands-on course **[docs/LEARN_ZEPHYR.md](docs/LEARN_ZEPHYR.md)**:
> 11 lessons on the Clicker 4, from blinky to threads, interrupts, debugging, and clicks
> with native Zephyr drivers. Solutions are in [`learn/`](learn/).

---

## 1. Zephyr in 2 minutes (for mikroSDK / NECTO users)

| Zephyr concept | What it is | NECTO / mikroSDK equivalent |
|---|---|---|
| **west** | Meta-tool: fetches repos, builds, flashes, debugs | NECTO project manager + programmer |
| **west.yml** (manifest) | Which Zephyr version + modules to fetch | Installed packages |
| **Board** (`boards/<brand>/...`) | Devicetree + Kconfig describing a PCB | Board setup + `board.h` |
| **Devicetree** (`.dts`) | Hardware description: pins, clocks, which peripherals are on | Clock scheme + `board.h` + core package |
| **Kconfig** (`prj.conf`) | Software features to compile in (`CONFIG_SPI=y` …) | Library manager checkboxes |
| **Module** (`zephyr/module.yml`) | External code Zephyr picks up automatically | Package |
| **Snippet** (`-S rtt-console`) | Reusable config bundle added at build time | – |
| **SDK** | GCC toolchains for every arch | Compiler |

Everything is built with CMake + Ninja; `west build` drives it.

---

## 2. Install (Windows, Linux, macOS)

You need Python 3.10+ and an internet connection. Everything else is installed by the script.

**Windows:** double-click `setup.bat`, or run it in a terminal. It installs Python, Git,
CMake and Ninja through `winget` if they are missing.

**Linux / macOS:**
```bash
./setup.sh            # asks before installing missing packages with apt/dnf/pacman/brew
./setup.sh --yes      # don't ask
```

It runs these steps. Each one is safe to re-run:
1. checks/installs host tools (git, cmake, ninja, dtc)
2. creates a Python virtual environment in `.venv/`
3. installs `west`
4. makes this repository a west workspace (`.west/config`)
5. `west update`: clones Zephyr v4.5.0 and only the HALs of the supported boards' MCU vendors
   (ST, Renesas, Silicon Labs, NXP, Nuvoton, Microchip; about 4 GB) into `deps/`
6. installs Zephyr's Python requirements
7. installs the Zephyr SDK (ARM toolchain only, ~100 MB)
8. registers Zephyr with CMake

Every new terminal needs the virtual environment activated:
```bash
source .venv/bin/activate        # Linux/macOS
.venv\Scripts\activate           # Windows
```

### Folder layout
```
Clickable_Zephyr/            ← git repo AND west workspace root
├── west.yml                 ← Zephyr version + modules
├── boards/<brand>/<board>/  ← Zephyr board definitions (mikroe: Clicker 4, mikromedia, …)
├── mikrosdk/                ← mikroSDK 2.0 API implemented on Zephyr
│   ├── include/             ← drv_*.h, log.h, delays.h, … (same names as mikroSDK)
│   ├── src/                 ← implementations on Zephyr drivers
│   └── boards/<board>/      ← board.h (mikroBUS pins), peripheral map, pin names; shields/<shield>/
├── boards/shields/          ← MIKROE click shields, and the boards MCU cards plug into
├── snippets/mikrosdk/       ← turns on mikroBUS peripherals Zephyr's own boards leave off
├── samples/
│   ├── hello_world/         ← printk + LED chaser
│   ├── zephyr_tour/         ← threads, msgq, timer, logging, shell, tracing
│   └── click_example/       ← builds ANY click's official example
├── scripts/                 ← setup, fetch_click, `west codegrip`, gen_boards.py
│   └── boards/              ← boards.json: every mikroSDK board with mikroBUS → Zephyr board; cards.json: MCU cards
├── clicks/                  ← (git-ignored) click sources fetched on demand
└── deps/                    ← (git-ignored) zephyr + modules
```

---

## 3. Hello world on Clicker 4

### Build
```bash
west build -b mikroe_clicker_4_stm32f407vg samples/hello_world -p
```
`-b` selects the board and `-p` does a pristine (clean) build. Output goes to `build/zephyr/zephyr.{elf,hex,bin}`.

### Flash
Use Clicker 4's built-in CODEGRIP (USB), or connect an external programmer to the **SWD/JTAG header**:

| Programmer | Command |
|---|---|
| **CODEGRIP** (USB, also the one built into Clicker 4) | `west codegrip` (finds the CODEGRIP and its serial automatically). For the on-board CODEGRIP, set it to the **on-board target, not External**, first |
| **SEGGER J-Link** | `west flash` (J-Link is the default runner) |
| ST-LINK / others via OpenOCD | `west flash -r openocd` |
| ST-LINK via STM32CubeProgrammer | `west flash -r stm32cubeprogrammer` |

`west codegrip -d <build dir>` flashes a different build. `--serial` picks a specific CODEGRIP.

All six LEDs run a "knight rider" pattern, so you can see it works even without a console.

### See the output: pick one console
| Option | Hardware | Build | View |
|---|---|---|---|
| **A. USB UART click on mikroBUS 4** (USART3, PD8/PD9) | USB UART click | default | any serial terminal at 115200 (`python -m serial.tools.miniterm /dev/ttyUSB0 115200`) |
| **B. SEGGER RTT** (through the debug probe) | J-Link | add `-S rtt-console` | `west rtt` or J-Link RTT Viewer |
| **C. USB CDC on the Clicker's USB-C** *(unverified: depends on USB-C being wired to PA11/PA12)* | none | add `-S cdc-acm-console` | new `/dev/ttyACM*` / COM port |

Example with RTT:
```bash
west build -b mikroe_clicker_4_stm32f407vg samples/hello_world -p -S rtt-console
west flash && west rtt
```

---

## 4. Tracing and exploring Zephyr: `samples/zephyr_tour`

This sample runs 3 threads, a message queue, a kernel timer, the buttons (as input
events), logging, and an **interactive shell**.

```bash
west build -b mikroe_clicker_4_stm32f407vg samples/zephyr_tour -p
west flash          # or: west codegrip
```
Open the console (option A above) and try:
```
uart:~$ help
uart:~$ kernel thread list          # all threads, priorities, state, stack usage
uart:~$ kernel thread stacks           # stack high-water marks for every thread
uart:~$ kernel uptime
uart:~$ device list             # every driver instance and whether it's ready
uart:~$ gpio get gpioe 10       # read button T1
uart:~$ gpio set gpioc 8 1      # LED1 on
uart:~$ tour speed 30           # custom command: LED chase speed
uart:~$ log status
```
Press buttons T1 to T6: the worker thread logs each event and changes the LED speed.
Every 30 s the thread analyzer logs CPU and stack usage per thread.

**Shell over J-Link only** (no UART click):
```bash
west build -b mikroe_clicker_4_stm32f407vg samples/zephyr_tour -p -- -DEXTRA_CONF_FILE=rtt-shell.conf
west flash && west rtt
```

**SEGGER SystemView timeline** (every context switch, ISR, and kernel call, live):
```bash
west build -b mikroe_clicker_4_stm32f407vg samples/zephyr_tour -p -S rtt-tracing
west flash
```
Then open **SEGGER SystemView**, choose *Target → Start Recording*, device `STM32F407VG`, SWD.

**Step-through debugging** with GDB (J-Link):
```bash
west debug                       # flashes, starts GDB, stops at main
west debugserver                 # just the GDB server, attach from VS Code / Ozone
```
CODEGRIP also ships `CodegripGdbServer`, which a GDB client can attach to in the same way.

---

## 5. MIKROE Click on Zephyr: IPS Display 2 Click

**Hardware:** IPS Display 2 Click in **mikroBUS 1**. For logs, add a USB UART click in
mikroBUS 4, or use RTT (option B).

```bash
west build -b mikroe_clicker_4_stm32f407vg samples/click_example -p -- -DCLICK=ipsdisplay2
west codegrip        # or west flash
```
This compiles the **official `example/main.c`** of the click (the same file NECTO uses).
The display shows the text demo, RGB fills, lines, rectangles and circles.

What happens behind the scenes:
1. `mikrosdk_click(ipsdisplay2 EXAMPLE)` in CMake fetches only `clicks/ipsdisplay2`
   from GitHub (sparse clone; the full repo is 600+ MB).
2. `IPSDISPLAY2_MAP_MIKROBUS(cfg, MIKROBUS_1)` resolves the pins through
   `mikrosdk/boards/<board>/board.h`, the same mapping mikroSDK uses.
3. `spi_master_open()` finds the Zephyr SPI controller for SCK=PA5 (`spi1`).
   `digital_out_*` becomes `gpio_pin_set()`, `Delay_ms()` becomes `k_msleep()`, so other
   threads keep running. `log_printf()` becomes the Zephyr console.

**Any other click** works the same way:
```bash
python scripts/fetch_click.py --list | grep -i temp     # find the folder name
west build -b mikroe_clicker_4_stm32f407vg samples/click_example -p -- -DCLICK=temphum5
```
To use a click library in your own Zephyr app instead of its example:
```cmake
# CMakeLists.txt of your app
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(my_app)
target_sources(app PRIVATE src/main.c)
mikrosdk_click(ipsdisplay2)              # library only
```
```
# prj.conf
CONFIG_MIKROSDK=y
```
If you already have a local clone of `mikrosdk_click_v2`, set
`MIKROSDK_CLICKS_DIR=/path/to/mikrosdk_click_v2` to skip the download.

---

## 6. Boards

[docs/BOARDS.md](docs/BOARDS.md) lists all 165 mikroSDK boards that have mikroBUS: the 80
that work here, the 10 that take an MCU card, and the ones Zephyr cannot run (8/16-bit PIC, dsPIC,
PIC32MX/MZ, AVR, …). Any of the 80 builds the same way:
```bash
west build -b mikroe_mikromedia_5_stm32f7_capacitive_fpi samples/click_example -p -- -DCLICK=temphum5
west build -b ek_ra6m4 samples/click_example -p -- -DCLICK=temphum5
```

There are three kinds of board:
- **Generated** (`boards/mikroe/…`, `boards/nuvoton/…`, `boards/microchip/…`): full Zephyr
  boards for the STM32, Kinetis and RA4M2 Clicker / mikromedia boards, FlowPaw, Hexiwear
  Battery Pack and Workstation, NuMaker IoT M467 / M487, NuMaker X M55M1D and SAM-IoT WG / WX.
  The mikroBUS SPI, I2C, UART, ADC and PWM are chosen from the MCU vendor's pin tables. The
  clock runs from the internal oscillator, so the crystal does not matter (the Hexiwear boards
  keep the 12 MHz crystal of Zephyr's Hexiwear). They build, but have not been run on hardware
  yet.
- **Zephyr's own boards** (EK-RA, explorer kits, Curiosity Ultra, `mikroe_clicker_2`, …):
  only the mikroSDK mapping is added. Most leave some mikroBUS peripherals switched off. The
  `mikrosdk` snippet switches them on; `samples/click_example` adds it by itself. **In your
  own app, build with `-S mikrosdk`** (or add `list(APPEND SNIPPET mikrosdk)` before
  `find_package(Zephyr)`). Pins the board gives no peripheral still work as GPIO.
- **Hand-written**: `mikroe_clicker_4_stm32f407vg`, the board tested on hardware.

RX boards (EK-RX74M/N) need the RX toolchain: `python scripts/setup.py --toolchains
arm-zephyr-eabi rx-zephyr-elf`.

### Regenerating / adding a board
1. Add the board to `scripts/boards/boards.json`: mikroSDK folder name, Zephyr board name,
   `kind` (`generated` for a new board, `upstream` for a Zephyr board), vendor and MCU.
   STM32 is handled in `gen_boards.py`, the other vendors in `gen_socs.py`. The keys are
   described in the file's `comment`.
2. `python scripts/gen_boards.py --mikrosdk <path to mikrosdk_v2>`. It writes the board,
   `mikrosdk/boards/<board>/` (`board.h`, `mikrosdk_board_map.h`, `mikrosdk_pins.h`), the
   snippet overlay, `docs/BOARDS.md` and the CODEGRIP target list.
   `--report` prints what each socket maps to, and what is missing, without writing anything.

Pin names follow the MCU vendor (`GPIO_PA5`, `GPIO_P205`, `GPIO_P0_16`, …). Every board
encodes them as `port × 32 + pin`. `mikrosdk_pins.h` lists the Zephyr GPIO controllers in
port order.

### MCU cards: UNI-DS, Fusion, UNI Clicker
On these boards the MCU is on a card, so the card is the Zephyr board and the board it plugs
into is a shield:
```bash
west build -b mikroe_mcu_card_for_stm32_stm32f407zg --shield mikroe_uni_ds_v8 samples/click_example -p -- -DCLICK=temphum5
```
56 cards work: the 53 STM32 ones Zephyr has the exact chip for, two with Kinetis MK64 and the
one with GD32VF103. The shields are `mikroe_uni_ds_v8`, `mikroe_uni_clicker`,
`mikroe_fusion_for_arm_v8`, `_stm32_v8`, `_kinetis_v8`, `mikroe_easymx_pro_v7_for_stm32`,
`mikroe_micromod_mikrobus_carrier` and three `mikroe_mikromedia_7_…` (mikroBUS sockets only, no
display or touch). `docs/BOARDS.md` lists what fits where and which cards are left out.

`scripts/gen_cards.py` (part of `gen_boards.py`) makes them from mikroSDK's `mcu_card.h` and
`board.h`. The clock runs from the internal oscillator. The shield chooses the console: the
board's USB-UART where the card reaches it, else a mikroBUS UART. Without a shield there is no
console (or `-S rtt-console`). None of this has been run on hardware.

`scripts/boards/cards.json` says which card fits which board. It comes from the NECTO database:
`match_necto.py` (below) writes it.

### Click shields: boards without mikroBUS
Nucleo, Discovery, FPB, LPCXpresso, FRDM-MCXA and NuMaker boards have no mikroBUS socket (or
only an Arduino connector). With a MIKROE click shield on top, they do:
```bash
west build -b nucleo_f446re --shield mikroe_click_shield_nucleo_64 samples/click_example -p -- -DCLICK=temphum5
```
`docs/BOARDS.md` lists which shields fit which board. A build without `--shield` stops and
names them. The shields are `mikroe_click_shield_nucleo_64`, `_nucleo_144`, `_nucleo_32`,
`mikroe_discovery_f4_shield` and two for Arduino connectors, which differ in wiring:
`mikroe_click_shield_arduino_uno` has RST on D2 / D3, `mikroe_arduino_uno_click_shield` on
A3 / A2. The second one has I2C on A4 / A5, which most boards other than an Arduino UNO do not
connect to an I2C peripheral.

They are ordinary Zephyr shields (`boards/shields/`), generated by `scripts/gen_shields.py` (part
of `gen_boards.py`): one overlay per board, and the sockets' pin names in
`mikrosdk/boards/<board>/shields/<shield>/`. The peripherals on the socket pins are taken from
what the board leaves unused. On many Nucleo-64 boards the UART of socket 1 is also the ST-LINK
console, so a UART Click there needs socket 2. None of this has been run on hardware.

### NECTO boards without mikroBUS
148 NECTO boards (Nucleo, Discovery, ST eval, EK-RA/FPB, GD32 eval/start, LPCXpresso,
EFM32 STK, Xplained, NuMaker, FRDM-MCXA, MSPM0 LaunchPad, MAX32690) are Zephyr boards as they
are: kind `zephyr` in `boards.json`, listed in docs/BOARDS.md. Samples and your own code build
for them; Click drivers need a click shield (above). `scripts/boards/match_necto.py --db
<necto_db.db> --mikrosdk <mikrosdk_v2>` links every entry to its NECTO board uids (`necto`)
and adds such boards. It matches by MCU plus per-family naming rules, never by name alone.
Multi-core boards get their main core as `target` (e.g. `nucleo_h745zi_q/stm32h745xx/m7`).

### Packages for the MikroBUS VS Code extension
The workflow `.github/workflows/zephyr-packages.yml` packages Zephyr with this layer, as the
"Zephyr" SDK of the extension's C setups. It publishes one release per Zephyr version listed
in `scripts/release/zephyr_versions.json`:
- `zephyr-v<version>`:
  - `zephyr-<version>-base.7z`: the kernel without docs/tests, CMSIS, picolibc, SEGGER and
    this repository.
  - `zephyr-<version>-hal_<vendor>.7z`: one archive per HAL.
  - `zephyr-<version>.json`: the assets with sha256, and every board with its target, arch,
    HALs and NECTO uids.
- `zephyr-index`: `index.json`, the list of versions the extension reads.

Before uploading, the workflow builds hello_world and a Click example from the packages
themselves, with plain CMake (`scripts/release/check_packages.py`), the way the extension
does. To add a Zephyr version, add it to `zephyr_versions.json`, push, and run the workflow
(Actions → Zephyr packages → Run workflow).

To try it locally, without uploading anything (then point the extension setting
`mikrobusRust.zephyrIndexUrl` at `build/release/index.json`):
```bash
python scripts/release/package.py --version 4.5.0 --out build/release --base-url . --only hal_stm32 hal_renesas
python scripts/release/make_index.py --out build/release/index.json build/release/zephyr-4.5.0.json
ZEPHYR_SDK_INSTALL_DIR=~/zephyr-sdk-1.0.1 python scripts/release/check_packages.py --dist build/release --version 4.5.0
```

---

## 7. Status and roadmap

| mikroSDK API | Status |
|---|---|
| `drv_digital_out` / `drv_digital_in` | ✅ |
| `drv_spi_master` | ✅ (CS driven by mikroSDK, as in NECTO) |
| `drv_i2c_master` | ✅ |
| `drv_uart` | ✅ (IRQ-driven RX ring buffer, synchronous TX) |
| `drv_analog_in` | ✅ |
| `delays.h`, `log.h`, `board.h`, `mikrobus.h` | ✅ |
| `drv_pwm` (96 clicks) | ✅ One timer channel per mikroBUS PWM pin (`MIKROSDK_PWM_MAP`). Where no timer with a Zephyr PWM driver reaches the pin (EK-RX, PIC32CZ CA, EK-RA4E2, NuMaker IoT M487, SAM-IoT WX v2, socket 2 of the RA4M2 Clicker 4), `pwm_open` returns `PWM_ERROR` |
| `conversions.h` (174 clicks) | ✅ mikroSDK's `platform/conversions` |
| `drv_one_wire` (15 clicks) | ✅ Bit-banged on the pin, interrupts masked for at most about 75 µs at a time. Not yet tested on hardware |
| `drv_port` | ✅ On Zephyr's GPIO ports. Needs `GPIO_PORT_x` in the board's `mikrosdk_pins.h`, which STM32 boards have. No click uses it |
| `drv_can` | ✅ Off by default (`CONFIG_MIKROSDK_CAN`). Needs a `MIKROSDK_CAN_MAP` for the board, and no board has one yet. No click uses it |
| Ethernet and file system middleware (ETH clicks, microSD) | ⏳ |

Other ideas:
- The MCU cards whose flash size Zephyr has no SoC file for (9 STM32), and the 13 other Kinetis cards
- Display and touch of the mikromedia 7 boards
- CI that builds every click example against every board (the package workflow builds one per HAL)
- Upstream the Clicker 4 board to Zephyr
