/* mikroSDK 2.0 Digital Input driver API, implemented on Zephyr GPIO. SPDX-License-Identifier: Apache-2.0 */
#ifndef _DRV_DIGITAL_IN_H_
#define _DRV_DIGITAL_IN_H_

#include "drv_name.h"
#include "hal_gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	DIGITAL_IN_SUCCESS = 0,
	DIGITAL_IN_UNSUPPORTED_PIN = (-1)
} digital_in_err_t;

typedef struct {
	hal_gpio_pin_t pin;
	pin_name_t name;
} digital_in_t;

err_t   digital_in_init(digital_in_t *in, pin_name_t name);
err_t   digital_in_pull_up_init(digital_in_t *in, pin_name_t name);
err_t   digital_in_pull_down_init(digital_in_t *in, pin_name_t name);
uint8_t digital_in_read(digital_in_t *in);

#ifdef __cplusplus
}
#endif
#endif /* _DRV_DIGITAL_IN_H_ */
