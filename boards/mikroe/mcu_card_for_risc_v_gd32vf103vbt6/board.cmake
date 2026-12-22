# SPDX-License-Identifier: Apache-2.0
# Flash/debug runners; west codegrip works as well.
board_runner_args(jlink "--device=GD32VF103VBT6" "--iface=jtag" "--tool-opt=-JTAGConf -1,-1")
include(${ZEPHYR_BASE}/boards/common/jlink.board.cmake)
