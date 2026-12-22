/*
 * mikroSDK 2.0 base types, re-implemented for Zephyr.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef _MIKROSDK_TYPES_H_
#define _MIKROSDK_TYPES_H_

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>  /* mikroSDK headers pull this in transitively; clicks rely on it */

typedef int32_t   err_t;
typedef uintptr_t handle_t;

typedef uint16_t hal_pin_name_t;
typedef uint8_t  hal_port_name_t;
typedef uint32_t hal_port_size_t;  /* wide enough for every vendor's ports */

/* From mikroSDK hal_target.h; a few click libraries compare against these. */
typedef enum {
	ACQUIRE_SUCCESS = 0,
	ACQUIRE_INIT,
	ACQUIRE_FAIL = (-1)
} acquire_t;

#define HAL_PIN_NC  ((hal_pin_name_t)0xFFFF)
#define HAL_PORT_NC ((hal_port_name_t)0xFF)

/* Pin encoding used by every board: port_index * 32 + pin. The port index is the
 * position of the GPIO controller in the board's MIKROSDK_GPIO_PORTS() list. */
#define MIKROSDK_PIN(_port, _pin) ((hal_pin_name_t)((_port) * 32U + (_pin)))
#define MIKROSDK_PIN_PORT(_pin)   ((uint8_t)((_pin) / 32U))
#define MIKROSDK_PIN_NUM(_pin)    ((uint8_t)((_pin) % 32U))

#include "pin_names.h"

#endif /* _MIKROSDK_TYPES_H_ */
