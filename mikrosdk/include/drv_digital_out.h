/* mikroSDK 2.0 Digital Output driver API, implemented on Zephyr GPIO. SPDX-License-Identifier: Apache-2.0 */
#ifndef _DRV_DIGITAL_OUT_H_
#define _DRV_DIGITAL_OUT_H_

#include "drv_name.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	DIGITAL_OUT_SUCCESS = 0,
	DIGITAL_OUT_UNSUPPORTED_PIN = (-1)
} digital_out_err_t;

typedef struct {
	pin_name_t name;              /* mikroSDK pin name */
	const struct device *port;    /* Zephyr GPIO controller */
	uint8_t pin;                  /* pin number on that controller */
} digital_out_t;

err_t   digital_out_init(digital_out_t *out, pin_name_t name);
err_t   digital_out_high(digital_out_t *out);
err_t   digital_out_low(digital_out_t *out);
err_t   digital_out_toggle(digital_out_t *out);
err_t   digital_out_write(digital_out_t *out, uint8_t value);
uint8_t digital_out_read(digital_out_t *out);

#ifdef __cplusplus
}
#endif
#endif /* _DRV_DIGITAL_OUT_H_ */
