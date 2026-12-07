/* Pin name -> Zephyr GPIO resolution. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/util.h>
#include "mikrosdk_internal.h"

#define PORT_DEV(label) \
	COND_CODE_1(DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(label)), \
		    (DEVICE_DT_GET(DT_NODELABEL(label))), (NULL))

/* Port index order matches GPIO_PORT_A..K in pin_names.h (STM32 naming). */
static const struct device *const ports[] = {
	PORT_DEV(gpioa), PORT_DEV(gpiob), PORT_DEV(gpioc), PORT_DEV(gpiod),
	PORT_DEV(gpioe), PORT_DEV(gpiof), PORT_DEV(gpiog), PORT_DEV(gpioh),
	PORT_DEV(gpioi), PORT_DEV(gpioj), PORT_DEV(gpiok),
};

/* Which pins mikrosdk_pin_drive() has configured as outputs already. */
static uint16_t driven[ARRAY_SIZE(ports)];

int mikrosdk_pin_resolve(pin_name_t name, const struct device **port, uint8_t *pin)
{
	uint8_t idx = MIKROSDK_PIN_PORT(name);

	if (name == HAL_PIN_NC || idx >= ARRAY_SIZE(ports) || ports[idx] == NULL ||
	    !device_is_ready(ports[idx])) {
		return -ENODEV;
	}
	*port = ports[idx];
	*pin = MIKROSDK_PIN_NUM(name);
	return 0;
}

void mikrosdk_pin_drive(pin_name_t name, int level)
{
	const struct device *port;
	uint8_t pin;

	if (mikrosdk_pin_resolve(name, &port, &pin) != 0) {
		return;
	}
	uint8_t idx = MIKROSDK_PIN_PORT(name);

	if (!(driven[idx] & BIT(pin))) {
		gpio_pin_configure(port, pin, level ? GPIO_OUTPUT_HIGH : GPIO_OUTPUT_LOW);
		driven[idx] |= BIT(pin);
	} else {
		gpio_pin_set_raw(port, pin, level);
	}
}

const struct device *mikrosdk_map_lookup(const struct mikrosdk_dev_map *map, size_t n,
					 pin_name_t key)
{
	for (size_t i = 0; i < n; i++) {
		if (map[i].key == key && device_is_ready(map[i].dev)) {
			return map[i].dev;
		}
	}
	return NULL;
}
