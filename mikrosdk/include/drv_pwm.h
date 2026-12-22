/* mikroSDK 2.0 PWM driver API, implemented on Zephyr PWM. SPDX-License-Identifier: Apache-2.0 */
#ifndef _DRV_PWM_H_
#define _DRV_PWM_H_

#include "drv_name.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	PWM_SUCCESS = 0,
	PWM_ERROR = (-1)
} pwm_err_t;

typedef struct {
	pin_name_t pin;     /* PWM pin (mikroBUS PWM). */
	uint32_t freq_hz;   /* PWM frequency in Hz. */
} pwm_config_t;

typedef struct {
	handle_t handle;      /* -> board PWM map entry */
	pwm_config_t config;
} pwm_t;

void  pwm_configure_default(pwm_config_t *config);
err_t pwm_open(pwm_t *obj, pwm_config_t *config);
err_t pwm_set_freq(pwm_t *obj, uint32_t freq_hz);
err_t pwm_start(pwm_t *obj);
err_t pwm_set_duty(pwm_t *obj, float duty_ratio);
err_t pwm_stop(pwm_t *obj);
err_t pwm_close(pwm_t *obj);

#ifdef __cplusplus
}
#endif
#endif /* _DRV_PWM_H_ */
