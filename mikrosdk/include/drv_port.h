/*
 * mikroSDK 2.0 Port driver API on Zephyr's gpio_port functions. Port names are the board's
 * GPIO_PORT_x (mikrosdk_pins.h): the index of the GPIO controller in MIKROSDK_GPIO_PORTS().
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef _DRV_PORT_H_
#define _DRV_PORT_H_

#include "drv_name.h"
#include "hal_gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	PORT_SUCCESS = 0,
	PORT_ERROR = (-1)
} port_err_t;

typedef enum {
	PIN_DIRECTION_DIGITAL_INPUT = 0,
	PIN_DIRECTION_DIGITAL_OUTPUT = 1
} pin_direction_t;

typedef struct {
	hal_gpio_port_t port;   /* Zephyr GPIO controller and the pins port_init() was given */
	port_name_t name;
} port_t;

err_t       port_init(port_t *port, port_name_t name, port_size_t mask, pin_direction_t direction);
err_t       port_write(port_t *port, port_size_t value);
port_size_t port_read_input(port_t *port);
port_size_t port_read_output(port_t *port);

#define port_read port_read_output

#ifdef __cplusplus
}
#endif
#endif /* _DRV_PORT_H_ */
