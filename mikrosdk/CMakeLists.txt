# SPDX-License-Identifier: Apache-2.0
set(MIKROSDK_BOARD_DIR ${CMAKE_CURRENT_LIST_DIR}/boards/${BOARD})
if(NOT EXISTS ${MIKROSDK_BOARD_DIR}/board.h)
  message(FATAL_ERROR
    "mikroSDK layer: no board mapping for '${BOARD}'.\n"
    "Add mikrosdk/boards/${BOARD}/board.h and mikrosdk_board_map.h.")
endif()

zephyr_include_directories(include ${MIKROSDK_BOARD_DIR})
# Makes click headers pull in delays.h exactly like NECTO core packages do.
zephyr_compile_definitions(MikroCCoreVersion=1)

zephyr_library_named(mikrosdk)
zephyr_library_sources(src/pins.c src/gpio.c src/delays.c src/log.c)
zephyr_library_sources_ifdef(CONFIG_MIKROSDK_SPI  src/spi.c)
zephyr_library_sources_ifdef(CONFIG_MIKROSDK_I2C  src/i2c.c)
zephyr_library_sources_ifdef(CONFIG_MIKROSDK_UART src/uart.c)
zephyr_library_sources_ifdef(CONFIG_MIKROSDK_ADC  src/adc.c)
