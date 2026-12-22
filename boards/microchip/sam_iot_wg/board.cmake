# SPDX-License-Identifier: Apache-2.0
# Flash/debug runners; west codegrip works as well.
board_runner_args(jlink "--device=ATSAMD21G18A")
include(${ZEPHYR_BASE}/boards/common/jlink.board.cmake)
