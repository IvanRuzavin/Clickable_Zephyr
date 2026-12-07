/* mikroSDK digital_in / digital_out on Zephyr GPIO. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/drivers/gpio.h>
#include "drv_digital_out.h"
#include "drv_digital_in.h"
#include "mikrosdk_internal.h"

err_t digital_out_init(digital_out_t *out, pin_name_t name)
{
	out->name = name;
	if (mikrosdk_pin_resolve(name, &out->port, &out->pin) != 0 ||
	    gpio_pin_configure(out->port, out->pin, GPIO_OUTPUT_LOW) != 0) {
		out->port = NULL;
		return DIGITAL_OUT_UNSUPPORTED_PIN;
	}
	return DIGITAL_OUT_SUCCESS;
}

err_t digital_out_write(digital_out_t *out, uint8_t value)
{
	if (out->port == NULL) {
		return DIGITAL_OUT_UNSUPPORTED_PIN;
	}
	return gpio_pin_set_raw(out->port, out->pin, value ? 1 : 0) ? DIGITAL_OUT_UNSUPPORTED_PIN
								     : DIGITAL_OUT_SUCCESS;
}

err_t digital_out_high(digital_out_t *out) { return digital_out_write(out, 1); }
err_t digital_out_low(digital_out_t *out) { return digital_out_write(out, 0); }

err_t digital_out_toggle(digital_out_t *out)
{
	if (out->port == NULL) {
		return DIGITAL_OUT_UNSUPPORTED_PIN;
	}
	return gpio_pin_toggle(out->port, out->pin) ? DIGITAL_OUT_UNSUPPORTED_PIN
						    : DIGITAL_OUT_SUCCESS;
}

uint8_t digital_out_read(digital_out_t *out)
{
	gpio_port_value_t v;

	if (out->port == NULL || gpio_port_get_raw(out->port, &v) != 0) {
		return 0;
	}
	return (v >> out->pin) & 1U;
}

static err_t digital_in_init_flags(digital_in_t *in, pin_name_t name, gpio_flags_t flags)
{
	in->name = name;
	if (mikrosdk_pin_resolve(name, &in->port, &in->pin) != 0 ||
	    gpio_pin_configure(in->port, in->pin, GPIO_INPUT | flags) != 0) {
		in->port = NULL;
		return DIGITAL_IN_UNSUPPORTED_PIN;
	}
	return DIGITAL_IN_SUCCESS;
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

uint8_t digital_in_read(digital_in_t *in)
{
	if (in->port == NULL) {
		return 0;
	}
	return gpio_pin_get_raw(in->port, in->pin) > 0 ? 1 : 0;
}
