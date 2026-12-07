# Learning Zephyr with the Clicker 4: a hands-on course

This course teaches Zephyr **on the hardware you have**:
Clicker 4 for STM32F407VG, a USB UART click and the IPS Display 2 click.
Every lesson has a small app that you build, flash and change, plus an explanation of
**what happens underneath and why**.

It assumes you know embedded C and mikroSDK/NECTO, and **nothing about Zephyr**.

> **How to read the diagrams:** GitHub shows them automatically. In VS Code, install the
> extension **"Markdown Preview Mermaid Support"**, then open this file and press
> `Ctrl+Shift+V`.

---

## Contents

| # | Lesson | You will understand | Time |
|---|---|---|---|
| 0 | [The big picture](#0-the-big-picture) | What Zephyr is, and how it differs from NECTO/mikroSDK | 20 min |
| 1 | [The workspace and west](#1-the-workspace-and-west) | What is on your disk and why | 20 min |
| 2 | [Your first app: blinky](#2-lesson-01--your-first-app-blinky) | The 3 files of every Zephyr app | 30 min |
| 3 | [What `west build` really does](#3-what-west-build-really-does) | The build pipeline and its output files | 40 min |
| 4 | [Devicetree](#4-lesson-02--devicetree) | How hardware is described | 1.5 h |
| 5 | [Kconfig](#5-lesson-03--kconfig) | How software features are switched on/off | 1 h |
| 6 | [From devicetree node to running driver](#6-from-devicetree-node-to-running-driver) | The device model and the boot sequence | 45 min |
| 7 | [Threads and the scheduler](#7-lesson-04--threads-and-the-scheduler) | How the RTOS shares the CPU | 1.5 h |
| 8 | [Interrupts and work queues](#8-lesson-05--interrupts-and-work-queues) | ISR rules and deferring work | 1 h |
| 9 | [Threads talking to each other](#9-lesson-06--threads-talking-to-each-other) | Message queues, semaphores, mutexes | 1.5 h |
| 10 | [Time and timers](#10-lesson-07--time-and-timers) | Ticks, timers, debouncing | 45 min |
| 11 | [Logging and the shell](#11-lesson-08--logging-and-the-shell) | Looking inside a running system | 1 h |
| 12 | [Debugging and tracing](#12-lesson-09--debugging-and-tracing) | Crashes, GDB, SystemView | 1.5 h |
| 13 | [A click with a pure Zephyr driver](#13-lesson-10--ips-display-2-with-zephyrs-own-driver) | Adding real hardware via devicetree only | 1.5 h |
| 14 | [A click library inside your own app](#14-lesson-11--a-mikroe-click-library-inside-your-own-app) | Combining mikroSDK clicks with Zephyr | 45 min |
| 15 | [Where to go next](#15-where-to-go-next) | Next topics and resources | – |
| A | [Cheat sheet](#appendix-a--cheat-sheet) · [Troubleshooting](#appendix-b--troubleshooting) · [Glossary](#appendix-c--glossary) | | |

**Finished code for every lesson** is in [`learn/`](../learn). The recommended way to
learn is to **type the code yourself** into your own folder, `my_apps/`, and look at
`learn/` only when you're stuck.

### Before you start: hardware setup

```
          ┌─────────────── Clicker 4 for STM32F407VG ───────────────┐
          │  mikroBUS 1: IPS Display 2 click  (lessons 10, 11)       │
          │  mikroBUS 4: USB UART click       (console: all lessons) │
          │  LED1..LED6, buttons T1..T6                              │
          │  USB-C: on-board CODEGRIP (set to ON-BOARD target)       │
          └──────────────────────────────────────────────────────────┘
```

Every new terminal starts like this:
```bash
cd ~/git/Clickable_Zephyr
source .venv/bin/activate          # Windows: .venv\Scripts\activate
```
Keep a second terminal open with the serial monitor:
```bash
python -m serial.tools.miniterm /dev/ttyUSB0 115200      # Windows: COM5 etc.
```
(quit with `Ctrl+]`)

---

## 0. The big picture

### 0.1 What is Zephyr?

Zephyr is an **open-source real-time operating system (RTOS)** run by the Linux
Foundation. Intel, Nordic, NXP, ST, Infineon, Google and many others contribute to it.
It is not only a kernel. It comes with:

- a **kernel**: threads, scheduler, timers, queues, semaphores…
- **drivers** for thousands of chips and boards (GPIO, SPI, I2C, UART, ADC, displays, sensors…)
- **subsystems**: logging, shell, file systems, USB, Bluetooth, networking (TCP/IP, MQTT…), power management, firmware update
- a **build system** (CMake + devicetree + Kconfig) and a tool, **west**, that drives everything

### 0.2 mikroSDK/NECTO vs Zephyr: the important differences

| Topic | mikroSDK / NECTO | Zephyr |
|---|---|---|
| Program structure | `application_init()` + endless `application_task()` loop (a *superloop*) | Several **threads** running "at the same time"; `main()` is just one of them |
| Waiting | `Delay_ms()` **burns the CPU** | `k_msleep()` **gives the CPU to other threads** |
| Hardware description | `board.h` `#define`s + NECTO setup (clock scheme) | **Devicetree** (`.dts` files), turned into C macros at build time |
| Which features are compiled | Library manager / project settings | **Kconfig** (`prj.conf`, `CONFIG_xxx=y`) |
| Peripheral access | `spi_master_open(&obj, &cfg)` picks the module from the pins | The driver instance comes from devicetree: `DEVICE_DT_GET(DT_NODELABEL(spi1))` |
| Clocks | Clock scheme set up by `preinit()` | Described in devicetree, configured by the clock driver at boot |
| Portability | Same API on every MCU | Same API on every MCU, **and** the same app builds for other boards just by changing `-b <board>` |

The biggest change in thinking:

> **In Zephyr you don't write pin numbers or register addresses in your C code.**
> You *describe* the hardware once (devicetree), *choose* features (Kconfig), and your C
> code asks "give me the thing called `led0`".

### 0.3 The layers

```mermaid
flowchart TB
    APP["Your application<br/>main.c, threads"]
    SUBSYS["Subsystems<br/>logging, shell, USB, networking, display, sensors..."]
    KERNEL["Kernel<br/>threads, scheduler, timers, queues, semaphores, mutexes"]
    DRV["Device drivers<br/>gpio_stm32, spi_stm32, uart_stm32, st7789v..."]
    HAL["Vendor HAL (modules/hal/stm32)<br/>STM32Cube LL/HAL used inside drivers"]
    HW["Hardware: STM32F407VG on Clicker 4"]
    DT[("Devicetree<br/>WHAT hardware exists")]
    KC[("Kconfig<br/>WHAT software is compiled")]

    APP --> SUBSYS --> KERNEL
    APP --> DRV
    SUBSYS --> DRV --> HAL --> HW
    DT -.configures.-> DRV
    KC -.selects.-> SUBSYS
    KC -.selects.-> DRV
    KC -.selects.-> KERNEL
```

### 0.4 What an RTOS gives you, in one picture

With a superloop, everything runs one after another. If drawing the display takes
300 ms, your button is not checked for 300 ms.

With an RTOS, every activity is its own thread. The scheduler switches between them in
microseconds, and always runs the **most important ready** thread:

```mermaid
gantt
    title Superloop vs RTOS (simplified)
    dateFormat x
    axisFormat %L ms
    section Superloop
    Draw display (blocks)       :a1, 0, 300
    Check button (late!)        :a2, 300, 310
    Blink LED (late!)           :a3, 310, 320
    section RTOS
    Display thread (low prio)   :b1, 0, 300
    Button thread (runs at once):crit, b2, 40, 45
    LED thread (every 100 ms)   :b3, 100, 102
    LED thread                  :b4, 200, 202
```

You'll see exactly this on your board in [Lesson 11](#14-lesson-11--a-mikroe-click-library-inside-your-own-app).

---

## 1. The workspace and west

### 1.1 What `setup` created

```
Clickable_Zephyr/                  ← your git repo AND the "west workspace"
├── .west/config                   ← tells west: "the manifest is ./west.yml"
├── west.yml                       ← manifest: which Zephyr version + which modules
├── .venv/                         ← Python virtual env (west + Zephyr's Python tools)
├── deps/                          ← everything west downloaded (git-ignored)
│   ├── zephyr/                    ← Zephyr itself (v4.5.0)
│   └── modules/
│       ├── hal/stm32/             ← STM32Cube HAL + STM32 pin definitions
│       ├── hal/cmsis, cmsis_6/    ← ARM CMSIS core headers
│       └── debug/segger/          ← SEGGER RTT + SystemView
├── boards/mikroe/clicker_4_stm32f407vg/   ← our board definition
├── mikrosdk/                      ← mikroSDK API on top of Zephyr
├── samples/  learn/               ← example apps / course solutions
└── build/                         ← build output (git-ignored)

~/zephyr-sdk-1.0.1/                ← compilers (arm-zephyr-eabi-gcc, gdb, …)
```

### 1.2 What is west?

`west` is Zephyr's command-line tool. It does two jobs:

1. **Multi-repo manager.** Zephyr is made of many git repositories. `west.yml` lists them,
   and `west update` clones them at the right version.
2. **Command runner.** `west build`, `west flash`, `west debug` call CMake, Ninja,
   programmers and GDB for you. Extensions can add commands; we added `west codegrip`.

Try these now:
```bash
west list                     # all repos in the workspace and their versions
west help                     # all commands (look at the bottom: "codegrip")
west boards | grep -i mikroe  # every board Zephyr knows; note ours is in the list
```

Open [`west.yml`](../west.yml). The important lines:
```yaml
    - name: zephyr
      revision: v4.5.0          # ← upgrading Zephyr = change this + `west update`
      import:
        name-allowlist:         # ← only download these modules (Zephyr has ~70)
          - cmsis
          - hal_stm32
          ...
```

### 1.3 A tour of `deps/zephyr`

You'll keep coming back to these folders. Take 10 minutes to open each one:

| Folder | What's inside | Have a look at |
|---|---|---|
| `arch/` | CPU-specific code (context switch, interrupts, MPU) | `arch/arm/core/cortex_m/` |
| `soc/` | Chip-family code and Kconfig | `soc/st/stm32/stm32f4x/` |
| `boards/` | 700+ board definitions | `boards/mikroe/clicker_2/` (sibling of our board) |
| `dts/` | Devicetree for SoCs + **bindings** (`dts/bindings/`) | `dts/arm/st/f4/stm32f407.dtsi` |
| `drivers/` | All drivers | `drivers/gpio/gpio_stm32.c` |
| `include/zephyr/` | Public API headers | `include/zephyr/drivers/gpio.h` |
| `kernel/` | The kernel | `kernel/sched.c`, `kernel/init.c` |
| `subsys/` | Logging, shell, USB, net, fs, … | `subsys/shell/` |
| `lib/` | libc glue, utilities | |
| `samples/` | **~500 ready-made examples**, a great learning resource | `samples/basic/blinky/` |
| `snippets/` | Reusable config bundles (`-S rtt-console`) | |
| `scripts/` | Build tools (Python) | `scripts/dts/` (devicetree compiler) |

---

## 2. Lesson 01: your first app (blinky)

> Solution: [`learn/01_blinky`](../learn/01_blinky)

### 2.1 Create it yourself

```bash
mkdir -p my_apps/blinky/src
```

Every Zephyr application needs **three files**:

```
my_apps/blinky/
├── CMakeLists.txt     ← how to build it
├── prj.conf           ← which Zephyr features to enable (Kconfig)
└── src/main.c         ← your code
```

**`CMakeLists.txt`**
```cmake
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})   # ← pulls in ALL of Zephyr's build system
project(blinky)
target_sources(app PRIVATE src/main.c)                   # ← "app" is a library Zephyr created for you
```
The `find_package(Zephyr)` line does most of the work: by the time it returns, the board,
devicetree and Kconfig have all been processed. More on this in [section 3](#3-what-west-build-really-does).

**`prj.conf`**
```
CONFIG_GPIO=y
```
"Compile in the GPIO driver API." Without this line, `gpio_pin_configure_dt()` wouldn't link.

**`src/main.c`**
```c
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

int main(void)
{
	if (!gpio_is_ready_dt(&led)) {
		printk("LED GPIO controller not ready\n");
		return 0;
	}
	gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);

	printk("Blinky running on %s\n", CONFIG_BOARD);

	while (1) {
		gpio_pin_toggle_dt(&led);
		k_msleep(500);
	}
	return 0;
}
```

### 2.2 Line by line

| Code | Meaning |
|---|---|
| `DT_ALIAS(led0)` | "The devicetree node that the alias `led0` points to." Our board says `led0 = &led_1;`, and `led_1` is LED1 on PC8. |
| `GPIO_DT_SPEC_GET(node, gpios)` | Reads that node's `gpios` property **at compile time** into a struct `{ port = &gpioc device, pin = 8, flags = ACTIVE_HIGH }`. There are no pin numbers in your code. |
| `gpio_is_ready_dt()` | Did the GPIO driver for port C initialise successfully at boot? |
| `GPIO_OUTPUT_INACTIVE` | Output, starting "inactive". *Inactive* is a **logical** level: for an `ACTIVE_LOW` LED it would drive the pin high. The code doesn't need to know. |
| `printk()` | Simplest printing, straight to the console (our USART3 → USB UART click). |
| `CONFIG_BOARD` | Comes from Kconfig: the string `"mikroe_clicker_4_stm32f407vg"`. |
| `k_msleep(500)` | **This thread sleeps** for 500 ms. The CPU goes to other threads, or to the idle thread, which halts the core until the next interrupt (`WFI`). This is the opposite of `Delay_ms()`. |

### 2.3 Build, flash, watch

```bash
west build -b mikroe_clicker_4_stm32f407vg my_apps/blinky -d build/blinky -p
west codegrip -d build/blinky
```
- `-b` = board, `-d` = build directory, `-p` = *pristine* (delete the old build first)

In the serial monitor:
```
*** Booting Zephyr OS build v4.5.0 ***
Blinky running on mikroe_clicker_4_stm32f407vg
```
LED1 blinks. The first line is Zephyr's **boot banner**.

### 2.4 Exercises

1. Blink **LED6** instead. *Hint: change one word.*
2. Make it blink at 5 Hz.
3. Build **the same `main.c`** for a completely different board, without flashing:
   `west build -b nucleo_f429zi my_apps/blinky -d build/other -p`. It builds, because
   every board defines `led0`. This is Zephyr's portability.

<details><summary>Solutions</summary>

1. `DT_ALIAS(led5)` (aliases count from 0: `led0` = LED1 … `led5` = LED6)
2. `k_msleep(100)`, since toggling every 100 ms gives a 200 ms period = 5 Hz
3. Nothing to change. Look at `build/other/zephyr/zephyr.dts` to see what `led0` is on that board.
</details>

---

## 3. What `west build` really does

This is the most important section for understanding Zephyr. Every Zephyr surprise
traces back to one of these steps.

### 3.1 The pipeline

```mermaid
flowchart TD
    subgraph INPUT["Inputs"]
      B["Board: boards/mikroe/clicker_4_stm32f407vg/<br/>*.dts, *_defconfig, board.yml"]
      S["SoC: dts/arm/st/f4/stm32f407.dtsi<br/>soc/st/stm32/..."]
      A["Your app: prj.conf, app.overlay,<br/>Kconfig, src/*.c"]
      SN["Snippets: -S rtt-console"]
    end

    B --> DTS
    S --> DTS
    A --> DTS
    SN --> DTS
    DTS["① Devicetree<br/>C-preprocess + merge all .dts/.dtsi/.overlay<br/>check against bindings (dts/bindings/*.yaml)"]
    DTS --> DTOUT["zephyr.dts (final tree)<br/>devicetree_generated.h (C macros)"]

    DTOUT --> KCONF
    B --> KCONF
    A --> KCONF
    SN --> KCONF
    KCONF["② Kconfig<br/>merge defaults + board defconfig + prj.conf + extras<br/>resolve dependencies"]
    KCONF --> KOUT[".config<br/>autoconf.h (CONFIG_ macros)"]

    KOUT --> CMAKE["③ CMake<br/>decides WHICH files to compile<br/>(e.g. only gpio_stm32.c if CONFIG_GPIO_STM32=y)"]
    DTOUT --> CMAKE
    CMAKE --> NINJA["④ Ninja + GCC<br/>compile kernel, drivers, subsystems, your app<br/>→ libzephyr.a, libapp.a, ..."]
    NINJA --> LINK1["⑤ Link pass 1 → zephyr_pre0.elf"]
    LINK1 --> GEN["⑥ Generate interrupt vector table,<br/>device ordering, etc. from pass 1"]
    GEN --> LINK2["⑦ Final link → zephyr.elf"]
    LINK2 --> OUT["zephyr.elf (debug)<br/>zephyr.hex / zephyr.bin (flash)<br/>zephyr.map (memory map)"]
```

Things to notice:
- **Devicetree runs before Kconfig.** Kconfig can therefore ask "does the devicetree have
  an enabled `st,stm32-spi` node?" That's how drivers switch on automatically.
- Your app is compiled **together with** the kernel and drivers into one image, and
  everything is configured at compile time. There's no dynamic loading and nothing
  unused: if you don't use SPI, no SPI code is in the image.
- Steps ①–③ run at *configure* time (inside `find_package(Zephyr)`). Steps ④–⑦ are the
  normal compile.

### 3.2 Look inside the build folder

After Lesson 01, open these files. Your workflow with Zephyr depends on knowing them:

| File | What it is | When you need it |
|---|---|---|
| `build/blinky/zephyr/zephyr.dts` | **Final devicetree** after merging everything, with comments saying which file each line came from | "Why is my pin/peripheral not what I expected?" |
| `build/blinky/zephyr/include/generated/zephyr/devicetree_generated.h` | Devicetree as thousands of C macros | Understanding the `DT_...` macros |
| `build/blinky/zephyr/.config` | **Final Kconfig**: every option and its value | "Is feature X actually enabled?" |
| `build/blinky/zephyr/include/generated/zephyr/autoconf.h` | Same as `.config`, as `#define CONFIG_...` | |
| `build/blinky/zephyr/zephyr.map` | Linker map: where every function and variable lives | Memory hunting |
| `build/blinky/zephyr/zephyr.elf` | Program with debug info | GDB, addr2line, SystemView |
| `build/blinky/zephyr/zephyr.hex` | What gets flashed | |

Real excerpts from **your** build:

`zephyr.dts`: LED1, with a comment showing exactly which file and line defined it:
```dts
led_1: led_1 {
    gpios = < &gpioc 0x8 0x0 >;  /* in boards/mikroe/clicker_4_stm32f407vg/mikroe_clicker_4_stm32f407vg.dts:30 */
    label = "LED1";              /* in boards/mikroe/clicker_4_stm32f407vg/mikroe_clicker_4_stm32f407vg.dts:30 */
};
```

`devicetree_generated.h`: the same node as macros. This is all that `DT_ALIAS(led0)` and
`GPIO_DT_SPEC_GET` really are:
```c
#define DT_N_ALIAS_led0                            DT_N_S_leds_S_led_1   /* alias → node */
#define DT_N_NODELABEL_led_1                       DT_N_S_leds_S_led_1   /* label → node */
#define DT_N_S_leds_S_led_1_PATH                   "/leds/led_1"
#define DT_N_S_leds_S_led_1_P_gpios_IDX_0_VAL_pin  8
#define DT_N_S_leds_S_led_1_P_label                "LED1"
```
`DT_N_S_leds_S_led_1` reads as **N**ode → **S**ub-node `leds` → **S**ub-node `led_1`.
`_P_gpios` means **P**roperty `gpios`.

`.config` (excerpt). Your `prj.conf` had one line, but the final configuration has ~320
options. Everything else came from defaults, the SoC and the board:
```
CONFIG_GPIO=y
CONFIG_SERIAL=y
CONFIG_CONSOLE=y
CONFIG_UART_CONSOLE=y
CONFIG_PRINTK=y
CONFIG_ARM_MPU=y
CONFIG_MULTITHREADING=y
CONFIG_BOARD_MIKROE_CLICKER_4_STM32F407VG=y
```

### 3.3 Where did my flash and RAM go?

```bash
west build -d build/blinky -t rom_report     # flash usage as a tree
west build -d build/blinky -t ram_report     # RAM usage as a tree
```
Blinky is ~18 KB of flash. About 70% is Zephyr (kernel, GPIO and UART drivers, printk);
your code is a few hundred bytes.

### 3.4 Rebuild rules (this saves a lot of time)

| You changed… | What to run |
|---|---|
| `.c` files | `west build -d build/blinky` (incremental, a few seconds) |
| `prj.conf`, `app.overlay`, `Kconfig` | `west build -d build/blinky`. Zephyr notices and re-runs ① and ②. |
| Board, snippet, or a different app into the same `-d` folder | add `-p` (pristine) |
| Something weird is happening | add `-p` |

Flashing an existing build doesn't need a rebuild: `west codegrip -d build/blinky`.

### 3.5 Exercises

1. In `zephyr.dts`, find the `usart3` node. What is `current-speed`? Which file set it?
2. In `.config`, is `CONFIG_SPI` enabled for blinky? Why or why not?
3. Run `rom_report`. Which part of Zephyr takes the most flash?

<details><summary>Solutions</summary>

1. `115200`, set in our board's `.dts` (the comment shows the file and line).
2. No (`# CONFIG_SPI is not set`). Nothing asked for it, and Zephyr only builds what you enable.
3. Usually the kernel and `drivers/serial`. With `CONFIG_LOG` or `CONFIG_SHELL` enabled, those quickly dominate.
</details>

---

## 4. Lesson 02: Devicetree

> Solution: [`learn/02_devicetree`](../learn/02_devicetree)

### 4.1 Why devicetree?

In mikroSDK, the board is described by `board.h` (pins) plus the NECTO clock scheme, and
the MCU details are hidden in core packages. In Zephyr, **all hardware facts live in one
data structure: the devicetree.** Your code and the drivers read it at compile time.

It answers questions like:
- Which peripherals exist on this chip, and at which addresses? *(SoC `.dtsi`, written by the chip vendor/Zephyr)*
- Which of them does **this board** use, on which pins, at which speed? *(board `.dts`, our file)*
- What did **this application** add or change? *(app `.overlay`, your file)*

```mermaid
flowchart LR
    A["armv7-m.dtsi<br/>(CPU core)"] --> B["stm32f4.dtsi<br/>(family)"] --> C["stm32f407.dtsi<br/>(chip)"]
    C --> D["stm32f407Xg.dtsi<br/>(flash/RAM size)"]
    P["stm32f407v(e-g)tx-pinctrl.dtsi<br/>(pin mux options, from hal_stm32)"]
    D --> E["mikroe_clicker_4_stm32f407vg.dts<br/>(OUR BOARD)"]
    P --> E
    E --> F["app.overlay<br/>(YOUR APP)"]
    F --> G["zephyr.dts<br/>(final result)"]
```

Each layer can **add** nodes and **change** properties of the layers above it.

### 4.2 The syntax in 5 minutes

Open [`boards/mikroe/clicker_4_stm32f407vg/mikroe_clicker_4_stm32f407vg.dts`](../boards/mikroe/clicker_4_stm32f407vg/mikroe_clicker_4_stm32f407vg.dts)
next to this text.

```dts
/ {                                      ← "/" is the root node
    chosen {                             ← special node: "which device plays which role"
        zephyr,console = &usart3;        ← the console is usart3
    };

    leds {                               ← a node (name: "leds")
        compatible = "gpio-leds";        ← which BINDING describes this node (see 4.3)
        led_1: led_1 {                   ← "label: node-name". The label lets you refer to it
            gpios = <&gpioc 8 GPIO_ACTIVE_HIGH>;   ← property: phandle + cells
            label = "LED1";              ← property: string
        };
    };

    aliases {
        led0 = &led_1;                   ← alias: a portable name pointing to a node
    };
};

&usart3 {                                ← "&label { }": modify a node DEFINED ELSEWHERE (in the SoC .dtsi)
    pinctrl-0 = <&usart3_tx_pd8 &usart3_rx_pd9>;   ← which pins (pin mux)
    current-speed = <115200>;            ← property: number
    status = "okay";                     ← ENABLE it. SoC .dtsi files have everything "disabled"
};
```

Vocabulary:

| Term | Example | Meaning |
|---|---|---|
| **node** | `leds { }`, `led_1 { }` | A "thing": a device, a group, a bus |
| **property** | `current-speed = <115200>;` | A fact about the node. `<…>` = 32-bit numbers, `"…"` = string, `[..]` = bytes |
| **label** | `led_1:` | A handle so other places can say `&led_1` |
| **phandle** | `&gpioc` inside `gpios` | A reference to another node, like a pointer |
| **compatible** | `"gpio-leds"`, `"st,stm32-usart"` | Which binding describes the node, and therefore **which driver** handles it |
| **status** | `"okay"` / `"disabled"` | Whether this hardware is used. Disabled nodes get no driver instance. |
| **alias** | `led0 = &led_1;` | A portable name. Samples use `led0`, and every board maps it to a real LED. |
| **chosen** | `zephyr,console = &usart3;` | System-wide roles: console, shell UART, display, flash, SRAM… |
| **pinctrl** | `<&usart3_tx_pd8 …>` | Pin multiplexing (STM32 "alternate function"). `usart3_tx_pd8` is defined in `hal_stm32`'s pinctrl `.dtsi`, which encodes PD8 = AF7. |

### 4.3 Bindings: the "schema" of each node

A **binding** is a YAML file that defines which properties a `compatible` may or must
have, and their types. For example, open
`deps/zephyr/dts/bindings/display/sitronix,st7789v.yaml` (you'll use it in Lesson 10).

```mermaid
flowchart LR
    N["node with<br/>compatible = 'st,stm32-spi'"] -->|matched by| Y["dts/bindings/spi/st,stm32-spi.yaml<br/>(allowed properties + types)"]
    Y -->|validates| N
    N -->|and selects| D["drivers/spi/spi_stm32.c<br/>(DT_DRV_COMPAT st_stm32_spi)"]
```

**Important consequence:** only properties declared in a binding become C macros.
The root node's `model = "..."` has no binding, so `DT_PROP(DT_ROOT, model)` **does not
compile**. Lesson 02's code ran into exactly this; that's why it prints `CONFIG_BOARD_TARGET`.

### 4.4 Overlays: changing the hardware description for one app

Create `my_apps/dt/app.overlay`. Zephyr picks up a file with that name in the app folder
automatically:

```dts
/ {
	aliases {
		heartbeat-led = &led_6;            /* a new alias, just for this app */
	};

	zephyr,user {                          /* free-form node for YOUR settings */
		blink-ms = <250>;
		greeting = "Hello from the devicetree!";
		chase-gpios = <&gpioc 8 GPIO_ACTIVE_HIGH>,   /* LED1 */
			      <&gpioa 8 GPIO_ACTIVE_HIGH>,   /* LED2 */
			      <&gpiob 13 GPIO_ACTIVE_HIGH>;  /* LED3 */
	};
};

&usart3 {
	current-speed = <115200>;
};
```

`zephyr,user` is a special node: any properties are allowed there, so it's the place for
app-specific hardware settings.

### 4.5 Reading the devicetree from C

The full code is in [`learn/02_devicetree/src/main.c`](../learn/02_devicetree/src/main.c). The key macros:

```c
#define USER_NODE DT_PATH(zephyr_user)                 /* node by path (- becomes _, , becomes _) */

DT_PROP(USER_NODE, blink_ms)                           /* → 250       (blink-ms: - becomes _) */
DT_PROP(USER_NODE, greeting)                           /* → "Hello from the devicetree!" */
DT_PROP(DT_NODELABEL(rcc), clock_frequency)            /* → 168000000 */
DT_CHOSEN(zephyr_console)                              /* → the usart3 node */
DT_NODE_FULL_NAME(DT_CHOSEN(zephyr_console))           /* → "serial@40004800" */

GPIO_DT_SPEC_GET(DT_ALIAS(heartbeat_led), gpios)       /* → {gpioa device, 10, ACTIVE_HIGH} */

/* Arrays and iteration happen at compile time too: */
DT_FOREACH_PROP_ELEM_SEP(USER_NODE, chase_gpios, GPIO_DT_SPEC_GET_BY_IDX, (,))
DT_FOREACH_CHILD(DT_PATH(leds), PRINT_LED)             /* calls PRINT_LED(node) for each LED */
```

Rule of thumb for names: in C, `-` and `,` in devicetree names become `_`.
`heartbeat-led` → `heartbeat_led`, `zephyr,user` → `zephyr_user`.

All of this is **zero-cost**: the values are compile-time constants. There's no parsing at
runtime and no devicetree in flash.

### 4.6 Build and run

```bash
west build -b mikroe_clicker_4_stm32f407vg learn/02_devicetree -d build/dt -p
west codegrip -d build/dt
```
Output:
```
Hello from the devicetree!
Board       : mikroe_clicker_4_stm32f407vg/stm32f407xx
CPU clock   : 168000000 Hz
Console     : serial@40004800 @ 115200 baud
LEDs on this board:
  LED1   -> gpio@40020800 pin 8
  ...
```

### 4.7 Exercises

1. In `app.overlay`, set `&usart3 { current-speed = <9600>; }`. Rebuild and flash.
   What does your terminal show? Change the terminal to 9600. Now?
2. Add `LED4` to `chase-gpios`. Which port and pin does it use? Look in the board `.dts`.
3. Break things: in the overlay, write `&led_1 { status = "disabled"; };` and build. It
   still builds! Now try `&gpioc { status = "disabled"; };` instead and read the error. What's the difference?
4. Open `build/dt/zephyr/zephyr.dts` and find your `zephyr,user` node. Is it there?

<details><summary>Solutions</summary>

1. Garbage characters, because the baud rates don't match. At 9600 it's readable again. Devicetree changed the hardware configuration without any code change.
2. `<&gpiob 5 GPIO_ACTIVE_HIGH>`
3. LED nodes have no driver: they are just data (a pin description), so disabling one changes nothing for code that reads its `gpios`. `gpioc` is a **device** with a driver. Disabling it removes the driver instance, and the build fails with `error: '__device_dts_ord_41' undeclared`, meaning "your code references a device that doesn't exist". Zephyr catches it **at build time**, not at runtime.
4. Yes, merged in, with a comment pointing to your `app.overlay`.
</details>

---

## 5. Lesson 03: Kconfig

> Solution: [`learn/03_kconfig`](../learn/03_kconfig)

### 5.1 What Kconfig is

Kconfig is the same configuration system the Linux kernel uses. There are thousands of
options (`CONFIG_xxx`). Each one has a type (`bool`, `int`, `string`, `hex`), a default,
dependencies, and help text. They decide **what is compiled and how**:
- `CONFIG_SHELL=y` adds the shell subsystem
- `CONFIG_MAIN_STACK_SIZE=2048` sets main's stack size
- `CONFIG_LOG_DEFAULT_LEVEL=4` makes logging show debug messages

> **Devicetree = what hardware exists. Kconfig = what software is built.**
> If you're unsure where something goes: pins, addresses and speeds of hardware go in
> devicetree; features, buffer sizes and debug options go in Kconfig.

### 5.2 Where the final value comes from

```mermaid
flowchart TB
    K1["Kconfig files: defaults<br/>(every driver/subsystem defines its own options)"] --> M
    K2["SoC defaults<br/>soc/st/stm32/..."] --> M
    K3["Board defconfig<br/>mikroe_clicker_4_stm32f407vg_defconfig"] --> M
    K4["prj.conf<br/>(your app)"] --> M
    K5["EXTRA_CONF_FILE / snippets<br/>-DEXTRA_CONF_FILE=x.conf, -S rtt-console"] --> M
    K6["menuconfig / guiconfig<br/>(temporary, until pristine build)"] --> M
    M{{"Merge in this order<br/>(later wins) + check dependencies"}} --> OUT[".config + autoconf.h"]
```

### 5.3 Dependencies: why your setting is sometimes ignored

Kconfig options depend on each other. For example, from `drivers/gpio/Kconfig.stm32`
(simplified):
```kconfig
config GPIO_STM32
	bool "GPIO Driver for STM32 family of MCUs"
	default y
	depends on DT_HAS_ST_STM32_GPIO_ENABLED   ← only if the devicetree has an enabled STM32 GPIO node
```
If you set an option whose dependencies aren't met, Kconfig can't apply it. Zephyr treats
that warning as an **error** and stops the configure step:
```
warning: FOO (defined at ...) was assigned the value 'y' but got the value 'n'. Check these unsatisfied dependencies: ...
error: Aborting due to Kconfig warnings
```
Read the "unsatisfied dependencies" part: it tells you exactly what else to enable.

`select` is the opposite: it forces another option on. Our `mikrosdk/Kconfig` has
`config MIKROSDK_SPI ... select SPI`, so enabling the mikroSDK SPI layer turns on Zephyr SPI.

### 5.4 Interactive configuration

```bash
west build -d build/blinky -t menuconfig     # text UI in the terminal
west build -d build/blinky -t guiconfig      # graphical window
```
- `/` searches. Try searching for `MAIN_STACK`.
- `?` shows help **and the dependencies** of the selected option.
- Changes are saved to `build/.../.config` only. A pristine build forgets them.
  Put anything you want to keep into `prj.conf`.

### 5.5 Your own options

An app can define its own options in a file called `Kconfig` in the app folder:

```kconfig
menu "Lesson 03 options"

config APP_BLINK_MS
	int "LED blink period in ms"
	range 10 5000
	default 500

config APP_USE_ALL_LEDS
	bool "Blink all six LEDs instead of only LED1"
	default n

config APP_GREETING
	string "Text printed at boot"
	default "Hello Kconfig"

endmenu

source "Kconfig.zephyr"      # ← REQUIRED last line: brings in all of Zephyr's options
```

`prj.conf`:
```
CONFIG_GPIO=y
CONFIG_APP_BLINK_MS=200
CONFIG_APP_USE_ALL_LEDS=y
CONFIG_APP_GREETING="Configured by prj.conf"
```

How the types appear in C:

| Kconfig | In C | Use |
|---|---|---|
| `bool` = y | `#define CONFIG_APP_USE_ALL_LEDS 1` | `#ifdef` / `#if defined(...)` / `IS_ENABLED(...)` |
| `bool` = n | *not defined at all* | |
| `int` | `#define CONFIG_APP_BLINK_MS 200` | a number |
| `string` | `#define CONFIG_APP_GREETING "Configured by prj.conf"` | a string literal |

`IS_ENABLED(CONFIG_X)` is better than `#ifdef` in normal code: it evaluates to 0 or 1, so
**both branches are still compiled and type-checked**, and the optimizer removes the dead one.

### 5.6 Exercises

1. Build lesson 03 and run `menuconfig`. Find "Lesson 03 options" and change the period.
   Rebuild with `west build -d …` (not pristine). Is the change kept? Now rebuild with `-p`. Is it still kept?
2. Set `CONFIG_APP_BLINK_MS=1` in `prj.conf`. What happens? Why?
3. Find out what `CONFIG_SHELL` depends on and what it selects (use `?` in menuconfig).

<details><summary>Solutions</summary>

1. Kept after a normal rebuild, lost after `-p`, because pristine builds start again from `prj.conf`.
2. The configure step **stops**: `user value 1 on the int symbol APP_BLINK_MS ... ignored due to being outside the active range ([10, 5000])`, followed by `error: Aborting due to Kconfig warnings`. Zephyr refuses to build with a configuration that isn't what you asked for.
3. Look at the help screen. It shows "Depends on:" and "Selects:" lists, including `SERIAL`, `CONSOLE` and friends.
</details>

---

## 6. From devicetree node to running driver

No new app here: this section explains what happened in all your previous builds.

### 6.1 How a driver ends up in your firmware

```mermaid
flowchart TD
    A["Board .dts:<br/>&spi1 { status = 'okay'; pinctrl-0 = ... }"] --> B
    B["Devicetree tooling:<br/>DT_HAS_ST_STM32_SPI_ENABLED = y"] --> C
    C["Kconfig:<br/>SPI_STM32 'default y' + 'depends on DT_HAS_ST_STM32_SPI_ENABLED'<br/>→ enabled automatically once your app has CONFIG_SPI=y"] --> D
    D["CMake: compile drivers/spi/spi_stm32.c"] --> E
    E["In the driver: DT_INST_FOREACH_STATUS_OKAY(...)<br/>→ one DEVICE_DT_DEFINE() per enabled node<br/>(spi1 and spi3 here → 2 instances)"] --> F
    F["Each instance = one 'struct device' in flash:<br/>name, config (base address, pins, clocks),<br/>data (runtime state), API (function pointers), init function"] --> G
    G["At boot: init function runs at its init level"] --> H
    H["Your code: DEVICE_DT_GET(DT_NODELABEL(spi1))<br/>→ pointer to that struct device, resolved at link time"]
```

A `struct device` is essentially:
```c
struct device {
	const char *name;          /* "spi@40013000" */
	const void *config;        /* constant: base address, IRQ, clocks, pinctrl  (FLASH) */
	void *data;                /* variable: runtime state, locks, buffers        (RAM)   */
	const void *api;           /* table of function pointers: transceive, ...            */
	struct device_state *state;/* did init succeed? → device_is_ready()                  */
	...
};
```
Calling `spi_transceive(dev, ...)` simply calls `dev->api->transceive(...)`. That is how one
API works on every vendor's chip.

### 6.2 The boot sequence

What happens between power-on and your `main()`. This is from `kernel/init.c`:

```mermaid
sequenceDiagram
    participant HW as Reset
    participant ARCH as arch/arm (startup)
    participant K as Kernel (z_cstart)
    participant MAIN as main thread (bg_thread_main)
    participant APP as Your code

    HW->>ARCH: reset vector: set up stack, copy .data, zero .bss
    ARCH->>K: z_cstart()
    K->>K: SYS_INIT level EARLY
    K->>K: SYS_INIT level PRE_KERNEL_1<br/>(clock control, GPIO ports, UART console...)
    K->>K: SYS_INIT level PRE_KERNEL_2<br/>(system timer)
    K->>MAIN: create main + idle threads, start scheduler
    MAIN->>MAIN: SYS_INIT level POST_KERNEL<br/>(drivers that need the kernel: SPI, I2C, display...)
    MAIN->>MAIN: print "*** Booting Zephyr OS ***"
    MAIN->>MAIN: SYS_INIT level APPLICATION
    MAIN->>APP: start K_THREAD_DEFINE threads (they run when they have the CPU)
    MAIN->>APP: main()
    APP-->>MAIN: return (optional): main thread ends, others keep running
```

- Every driver instance declares its **init level** and a **priority** within that level.
- If a driver's init fails, its `device_is_ready()` returns false. That's why every
  example checks it.
- You can run your own code at any level: `SYS_INIT(my_func, APPLICATION, 0);`.
  Lesson 09 does this to enable division-by-zero trapping.

### 6.3 See it on your board

Build the tour sample (it has the shell enabled):
```bash
west build -b mikroe_clicker_4_stm32f407vg samples/zephyr_tour -d build/tour -p
west codegrip -d build/tour
```
In the terminal:
```
uart:~$ device list
devices:
- rcc@40023800 (READY)
- gpio@40020000 (READY)        ← gpioa
...
- serial@40004800 (READY)      ← usart3 (console)
- spi@40013000 (READY)         ← spi1
...
```
Every line is one `DEVICE_DT_DEFINE` instance created from **your board's devicetree**.

### 6.4 Exercise

Open `deps/zephyr/drivers/serial/uart_stm32.c` and `deps/zephyr/drivers/spi/spi_stm32.c`.
In each, search for `DT_DRV_COMPAT` and `DEVICE_DT_INST_DEFINE` (near the end of the file). Find:
1. which `compatible` each driver handles
2. which init level each uses, and why they differ
3. the line that creates one instance per enabled node

<details><summary>Solution</summary>

1. `st_stm32_uart` (this one file also handles `st,stm32-usart` nodes) and `st_stm32_spi`.
2. UART: `PRE_KERNEL_1`, because the console must work before the kernel even starts, so boot messages and early crashes can be printed. SPI: `POST_KERNEL`, because it uses kernel objects (semaphores to wait for transfers).
3. `DT_INST_FOREACH_STATUS_OKAY(STM32_UART_INIT)`: "for every node with this compatible and `status = "okay"`, expand this macro". With our board, that's three UARTs and two SPIs.
</details>

---

## 7. Lesson 04: threads and the scheduler

> Solution: [`learn/04_threads`](../learn/04_threads)

### 7.1 What is a thread?

A thread has **four things**:
1. an **entry function** (normal C function, usually an endless loop)
2. its **own stack** (local variables, call chain). You choose the size.
3. a **priority**
4. a **state**: running, ready, waiting…

The CPU runs one thread at a time. The **scheduler** decides which one, and the
**context switch** saves the registers of one thread and restores another's. On Cortex-M
this takes about 1 µs at 168 MHz.

### 7.2 Thread states

```mermaid
stateDiagram-v2
    [*] --> Ready: created / started
    Ready --> Running: scheduler picks it (highest priority ready)
    Running --> Ready: preempted by higher priority or k_yield() / time slice over
    Running --> Waiting: k_msleep(), k_sem_take(), k_msgq_get(), k_mutex_lock()...
    Waiting --> Ready: timeout expired, semaphore given, message arrived...
    Running --> [*]: entry function returns
```

The key idea: **a waiting thread costs zero CPU.** When no thread is ready, the
**idle thread** runs and puts the core to sleep (`WFI`) until the next interrupt.

### 7.3 Priorities

```
 higher priority ◄────────────────────────────────────────────► lower priority

  -16 ... -1  │  0   1   2   ...   14  │  15
 COOPERATIVE  │      PREEMPTIBLE        │  idle
 (never       │ main() runs at 0        │  thread
 preempted by │ your threads: 1..14     │
 other threads│                         │
```

- **Lower number = more important.** This is the opposite of some other RTOSes.
- **Preemptible** (0…14 on this build): if a higher-priority thread becomes ready, it
  takes the CPU *immediately*.
- **Cooperative** (negative): keeps the CPU until it sleeps, waits or yields. Used for
  very time-critical code. Be careful with it.
- **Equal priorities** share the CPU in **time slices** of 20 ms (`CONFIG_TIMESLICE_SIZE=20`).
- **Interrupts** beat every thread.

### 7.4 The lesson app

Three threads blink LED1, LED2 and LED3 at 100, 300 and 1000 ms. They're defined
statically and start automatically at boot:

```c
K_THREAD_DEFINE(fast,   512, blinker, &led1, (void *)100,  NULL, 5, 0, 0);
K_THREAD_DEFINE(medium, 512, blinker, &led2, (void *)300,  NULL, 7, 0, 0);
K_THREAD_DEFINE(slow,   512, blinker, &led3, (void *)1000, NULL, 9, 0, 0);
//              name  stack  entry    p1     p2            p3  prio opts delay
```
All three use **the same function** with different arguments, like three objects of one
class. The 512-byte stacks are reserved at compile time. Zephyr needs no heap for this.

Build and flash:
```bash
west build -b mikroe_clicker_4_stm32f407vg learn/04_threads -d build/threads -p
west codegrip -d build/threads
```
All three LEDs blink independently. `main()` printed one line and **returned**, and nothing
stopped: in Zephyr, `main` is just one thread among many.

### 7.5 Experiment: starvation (important!)

In `learn/04_threads/prj.conf`, set `CONFIG_APP_STARVE=y`. The `fast` thread (priority 5,
the most important) now uses `k_busy_wait()` instead of `k_msleep()`. It never gives up the CPU.

Rebuild and flash, then watch the LEDs.

<details><summary>What happens and why</summary>

Only LED1 blinks. LED2 and LED3 **freeze**: they're lower priority, and the highest-priority
ready thread **always** runs. `fast` is never waiting, so the others never get the CPU.
This is **starvation**.

Lessons:
- **Never busy-wait in a thread**: sleep, or wait on something.
- This is exactly why our mikroSDK layer maps `Delay_ms()` to `k_msleep()` and not to a busy loop.
- Time slicing doesn't help here, because it only rotates threads of **equal** priority.
  Try giving all three priority 7 with `CONFIG_APP_STARVE=y`.
</details>

### 7.6 How big should a stack be?

Too small → stack overflow → crash (Lesson 09 shows what that looks like).
Too big → wasted RAM. Measure it:
```
uart:~$ kernel thread stacks
0x20000a18 fast       (real size  512):  unused  328  usage  184 /  512 (35 %)
...
```
(this needs `CONFIG_INIT_STACKS=y` + `CONFIG_THREAD_STACK_INFO=y`; the shell lessons have them)

### 7.7 Exercises

1. Add a 4th thread that blinks LED4 every 50 ms at priority 3.
2. Make `slow` cooperative (priority -1), keeping `k_msleep`. Does anything change? Why not?
3. Swap `k_msleep(period_ms)` for `k_yield()` in all three. What happens?

<details><summary>Solutions</summary>

1. `K_THREAD_DEFINE(fastest, 512, blinker, &led4, (void *)50, NULL, 3, 0, 0);` plus a `gpio_dt_spec` for `led3`.
2. Nothing visible: it still sleeps most of the time. Cooperative only matters while the thread *runs*.
3. The LEDs toggle extremely fast and look half-lit. `k_yield` only lets **equal or higher** priority threads run; it doesn't wait.
</details>

---

## 8. Lesson 05: interrupts and work queues

> Solution: [`learn/05_interrupts`](../learn/05_interrupts)

### 8.1 The ISR rules

An interrupt service routine (ISR) runs **outside** any thread, on a separate interrupt
stack, and blocks all lower-priority interrupts and all threads while it runs.

| In an ISR you MAY | In an ISR you MUST NOT |
|---|---|
| set/clear GPIOs, read registers | sleep (`k_msleep`) |
| `k_sem_give()`, `k_msgq_put(..., K_NO_WAIT)` | wait (`K_FOREVER` / any timeout other than `K_NO_WAIT`) |
| `k_work_submit()` | lock a mutex |
| update `atomic_t` variables | do slow things (printing, SPI transactions, …) |

The pattern: **the ISR records "something happened" and hands the work to a thread.**

### 8.2 The system work queue

Zephyr has a ready-made thread for this: the **system work queue**. You describe a job
(`struct k_work` + handler function), and an ISR "submits" it. The work queue thread then
runs the handler as soon as it can, in **thread context**, where everything is allowed.

```mermaid
sequenceDiagram
    participant BTN as Button T1 (PE10)
    participant ISR as button_isr()<br/>(interrupt context)
    participant WQ as System work queue thread
    participant LOG as Log/console

    BTN->>ISR: edge → EXTI interrupt
    ISR->>ISR: atomic_inc(&isr_count)
    ISR->>WQ: k_work_submit(&button_work)
    Note over ISR: ISR returns after ~1 µs
    WQ->>WQ: button_work_handler()
    WQ->>WQ: gpio_pin_toggle_dt(LED1)
    WQ->>LOG: LOG_INF("button T1 event #...")
```

### 8.3 Setting up a GPIO interrupt

```c
gpio_pin_configure_dt(&button, GPIO_INPUT);                 /* 1. pin as input              */
gpio_init_callback(&button_cb, button_isr, BIT(button.pin)); /* 2. describe the callback     */
gpio_add_callback(button.port, &button_cb);                  /* 3. register with GPIO port   */
gpio_pin_interrupt_configure_dt(&button, GPIO_INT_EDGE_TO_ACTIVE); /* 4. enable the interrupt */
```
`GPIO_INT_EDGE_TO_ACTIVE` means "the edge where the pin becomes *active*". Active is
defined in devicetree (`GPIO_ACTIVE_HIGH`/`LOW`), so the code works for both kinds of
button wiring.

### 8.4 ★ Help the project: find the button polarity

The Clicker 4 board file currently **guesses** that buttons are `GPIO_ACTIVE_HIGH`
(pressed = high). Lesson 05 prints the raw level when idle:
```
[00:00:00.001,000] <inf> lesson05: T1 idle raw level = 0 (this tells us the button's polarity)
```
- idle `0` → pressed = high → `GPIO_ACTIVE_HIGH` is **correct**
- idle `1` → pressed = low → the board file must say `GPIO_ACTIVE_LOW`

Then press T1 and check that every press toggles LED1 once. If it toggles on *release*
instead, the polarity is wrong. **Please report the result.** It fixes the board definition.

### 8.5 Exercises

1. Make T2 (`sw1`) toggle LED2 the same way.
2. Put `k_msleep(100)` inside `button_isr` and build. Then flash and press. What happens?
3. Press T1 quickly many times. Is `isr_count` sometimes bigger than the number of presses? Why?

<details><summary>Solutions</summary>

1. A second `gpio_callback` + `k_work`, or one ISR that checks the `pins` bitmask.
2. It may build, but at runtime Zephyr asserts or crashes: sleeping in an ISR is illegal. With `CONFIG_ASSERT=y` you get a clear message.
3. Yes. Mechanical buttons **bounce** (several edges per press). Lesson 07 fixes this with a debounce timer.
</details>

---

## 9. Lesson 06: threads talking to each other

> Solution: [`learn/06_sync`](../learn/06_sync)

### 9.1 The toolbox

| Primitive | Analogy | Use it for |
|---|---|---|
| `k_sem` **semaphore** | a counter of "tickets" | "something happened": signalling, counting events |
| `k_mutex` **mutex** | a key to one room | protecting shared data/hardware so **only one thread** uses it at a time |
| `k_msgq` **message queue** | a mailbox with fixed-size letters | passing **data** (copied) between threads/ISRs |
| `k_fifo` / `k_lifo` | a queue of pointers | passing buffers without copying |
| `k_event` | a set of flags | waiting for any/all of several events |
| `k_pipe` | a byte stream | streaming bytes |
| `zbus` | publish/subscribe channels | larger apps: decoupled modules |

### 9.2 The lesson app

```mermaid
flowchart LR
    T1["T1"] --> ISR
    T2["T2"] --> ISR
    T3["T3"] --> ISR
    ISR["button_isr()<br/>k_msgq_put(K_NO_WAIT)"] -->|"struct press<br/>{button, time}"| Q[("press_q<br/>k_msgq, 16 deep")]
    Q -->|k_msgq_get K_FOREVER| C["consumer thread<br/>prio 5"]
    C -->|toggle| L["LED1..3"]
    C -->|"every 5 presses:<br/>k_sem_give"| S(("stats_sem"))
    S -->|k_sem_take K_FOREVER| ST["stats thread<br/>prio 8"]
    C --> M{{"print_lock<br/>k_mutex"}}
    ST --> M
    M --> U["console"]
```

Key lines:
```c
K_MSGQ_DEFINE(press_q, sizeof(struct press), 16, 4);   /* type size, 16 slots, 4-byte aligned */
K_SEM_DEFINE(stats_sem, 0, 1);                          /* starts at 0, max 1 */
K_MUTEX_DEFINE(print_lock);

/* ISR: never block */
k_msgq_put(&press_q, &p, K_NO_WAIT);

/* consumer: sleep until a message arrives (no CPU used while waiting) */
k_msgq_get(&press_q, &p, K_FOREVER);
```

Build, flash, and press T1, T2, T3:
```
[consumer] button/time_ms 1 5231
[consumer] button/time_ms 3 5872
...
[stats   ] button/presses 1 2
[stats   ] button/presses 2 1
[stats   ] button/presses 3 2
```

### 9.3 Timeouts: the three ways to wait

Every waiting call takes a timeout:
- `K_NO_WAIT`: don't wait; return an error right away if not possible (**the only option in ISRs**)
- `K_FOREVER`: wait as long as needed
- `K_MSEC(100)`, `K_SECONDS(2)`: wait at most that long; returns `-EAGAIN` on timeout

### 9.4 Why the mutex matters: priority inversion

A mutex isn't just a binary semaphore. Zephyr mutexes do **priority inheritance**:
if a low-priority thread holds the mutex and a high-priority thread waits for it, the
low-priority thread is *temporarily boosted*, so a medium-priority thread can't block both.
That is why shared hardware (an SPI bus, a display) should be protected with a mutex, not a semaphore.

### 9.5 Exercises

1. Change the queue depth to 2, then press buttons very fast. What happens to presses, and where?
2. Remove the mutex (call `printk` directly). Do lines ever get mixed? (It's rare with `printk`, but think about why it could happen.)
3. Make stats print every 3 presses, and also every 10 seconds even with no presses. *Hint: `k_sem_take` with a timeout.*

<details><summary>Solutions</summary>

1. `k_msgq_put(..., K_NO_WAIT)` fails when the queue is full, so presses are **dropped in the ISR**. Check its return value to count drops.
2. Output from two threads can interleave when one thread is preempted mid-print.
3. `if (k_sem_take(&stats_sem, K_SECONDS(10)) == -EAGAIN) { /* timeout */ }`, then print either way.
</details>

---

## 10. Lesson 07: time and timers

> Solution: [`learn/07_timers`](../learn/07_timers)

### 10.1 How Zephyr keeps time

```
hardware cycles  : 168 000 000 per second  (CPU clock, SysTick counts these)
kernel ticks     :      10 000 per second  (CONFIG_SYS_CLOCK_TICKS_PER_SEC) → 0.1 ms resolution
```
- All timeouts (`k_msleep`, `K_MSEC(…)`, timers) are rounded **up** to whole ticks.
- Zephyr is **tickless**: it doesn't interrupt every tick. It programs the timer for the
  next event that is actually due, which saves power.
- `k_uptime_get()` = ms since boot (64-bit). `k_cycle_get_32()` = raw CPU cycles, for precise measurement.

### 10.2 Three tools

| Tool | Callback runs in | Use for |
|---|---|---|
| `k_timer` | **interrupt context** (rules from lesson 05 apply!) | precise periodic actions, short work |
| `k_work_delayable` | **system work queue thread** | "do X in N ms" where X may log/sleep; debouncing |
| `k_msleep` in your own thread | your thread | simple periodic loops |

### 10.3 Debouncing, the Zephyr way

```c
static void button_isr(...)
{
	raw_edges++;
	k_work_reschedule(&debounce_work, K_MSEC(30));   /* every bounce RESTARTS the 30 ms countdown */
}
static void debounced(struct k_work *work)            /* runs once, 30 ms after the LAST bounce */
{
	if (gpio_pin_get_dt(&button) == 1) { /* really pressed */ }
}
```
```mermaid
gantt
    title Debounce with k_work_reschedule (30 ms)
    dateFormat x
    axisFormat %L ms
    section Pin
    bounce bounce bounce  :a1, 0, 8
    stable pressed        :a2, 8, 120
    section Countdown
    restarted on every edge :b1, 0, 8
    30 ms after last edge   :b2, 8, 38
    section Work handler
    debounced() runs ONCE   :crit, c1, 38, 40
```

### 10.4 Run it

```
ticks per second  : 10000
cycles per second : 168000000
k_busy_wait(1000) took 168xxx cycles = 1000 us
press #1 (raw edges so far: 4)        ← 4 edges, but only 1 press counted
```

### 10.5 Exercises

1. Make LED1 blink with a 10% duty cycle (on for 100 ms, off for 900 ms) using **one** `k_timer`.
2. Measure how long `printk("hello\n")` takes in cycles and µs. Why is it so slow?

<details><summary>Hints</summary>

1. Toggle in the timer callback, and alternate the next period with `k_timer_start()` inside the callback, or keep a counter.
2. ~0.5 ms at 115200 baud: `printk` waits for the UART to send each byte. That's why the **logging** subsystem in Lesson 08 is *deferred*.
</details>

---

## 11. Lesson 08: logging and the shell

> Solution: [`learn/08_logging_shell`](../learn/08_logging_shell)

### 11.1 Logging vs printk

| | `printk` | `LOG_INF` & co. |
|---|---|---|
| Speed | slow (waits for the UART) | **fast**: just copies the message into a buffer |
| Output | console | console, RTT, shell, file system, network… (backends) |
| Levels | no | ERR / WRN / INF / DBG, per module, changeable **at runtime** |
| Metadata | none | timestamp, module name, colour |
| In ISRs | works, but slow | safe and fast |

```mermaid
flowchart LR
    T1["thread A<br/>LOG_INF(...)"] --> BUF[("log buffer")]
    T2["ISR<br/>LOG_WRN(...)"] --> BUF
    BUF --> LT["log processing thread<br/>(low priority, when CPU is free)"]
    LT --> B1["UART / shell backend"]
    LT --> B2["RTT backend"]
```

Usage:
```c
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(lesson08, LOG_LEVEL_DBG);   /* once per .c file: name + compiled-in max level */

LOG_ERR("this is an error message");
LOG_WRN("this is a warning");
LOG_INF("value = %d", x);
LOG_DBG("only when debug level is enabled");
LOG_HEXDUMP_INF(buf, len, "received:");
```
Output:
```
[00:00:00.012,300] <err> lesson08: this is an error message
[00:00:00.012,400] <wrn> lesson08: this is a warning
```
Messages below the level given to `LOG_MODULE_REGISTER` aren't even compiled in, so they cost nothing.

### 11.2 The shell

The shell is an interactive command line running **inside your firmware**. Enable it with
`CONFIG_SHELL=y` and add command modules: `CONFIG_KERNEL_SHELL`, `CONFIG_DEVICE_SHELL`,
`CONFIG_GPIO_SHELL`… Press **Tab** to auto-complete. It's the best way to explore Zephyr.

| Command | Shows |
|---|---|
| `help` | all commands |
| `kernel thread list` | all threads, priority, state, stack, CPU usage |
| `kernel thread stacks` | stack usage of every thread |
| `kernel uptime` / `kernel version` / `kernel reboot cold` | |
| `device list` | every driver instance and whether it's ready |
| `gpio get gpioe 10` | read button T1 |
| `gpio conf gpioc 8 o` then `gpio set gpioc 8 1` | drive LED1 by hand |
| `log status` | log level of every module |
| `log enable dbg lesson08` / `log disable lesson08` | change log levels at runtime |

### 11.3 Your own commands

```c
static int cmd_led_on(const struct shell *sh, size_t argc, char **argv)
{
	int i = parse_led(sh, argv[1]);          /* argv[0] = "on", argv[1] = the number */
	...
	shell_print(sh, "LED%d on", i + 1);
	return 0;                                 /* 0 = success, negative errno = failure */
}

SHELL_STATIC_SUBCMD_SET_CREATE(led_cmds,
	SHELL_CMD_ARG(on,     NULL, "Turn LED on: led on <1-6>", cmd_led_on,     2, 0),
	SHELL_CMD_ARG(off,    NULL, "Turn LED off",              cmd_led_off,    2, 0),
	SHELL_CMD_ARG(toggle, NULL, "Toggle LED",                cmd_led_toggle, 2, 0),
	SHELL_SUBCMD_SET_END);
SHELL_CMD_REGISTER(led, &led_cmds, "Control the Clicker 4 LEDs", NULL);
/*                  └ "led on 3", "led off 3", "led toggle 6"          2 = mandatory args (incl. the command) */
```

### 11.4 Exercises

1. Type `led on 3`, then `log enable dbg lesson08`, then `led off 3`. What new line appears?
2. Add `led all on` / `led all off`.
3. Run `kernel thread list`. Which threads exist that you didn't create? What does each do?

<details><summary>Solutions</summary>

3. `idle` (runs when nothing else can), `main`, `sysworkq` (the system work queue, lesson 05), `shell_uart` (the shell itself), `logging` (the log processing thread). Every subsystem you enable may add threads, and now you can see them.
</details>

---

## 12. Lesson 09: debugging and tracing

> Solution: [`learn/09_debugging`](../learn/09_debugging)

### 12.1 Crash on purpose

```bash
west build -b mikroe_clicker_4_stm32f407vg learn/09_debugging -d build/dbg -p
west codegrip -d build/dbg
```
```
uart:~$ crash stack
```
You'll get something like:
```
E: ***** MPU FAULT *****
E:   Stacking error (context area might be not valid)
...
E: r15/pc:  0x08001234
E: >>> ZEPHYR FATAL ERROR 2: Stack overflow on CPU 0
E: Current thread: 0x20001234 (shell_uart)
E: Halting system
```
How to read it:
1. **What:** `Stack overflow`. Other common reasons: `CPU exception` (bad pointer, division by zero…), `Kernel panic` (failed assert, k_panic).
2. **Who:** `Current thread: shell_uart`. The shell thread was running our recursive function.
3. **Where:** the PC (program counter) address. Turn it into a file and line:
   ```bash
   ~/zephyr-sdk-1.0.1/gnu/arm-zephyr-eabi/bin/arm-zephyr-eabi-addr2line -e build/dbg/zephyr/zephyr.elf 0x08001234
   # → learn/09_debugging/src/main.c:21
   ```

Reset the board (or reflash) and try the others: `crash null`, `crash divzero`, `crash assert`.

### 12.2 The safety nets used (`prj.conf`)

| Option | What it catches |
|---|---|
| `CONFIG_HW_STACK_PROTECTION` | stack overflow, instantly, via an MPU guard region below each stack |
| `CONFIG_ASSERT` | `__ASSERT()` checks in Zephyr's own code and yours. **Catches many API misuses.** Use it in development. |
| `CONFIG_NULL_POINTER_EXCEPTION_DETECTION_MPU` | NULL dereference. **On STM32, address 0 mirrors flash**, so without this, `*(int *)0` silently returns data! Try it: comment the option out and run `crash null`. |
| `CONFIG_EXTRA_EXCEPTION_INFO` | more registers in the crash dump |
| `CONFIG_RESET_ON_FATAL_ERROR=n` | halt instead of rebooting, so you can read the message |
| `CONFIG_THREAD_ANALYZER` (tour sample) | periodic report of stack and CPU usage per thread |

A good habit: keep a `debug.conf` with these options and build with
`-DEXTRA_CONF_FILE=debug.conf` while developing.

### 12.3 Step-through debugging with GDB

**With a SEGGER J-Link** on the SWD header (Zephyr supports this directly):
```bash
west debug -d build/dbg          # flashes, starts GDB server + GDB, stops at main()
```
Useful GDB commands:
```
(gdb) break main              (gdb) continue        (gdb) next / step
(gdb) info threads            ← Zephyr threads (needs CONFIG_DEBUG_THREAD_INFO)
(gdb) bt                      ← call stack        (gdb) print my_variable
```
For a graphical debugger: VS Code with the **Cortex-Debug** extension, or SEGGER **Ozone**.
Both load `zephyr.elf`. Ozone understands Zephyr threads natively.

**With CODEGRIP:** the CODEGRIP Suite includes `CodegripGdbServer`. A standard
`arm-zephyr-eabi-gdb` should be able to connect to it:
```bash
~/CODEGRIP/CODEGRIP_Suite/bin/CodegripGdbServer --mcu STM32F407VG --port 1234 &
~/zephyr-sdk-1.0.1/gnu/arm-zephyr-eabi/bin/arm-zephyr-eabi-gdb build/dbg/zephyr/zephyr.elf \
    -ex "target extended-remote :1234"
```
*(We haven't tested this combination yet. If it works for you, we can add a `west codegrip-debug` command.)*

> **Tip:** `CONFIG_DEBUG_OPTIMIZATIONS=y` (in lesson 09) builds with `-Og`, so variables
> aren't "optimized out" in the debugger. Remove it for release builds.

### 12.4 Tracing: watching the scheduler live

**SEGGER SystemView** shows a timeline of every thread switch, interrupt and kernel call.
It's the best way to *see* an RTOS working. It needs a J-Link:
```bash
west build -b mikroe_clicker_4_stm32f407vg samples/zephyr_tour -d build/trace -p -S rtt-tracing
west flash -d build/trace          # J-Link
```
Open SystemView → *Target → Start Recording* → device `STM32F407VG`, interface SWD, 4000 kHz.
You'll see the LED chaser thread wake every few ms, the idle thread in between, and each
button interrupt waking the worker thread.

```mermaid
gantt
    title What SystemView shows (illustration)
    dateFormat x
    axisFormat %L ms
    section ISR
    EXTI (button)  :crit, i1, 40, 41
    SysTick        :i2, 80, 81
    section button_worker (prio 5)
    handle press   :w1, 41, 43
    section led_chaser (prio 10)
    toggle LED     :c1, 0, 1
    toggle LED     :c2, 81, 82
    section idle
    sleeping (WFI) :d1, 1, 40
    sleeping (WFI) :d2, 43, 80
```

### 12.5 Exercises

1. Make `crash stack` happen, then increase `CONFIG_SHELL_STACK_SIZE`. Does it still crash? Why? (Hint: the recursion is infinite.)
2. Comment out `CONFIG_NULL_POINTER_EXCEPTION_DETECTION_MPU`, rebuild and run `crash null`. What value is printed? Compare it with the first word of `zephyr.bin`.
3. Use `addr2line` on the PC from `crash divzero`.

<details><summary>Solutions</summary>

1. It still crashes, just later. No stack is big enough for infinite recursion.
2. It prints the initial stack pointer, the first word of the vector table in flash (e.g. `0x200xxxxx`), because address 0 aliases flash on STM32. A silent bug that the MPU option turns into a clear crash.
</details>

---

## 13. Lesson 10: IPS Display 2 with Zephyr's own driver

> Solution: [`learn/10_zephyr_display`](../learn/10_zephyr_display)
> ⚠️ Builds cleanly but **hasn't been tested on hardware yet**. You're the first tester!

### 13.1 The idea

The IPS Display 2 click has an **ST7789V** controller, and Zephyr already has a driver for
it (`drivers/display/display_st7789v.c`). We don't write any driver code. We only
**describe the click in devicetree**, and Zephyr instantiates the driver, initialises the
display at boot, and gives us the generic **display API**.

This is the "Zephyr way" of supporting a click. Compare it with Lesson 11, which reuses
the mikroSDK library.

### 13.2 The overlay, piece by piece

```mermaid
flowchart TB
    subgraph DT["app.overlay"]
      MD["mipi_dbi_mikrobus1<br/>compatible = zephyr,mipi-dbi-spi<br/>spi-dev = &spi1<br/>dc-gpios = PD0 (mikroBUS INT)<br/>reset-gpios = PC15 (mikroBUS RST)"]
      ST["st7789v@0<br/>compatible = sitronix,st7789v<br/>width/height 240, panel registers..."]
      CS["&spi1 { cs-gpios = PA4 }<br/>(mikroBUS 1 CS)"]
      CH["chosen { zephyr,display = &ips_display }"]
      MD --> ST
    end
    ST -->|"driver"| D1["display_st7789v.c"]
    MD -->|"driver"| D2["mipi_dbi_spi.c<br/>(sends cmd/data, toggles D/C)"]
    D2 --> SPI["spi_stm32.c (spi1)"]
    APP["main.c:<br/>DEVICE_DT_GET(DT_CHOSEN(zephyr_display))<br/>display_write(...)"] --> D1 --> D2
```

- **MIPI DBI** is the standard way to talk to such displays: SPI plus a D/C (data/command)
  pin. Zephyr has a generic MIPI-DBI-over-SPI driver; the ST7789V driver sits on top of it.
- `reg = <0>` on the display = "chip select **#0** of `spi1`'s `cs-gpios` list" (PA4).
- The panel register values (`porch-param`, `pvgam-param`, `vcom`…) were taken from the
  mikroSDK click library's `ipsdisplay2_default_cfg()`. The meaning of each property is in
  `dts/bindings/display/sitronix,st7789v.yaml`.
- The **backlight** (mikroBUS AN = PC4) isn't part of the ST7789V, so it's a
  `backlight-gpios` property in `zephyr,user` that the app switches on.

### 13.3 The display API

```c
const struct device *display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
display_blanking_off(display);                         /* turn the picture on        */
display_write(display, x, y, &descriptor, pixel_buffer); /* write a rectangle of pixels */
display_get_capabilities(display, &caps);              /* resolution, pixel formats  */
```
The app fills the screen in **strips of 10 lines** (4.8 KB buffer). A full frame
(240×240×2 = 115 KB) wouldn't fit in the STM32's 128 KB RAM next to everything else.

### 13.4 Run it

Put the IPS Display 2 in **mikroBUS 1**, then:
```bash
west build -b mikroe_clicker_4_stm32f407vg learn/10_zephyr_display -d build/disp -p
west codegrip -d build/disp
```
Expected: red → green → blue → white → black, repeating. The log shows
`full-screen fill took N ms`. **Note N and compare it with Lesson 11.**

If the colours are wrong (e.g. red shows as blue), it's a byte-order or RGB/BGR setting.
Try `mdac = <0x08>;` (BGR) or remove the byte swap in `rgb565()`. That is exactly the kind
of investigation this lesson is about.

### 13.5 Going further

With the display in devicetree, Zephyr's graphics samples work too:
```bash
west build -b mikroe_clicker_4_stm32f407vg deps/zephyr/samples/drivers/display -d build/dispsample -p \
    -DDTC_OVERLAY_FILE=$PWD/learn/10_zephyr_display/app.overlay
```
**LVGL** (a full GUI library: buttons, charts, fonts) is a Zephyr module, so you could add it
to `west.yml` and run `samples/subsys/display/lvgl`.

---

## 14. Lesson 11: a MIKROE click library inside your own app

> Solution: [`learn/11_click_in_your_app`](../learn/11_click_in_your_app)

### 14.1 What's different from `samples/click_example`

`click_example` compiles the click's **own** `main.c` (a superloop). Here the click library
is just a library inside a **real multi-threaded Zephyr app**:

```mermaid
flowchart LR
    subgraph ZephyrApp["learn/11_click_in_your_app"]
      DT["display thread (prio 7)<br/>ipsdisplay2_init()<br/>ipsdisplay2_fill_screen()<br/>(mikroSDK API)"]
      LT["led thread (prio 5)<br/>gpio_pin_toggle_dt()<br/>(Zephyr API)"]
      BI["button ISR<br/>k_msgq_put(colour)"]
    end
    BI -->|color_q| DT
    DT --> MS["mikrosdk/ layer<br/>spi_master_write → spi_transceive<br/>Delay_ms → k_msleep"]
    MS --> ZD["Zephyr SPI + GPIO drivers"]
    LT --> ZD
```

`CMakeLists.txt`:
```cmake
mikrosdk_click(ipsdisplay2)        # fetch + compile the click library (no EXAMPLE → your main.c)
```
`prj.conf`:
```
CONFIG_MIKROSDK=y
```
And in C you use the click exactly as in NECTO:
```c
#include "board.h"
#include "ipsdisplay2.h"
...
ipsdisplay2_cfg_setup(&cfg);
IPSDISPLAY2_MAP_MIKROBUS(cfg, MIKROBUS_1);
ipsdisplay2_init(&disp, &cfg);
ipsdisplay2_default_cfg(&disp);
ipsdisplay2_fill_screen(&disp, color);
```

### 14.2 Run it and observe

```bash
west build -b mikroe_clicker_4_stm32f407vg learn/11_click_in_your_app -d build/mix -p
west codegrip -d build/mix
```
- The screen turns blue and shows "Zephyr + mikroSDK".
- **LED6 keeps blinking at 10 Hz all the time, even while the screen redraws.** In a NECTO
  superloop it would freeze during every redraw. This is the RTOS from [section 0.4](#04-what-an-rtos-gives-you-in-one-picture).
- T1/T2/T3 change the colour. The log prints how long each redraw took.

### 14.3 Exercises

1. Compare redraw times: Lesson 10 (Zephyr driver, 10-line strips) vs Lesson 11 (mikroSDK
   library). Which is faster, and why? *Hint: look at how `ipsdisplay2_fill_screen` sends
   pixels, and at the SPI speed each one uses (5 MHz in the click library vs 20 MHz in the overlay).*
2. Give the display thread a **higher** priority than the LED thread (e.g. 3). Does LED6
   still blink smoothly during redraws? Why or why not?
3. Add a second click library you own (e.g. a temperature sensor on mikroBUS 2) in a third thread.

<details><summary>Hints</summary>

2. The display thread spends most of a redraw *waiting for SPI transfers to finish*, and during those waits the LED thread can run. But if the SPI driver busy-polls instead, the LED thread starves. This is a good thing to look at with SystemView.
</details>

---

## 15. Where to go next

**Explore Zephyr's samples on your board.** Most just need `-b mikroe_clicker_4_stm32f407vg`:

| Sample | Teaches |
|---|---|
| `deps/zephyr/samples/basic/button` | buttons, the Zephyr way |
| `deps/zephyr/samples/philosophers` | classic scheduling/sync demo, nice in SystemView |
| `deps/zephyr/samples/synchronization` | two threads ping-ponging with semaphores |
| `deps/zephyr/samples/subsys/shell/shell_module` | a fuller shell example |
| `deps/zephyr/samples/drivers/adc/adc_dt` | ADC via devicetree (`io-channels`) |
| `deps/zephyr/samples/sensor/*` | the **sensor API**, the Zephyr equivalent of click libraries |

**Next topics** (in a sensible order):
1. **Sensor API + writing your own driver.** Turn a click into a real Zephyr driver with its own binding. This is the long-term "native Zephyr" path for MIKROE clicks.
2. **Shields:** Zephyr's name for add-on boards. A click could be a shield (`--shield ips_display_2_click`), so the overlay from Lesson 10 becomes reusable.
3. **Power management:** sleep modes, `pm_device`.
4. **USB** (CDC-ACM console on the Clicker's USB-C), **file systems**, **settings** (storing config in flash).
5. **Twister:** Zephyr's test runner, to build and test all of this automatically in CI.
6. **Bootloader (MCUboot) + firmware updates.**

**Resources:**
- Official docs: https://docs.zephyrproject.org/latest/ (start with *Getting Started*, *Application Development*, *Kernel Services*, *Devicetree Guide*)
- API reference: https://docs.zephyrproject.org/latest/doxygen/html/
- Zephyr Discord (very active and friendly): https://chat.zephyrproject.org
- Source code: when the docs are unclear, `deps/zephyr/samples` and `deps/zephyr/tests` show how every API is really used.

---

## Appendix A: cheat sheet

### west
```bash
west build -b <board> <app> -d <dir> -p          # pristine build
west build -d <dir>                              # incremental rebuild
west build ... -S rtt-console                    # add a snippet
west build ... -- -DEXTRA_CONF_FILE=debug.conf   # extra Kconfig fragment
west build ... -- -DDTC_OVERLAY_FILE=x.overlay   # use another overlay
west build -d <dir> -t menuconfig | guiconfig    # interactive Kconfig
west build -d <dir> -t rom_report | ram_report   # memory usage
west codegrip -d <dir>                           # flash with CODEGRIP (this repo)
west flash -d <dir>  /  west debug -d <dir>      # J-Link flash / debug
west rtt -d <dir>                                # RTT terminal (J-Link)
west boards | grep <x>                           # find a board
west update                                      # sync repos with west.yml
```

### Kernel API
```c
k_msleep(ms);  k_sleep(K_SECONDS(1));  k_usleep(us);  k_busy_wait(us);   /* last one burns CPU */
k_uptime_get();  k_cycle_get_32();  k_yield();

K_THREAD_DEFINE(name, stack, entry, p1, p2, p3, prio, 0, delay_ms);
K_SEM_DEFINE(s, initial, max);      k_sem_give(&s);    k_sem_take(&s, K_FOREVER);
K_MUTEX_DEFINE(m);                  k_mutex_lock(&m, K_FOREVER);  k_mutex_unlock(&m);
K_MSGQ_DEFINE(q, msg_size, depth, align);  k_msgq_put(&q, &msg, K_NO_WAIT);  k_msgq_get(&q, &msg, K_FOREVER);
K_TIMER_DEFINE(t, expiry_fn, stop_fn);     k_timer_start(&t, K_MSEC(100), K_MSEC(100));
K_WORK_DEFINE(w, handler);                 k_work_submit(&w);
K_WORK_DELAYABLE_DEFINE(dw, handler);      k_work_reschedule(&dw, K_MSEC(30));
```

### Devicetree macros
```c
DT_NODELABEL(spi1)        DT_ALIAS(led0)        DT_PATH(zephyr_user)        DT_CHOSEN(zephyr_console)
DT_PROP(node, prop)       DT_PROP_OR(node, prop, default)       DT_NODE_HAS_STATUS_OKAY(node)
DEVICE_DT_GET(node)       GPIO_DT_SPEC_GET(node, gpios)        DT_FOREACH_CHILD(node, fn)
```

### GPIO API (`_dt` variants take a `gpio_dt_spec`)
```c
gpio_is_ready_dt(&spec);   gpio_pin_configure_dt(&spec, GPIO_OUTPUT_INACTIVE | GPIO_INPUT ...);
gpio_pin_set_dt(&spec, 1); gpio_pin_get_dt(&spec);  gpio_pin_toggle_dt(&spec);
gpio_pin_interrupt_configure_dt(&spec, GPIO_INT_EDGE_TO_ACTIVE);
```

### mikroSDK → Zephyr translation (what our `mikrosdk/` layer does)
| mikroSDK | Zephyr |
|---|---|
| `digital_out_init/high/low` | `gpio_pin_configure` / `gpio_pin_set_raw` |
| `spi_master_open(sck=PA5)` | find `spi1` in the board map → `spi_transceive()` |
| `i2c_master_write_then_read` | `i2c_write_read()` |
| `uart_read` | ring buffer filled by `uart_irq_*` callback |
| `Delay_ms` / `Delay_us` | `k_msleep` / `k_busy_wait` |
| `log_printf` | `printk` |
| `board.h` + clock scheme | devicetree |

---

## Appendix B: troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| `west: unknown command "build"` | virtual env not active | `source .venv/bin/activate` |
| `'__device_dts_ord_NN' undeclared` or `undefined reference to '__device_dts_ord_NN'` | Your code uses a device whose **driver isn't enabled** (Kconfig) or whose node is `disabled` | Add `CONFIG_SPI=y` / `CONFIG_I2C=y`…, or set `status = "okay"` in an overlay |
| `error: Aborting due to Kconfig warnings` | A `prj.conf` value couldn't be applied (dependency, range, typo) | Read the `warning:` lines just above it |
| `devicetree error: ... not declared in 'properties:'` | Property not allowed by the binding | Check `dts/bindings/.../<compatible>.yaml` |
| `... was assigned the value 'y' but got the value 'n'` | Unmet Kconfig dependency | The message lists the unsatisfied dependencies; or `menuconfig` → find it → `?` |
| `undefined reference to gpio_...` etc. | Subsystem not enabled | `CONFIG_GPIO=y` |
| `'DT_N_..._P_xxx' undeclared` | Property doesn't exist on that node, or a typo (`-` vs `_`) | Look in `build/.../zephyr.dts` |
| No console output at all | USB UART click not in **mikroBUS 4**, wrong port, or wrong baud | Check `zephyr,console` in `zephyr.dts`; use 115200 |
| Garbage on console | baud mismatch | terminal = `current-speed` of the console UART |
| `west codegrip`: `Connecting to target failed` | CODEGRIP set to **External** target, or board not powered | Switch to the on-board target in CODEGRIP Suite; power-cycle |
| Board resets in a loop | crash with `RESET_ON_FATAL_ERROR` | Build with `CONFIG_RESET_ON_FATAL_ERROR=n` and read the fault |
| Thread "does nothing" | starved by a busy higher-priority thread | Use `kernel thread list`; never busy-wait |
| Changes to `prj.conf` have no effect | wrong build folder, or overridden by a later fragment | Check `build/.../zephyr/.config` |

---

## Appendix C: glossary

| Term | Meaning |
|---|---|
| **west** | Zephyr's meta-tool (repos + build/flash/debug commands) |
| **manifest** | `west.yml`, the list of repos and versions |
| **module** | an external repo that plugs into the Zephyr build (`zephyr/module.yml`). hal_stm32 is one, and so is this repo. |
| **board** | Devicetree + Kconfig + metadata describing a PCB (`-b ...`) |
| **SoC** | System-on-Chip, the MCU (STM32F407) |
| **devicetree (DT)** | Data structure describing hardware; compiled into C macros |
| **binding** | YAML schema for a devicetree `compatible` |
| **overlay** | `.overlay` file that adds to or changes the devicetree for one app |
| **node label** | `led_1:` handle → `DT_NODELABEL(led_1)` |
| **alias** | Portable name (`led0`) → `DT_ALIAS(led0)` |
| **chosen** | System roles (`zephyr,console`, `zephyr,display`) → `DT_CHOSEN(...)` |
| **pinctrl** | Pin multiplexing configuration |
| **Kconfig** | Configuration system for software features (`CONFIG_...`) |
| **prj.conf** | The app's Kconfig settings |
| **defconfig** | The board's default Kconfig settings |
| **snippet** | Reusable bundle of Kconfig + devicetree changes (`-S name`) |
| **struct device** | Runtime object for one driver instance |
| **init level** | When a driver/SYS_INIT runs: PRE_KERNEL_1/2, POST_KERNEL, APPLICATION |
| **thread** | Independent flow of execution with its own stack and priority |
| **ISR** | Interrupt service routine; runs in interrupt context |
| **work queue** | A thread that runs queued jobs (`k_work`); the system one is `sysworkq` |
| **tick** | Kernel time unit (0.1 ms here) |
| **tickless** | The kernel only wakes up when a timeout is due |
| **RTT** | SEGGER Real-Time Transfer: fast I/O through the debug probe |
| **SystemView** | SEGGER tool that visualises the RTOS timeline |
| **MIPI DBI** | Standard display bus (SPI + D/C pin) |
