# SPDX-License-Identifier: Apache-2.0
set(MIKROSDK_BOARD_DIR ${CMAKE_CURRENT_LIST_DIR}/boards/${BOARD})
# mikrosdk_pins.h is the board's; with a click shield, or the board an MCU card is
# plugged into, the sockets are the shield's.
set(MIKROSDK_MAP_DIR ${MIKROSDK_BOARD_DIR})
string(REPLACE " " ";" MIKROSDK_SHIELDS "${SHIELD}")
foreach(shield IN LISTS MIKROSDK_SHIELDS)
  if(EXISTS ${MIKROSDK_BOARD_DIR}/shields/${shield}/board.h)
    set(MIKROSDK_MAP_DIR ${MIKROSDK_BOARD_DIR}/shields/${shield})
  elseif(EXISTS ${CMAKE_CURRENT_LIST_DIR}/../boards/shields/${shield}/shield.yml)
    message(FATAL_ERROR "mikroSDK layer: '${shield}' is not supported on '${BOARD}'.")
  endif()
endforeach()
if(NOT EXISTS ${MIKROSDK_MAP_DIR}/board.h)
  file(GLOB MIKROSDK_FITTING RELATIVE ${MIKROSDK_BOARD_DIR}/shields ${MIKROSDK_BOARD_DIR}/shields/*)
  if(MIKROSDK_FITTING)
    list(JOIN MIKROSDK_FITTING "\n  " MIKROSDK_FITTING)
    message(FATAL_ERROR
      "mikroSDK layer: '${BOARD}' has no mikroBUS socket of its own.\n"
      "Choose the click shield on it, or the board an MCU card is plugged into, with\n"
      "west build --shield <name> (or -DSHIELD=<name>):\n"
      "  ${MIKROSDK_FITTING}")
  endif()
  message(FATAL_ERROR
    "mikroSDK layer: no board mapping for '${BOARD}'.\n"
    "Add mikrosdk/boards/${BOARD}/board.h and mikrosdk_board_map.h.")
endif()

zephyr_include_directories(include ${MIKROSDK_MAP_DIR} ${MIKROSDK_BOARD_DIR})
# Makes click headers pull in delays.h exactly like NECTO core packages do.
zephyr_compile_definitions(MikroCCoreVersion=1)
# conversions.h: full set of 32-bit conversions, as mikroSDK builds it for 32-bit MCUs.
zephyr_compile_definitions(__CONVERSIONS_CHIPS_16BIT_32BIT__ __CONVERSIONS_SET__)

zephyr_library_named(mikrosdk)
zephyr_library_sources(src/pins.c src/gpio.c src/port.c src/one_wire.c src/delays.c src/log.c src/conversions.c)
zephyr_library_sources_ifdef(CONFIG_MIKROSDK_SPI  src/spi.c)
zephyr_library_sources_ifdef(CONFIG_MIKROSDK_I2C  src/i2c.c)
zephyr_library_sources_ifdef(CONFIG_MIKROSDK_UART src/uart.c)
zephyr_library_sources_ifdef(CONFIG_MIKROSDK_ADC  src/adc.c)
zephyr_library_sources_ifdef(CONFIG_MIKROSDK_PWM  src/pwm.c)
zephyr_library_sources_ifdef(CONFIG_MIKROSDK_CAN  src/can.c src/can_zephyr.c)
# mikroSDK's own conversions.c, as NECTO ships it: GCC 14's stricter checks stay warnings.
set_source_files_properties(src/conversions.c PROPERTIES COMPILE_OPTIONS
  "-Wno-incompatible-pointer-types;-Wno-int-conversion;-Wno-unused-variable;-Wno-maybe-uninitialized;-Wno-double-promotion")
