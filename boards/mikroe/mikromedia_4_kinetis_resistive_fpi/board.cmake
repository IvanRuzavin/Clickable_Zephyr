# SPDX-License-Identifier: Apache-2.0
# Flash/debug runners; west codegrip works as well.
board_runner_args(jlink "--device=MK66FX1M0xxx18")
include(${ZEPHYR_BASE}/boards/common/jlink.board.cmake)
