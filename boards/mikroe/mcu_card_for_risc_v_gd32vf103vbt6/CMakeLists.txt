# SPDX-License-Identifier: Apache-2.0
zephyr_library()
zephyr_library_sources(clock.c)
zephyr_ld_options(-Wl,--wrap=SystemInit)
