# SPDX-License-Identifier: Apache-2.0
# Top-level CMake for the clickable_zephyr Zephyr module.
set(CLICKABLE_ZEPHYR_ROOT ${CMAKE_CURRENT_LIST_DIR} CACHE INTERNAL "")
include(${CMAKE_CURRENT_LIST_DIR}/mikrosdk/cmake/mikrosdk_click.cmake)
add_subdirectory_ifdef(CONFIG_MIKROSDK mikrosdk)
