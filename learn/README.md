# Course solutions

Finished code for every lesson of [docs/LEARN_ZEPHYR.md](../docs/LEARN_ZEPHYR.md).
Try to write each lesson yourself in `my_apps/` first, and use these when you're stuck.

| Folder | Lesson | Hardware |
|---|---|---|
| `01_blinky` | First app | – |
| `02_devicetree` | Devicetree, overlays, DT macros | – |
| `03_kconfig` | Kconfig, app-specific options | – |
| `04_threads` | Threads, priorities, starvation | – |
| `05_interrupts` | GPIO interrupts, work queue | – |
| `06_sync` | Message queue, semaphore, mutex | – |
| `07_timers` | k_timer, debouncing, cycles | – |
| `08_logging_shell` | Logging, shell, custom commands | – |
| `09_debugging` | Crashes on purpose, fault analysis | – |
| `10_zephyr_display` | IPS Display 2 with Zephyr's ST7789V driver | IPS Display 2 Click, mikroBUS 1 |
| `11_click_in_your_app` | mikroSDK click library inside a threaded app | IPS Display 2 Click, mikroBUS 1 |

All lessons use the USB UART click in **mikroBUS 4** as the console.

```bash
west build -b mikroe_clicker_4_stm32f407vg learn/01_blinky -d build/l01 -p
west codegrip -d build/l01
```
