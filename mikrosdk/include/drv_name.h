/* mikroSDK 2.0 drv_name.h for Zephyr. SPDX-License-Identifier: Apache-2.0 */
#ifndef _DRV_NAME_H_
#define _DRV_NAME_H_

#include "mikrosdk_types.h"

typedef enum {
	GPIO_DIGITAL_INPUT = 0,
	GPIO_DIGITAL_OUTPUT = 1
} gpio_direction_t;

typedef hal_pin_name_t  pin_name_t;
typedef hal_port_name_t port_name_t;
typedef hal_port_size_t port_size_t;

#endif /* _DRV_NAME_H_ */
