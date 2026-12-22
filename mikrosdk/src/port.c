/*
 * mikroSDK port on Zephyr's gpio_port API. SPDX-License-Identifier: Apache-2.0
 *
 * mikroSDK writes and reads the whole port register. Here writes and reads are limited to the
 * pins port_init() configured, because Zephyr drivers own the other pins of the port.
 */
#include <zephyr/drivers/gpio.h>
#include "drv_port.h"
#include "mikrosdk_internal.h"

err_t port_init(port_t *port, port_name_t name, port_size_t mask, pin_direction_t direction)
{
	const struct device *dev;
	uint8_t pin;

	if (port == NULL) {
		return PORT_ERROR;
	}
	port->name = name;
	port->port.base = NULL;
	port->port.mask = 0;
	if (name == HAL_PORT_NC || (direction != PIN_DIRECTION_DIGITAL_INPUT &&
				    direction != PIN_DIRECTION_DIGITAL_OUTPUT) ||
	    mikrosdk_pin_resolve(MIKROSDK_PIN(name, 0), &dev, &pin) != 0) {
		return PORT_ERROR;
	}
	for (pin = 0; pin < 32; pin++) {
		if ((mask & BIT(pin)) &&
		    gpio_pin_configure(dev, pin, direction == PIN_DIRECTION_DIGITAL_OUTPUT
							 ? GPIO_OUTPUT_LOW : GPIO_INPUT) != 0) {
			return PORT_ERROR;
		}
	}
	port->port.base = dev;
	port->port.mask = mask;
	return PORT_SUCCESS;
}

err_t port_write(port_t *port, port_size_t value)
{
	if (port->port.base == NULL) {
		return PORT_ERROR;
	}
	return gpio_port_set_masked_raw(port->port.base, port->port.mask, value) ? PORT_ERROR
										 : PORT_SUCCESS;
}

port_size_t port_read_input(port_t *port)
{
	gpio_port_value_t value;

	if (port->port.base == NULL || gpio_port_get_raw(port->port.base, &value) != 0) {
		return 0;
	}
	return value & port->port.mask;
}

/* The level on the pins: Zephyr has no call for the output latch. */
port_size_t port_read_output(port_t *port) { return port_read_input(port); }
