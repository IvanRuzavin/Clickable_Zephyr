/* Internal helpers shared by the mikroSDK compatibility drivers. SPDX-License-Identifier: Apache-2.0 */
#ifndef _MIKROSDK_INTERNAL_H_
#define _MIKROSDK_INTERNAL_H_

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include "drv_name.h"
#include "mikrosdk_board_map.h"

/* Resolve a mikroSDK pin name to a Zephyr GPIO controller + pin. */
int mikrosdk_pin_resolve(pin_name_t name, const struct device **port, uint8_t *pin);

/* Drive a pin as output (configures it on first use). Used for SPI chip selects. */
void mikrosdk_pin_drive(pin_name_t name, int level);

/* Expands a board map into a { key pin, device } lookup table. */
struct mikrosdk_dev_map {
	pin_name_t key;
	const struct device *dev;
};

#define MIKROSDK_MAP_ENTRY(_pin, _label, ...) { (_pin), DEVICE_DT_GET(DT_NODELABEL(_label)) },

const struct device *mikrosdk_map_lookup(const struct mikrosdk_dev_map *map, size_t n,
					 pin_name_t key);

#ifdef CONFIG_MIKROSDK_UART
#include "drv_uart.h"
/* uart_open on a given Zephyr UART (the log uses the console's); configure = apply line settings. */
err_t mikrosdk_uart_open_device(uart_t *obj, uart_config_t *config, const struct device *dev,
				bool configure);
#endif

#endif
