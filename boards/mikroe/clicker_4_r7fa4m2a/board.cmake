# SPDX-License-Identifier: Apache-2.0
# Flash/debug runners; west codegrip works as well.
board_runner_args(jlink "--device=R7FA4M2AD")
board_runner_args(pyocd "--target=R7FA4M2AD")
include(${ZEPHYR_BASE}/boards/common/jlink.board.cmake)
include(${ZEPHYR_BASE}/boards/common/pyocd.board.cmake)
