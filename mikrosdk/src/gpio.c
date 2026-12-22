/* mikroSDK digital_in / digital_out on Zephyr GPIO. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/drivers/gpio.h>
#include "drv_digital_out.h"
#include "drv_digital_in.h"
#include "mikrosdk_internal.h"

/* Resolve and configure a pin; pin->base stays NULL when the board has no such pin. */
static int pin_configure(hal_gpio_pin_t *pin, pin_name_t name, gpio_flags_t flags)
{
	const struct device *port;
	uint8_t num;

	pin->base = NULL;
	pin->mask = 0;
	if (mikrosdk_pin_resolve(name, &port, &num) != 0 ||
	    gpio_pin_configure(port, num, flags) != 0) {
		return -EINVAL;
	}
	pin->base = port;
	pin->mask = BIT(num);
	return 0;
}

void hal_gpio_set_pin_output(hal_gpio_pin_t *pin)
{
	if (pin->base != NULL) {
		gpio_port_set_bits_raw(pin->base, pin->mask);
	}
}

void hal_gpio_clear_pin_output(hal_gpio_pin_t *pin)
{
	if (pin->base != NULL) {
		gpio_port_clear_bits_raw(pin->base, pin->mask);
	}
}

void hal_gpio_toggle_pin_output(hal_gpio_pin_t *pin)
{
	if (pin->base != NULL) {
		gpio_port_toggle_bits(pin->base, pin->mask);
	}
}

void hal_gpio_write_pin_output(hal_gpio_pin_t *pin, uint8_t value)
{
	if (value) {
		hal_gpio_set_pin_output(pin);
	} else {
		hal_gpio_clear_pin_output(pin);
	}
}

/* Zephyr has no "read back the output latch": both reads return the level on the pin. */
uint8_t hal_gpio_read_pin_input(hal_gpio_pin_t *pin)
{
	gpio_port_value_t v;

	if (pin->base == NULL || gpio_port_get_raw(pin->base, &v) != 0) {
		return 0;
	}
	return (v & pin->mask) ? 1 : 0;
}

uint8_t hal_gpio_read_pin_output(hal_gpio_pin_t *pin) { return hal_gpio_read_pin_input(pin); }

err_t digital_out_init(digital_out_t *out, pin_name_t name)
{
	out->name = name;
	return pin_configure(&out->pin, name, GPIO_OUTPUT_LOW) ? DIGITAL_OUT_UNSUPPORTED_PIN
							       : DIGITAL_OUT_SUCCESS;
}

err_t digital_out_write(digital_out_t *out, uint8_t value)
{
	if (out->pin.base == NULL) {
		return DIGITAL_OUT_UNSUPPORTED_PIN;
	}
	return (value ? gpio_port_set_bits_raw(out->pin.base, out->pin.mask)
		      : gpio_port_clear_bits_raw(out->pin.base, out->pin.mask))
		       ? DIGITAL_OUT_UNSUPPORTED_PIN : DIGITAL_OUT_SUCCESS;
}

err_t digital_out_high(digital_out_t *out) { return digital_out_write(out, 1); }
err_t digital_out_low(digital_out_t *out) { return digital_out_write(out, 0); }

err_t digital_out_toggle(digital_out_t *out)
{
	if (out->pin.base == NULL) {
		return DIGITAL_OUT_UNSUPPORTED_PIN;
	}
	return gpio_port_toggle_bits(out->pin.base, out->pin.mask) ? DIGITAL_OUT_UNSUPPORTED_PIN
								   : DIGITAL_OUT_SUCCESS;
}

uint8_t digital_out_read(digital_out_t *out) { return hal_gpio_read_pin_output(&out->pin); }

static err_t digital_in_init_flags(digital_in_t *in, pin_name_t name, gpio_flags_t flags)
{
	in->name = name;
	return pin_configure(&in->pin, name, GPIO_INPUT | flags) ? DIGITAL_IN_UNSUPPORTED_PIN
								 : DIGITAL_IN_SUCCESS;
}

err_t digital_in_init(digital_in_t *in, pin_name_t name)
{
	return digital_in_init_flags(in, name, 0);
}

err_t digital_in_pull_up_init(digital_in_t *in, pin_name_t name)
{
	return digital_in_init_flags(in, name, GPIO_PULL_UP);
}

err_t digital_in_pull_down_init(digital_in_t *in, pin_name_t name)
{
	return digital_in_init_flags(in, name, GPIO_PULL_DOWN);
}

uint8_t digital_in_read(digital_in_t *in) { return hal_gpio_read_pin_input(&in->pin); }
