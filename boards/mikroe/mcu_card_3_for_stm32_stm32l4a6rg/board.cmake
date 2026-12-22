# SPDX-License-Identifier: Apache-2.0
# Flash/debug runners. Default is the first one included (J-Link).
#   west flash                     -> SEGGER J-Link (SWD)
#   west flash -r openocd          -> any OpenOCD-supported probe
#   west flash -r stm32cubeprogrammer
#   west codegrip                  -> on-board CODEGRIP
board_runner_args(jlink "--device=STM32L4A6RG" "--speed=4000")
board_runner_args(openocd --cmd-pre-init "source [find target/stm32l4x.cfg]")
board_runner_args(stm32cubeprogrammer "--port=swd" "--reset-mode=hw")

include(${ZEPHYR_BASE}/boards/common/jlink.board.cmake)
include(${ZEPHYR_BASE}/boards/common/openocd.board.cmake)
include(${ZEPHYR_BASE}/boards/common/stm32cubeprogrammer.board.cmake)
