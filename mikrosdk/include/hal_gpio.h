/*
 * The pin object of mikroSDK's hal_gpio.h on Zephyr GPIO. Click examples that bit-bang fast
 * protocols (RGB LEDs) pass `&out.pin` of a digital_out_t to these functions.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef _HAL_GPIO_H_
#define _HAL_GPIO_H_

#include "mikrosdk_types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct device;

typedef struct {
	const struct device *base;  /* Zephyr GPIO controller; NULL until initialised */
	uint32_t mask;              /* bit(s) on that controller */
} hal_gpio_t;

typedef hal_gpio_t hal_gpio_pin_t;
typedef hal_gpio_t hal_gpio_port_t;

uint8_t hal_gpio_read_pin_input(hal_gpio_pin_t *pin);
uint8_t hal_gpio_read_pin_output(hal_gpio_pin_t *pin);
void    hal_gpio_write_pin_output(hal_gpio_pin_t *pin, uint8_t value);
void    hal_gpio_toggle_pin_output(hal_gpio_pin_t *pin);
void    hal_gpio_set_pin_output(hal_gpio_pin_t *pin);
void    hal_gpio_clear_pin_output(hal_gpio_pin_t *pin);

/* mikroSDK's low level layer has the same functions; here both are Zephyr GPIO calls. */
typedef hal_gpio_pin_t hal_ll_gpio_pin_t;
#define hal_ll_gpio_read_pin_input    hal_gpio_read_pin_input
#define hal_ll_gpio_read_pin_output   hal_gpio_read_pin_output
#define hal_ll_gpio_write_pin_output  hal_gpio_write_pin_output
#define hal_ll_gpio_toggle_pin_output hal_gpio_toggle_pin_output
#define hal_ll_gpio_set_pin_output    hal_gpio_set_pin_output
#define hal_ll_gpio_clear_pin_output  hal_gpio_clear_pin_output

#ifdef __cplusplus
}
#endif
#endif /* _HAL_GPIO_H_ */
