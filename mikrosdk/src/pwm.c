/*
 * mikroSDK pwm on Zephyr PWM. SPDX-License-Identifier: Apache-2.0
 *
 * The board map says which PWM controller and channel drive a pin:
 *   MIKROSDK_PWM_MAP(X)  X(<pin>, <pwm node label>, <channel>, <index in pinctrl-0>)
 * The pwm node's pinctrl routes the pin to the timer. A Click may have used the same pin as
 * GPIO before, so pwm_open routes it to the timer again: only this pin, because sockets that
 * share the timer may use theirs as GPIO. Channels of one timer share its frequency.
 *
 * mikroSDK keeps per object: frequency, duty and whether it runs. Zephyr sets period and
 * pulse together, so every change writes both; a stopped output has a pulse of 0.
 */
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/init.h>
#ifdef CONFIG_PINCTRL_SILABS_DBUS
#include <sl_hal_gpio.h>
#endif
#include "drv_pwm.h"
#include "mikrosdk_internal.h"

#ifndef MIKROSDK_PWM_MAP
#define MIKROSDK_PWM_MAP(X)
#endif

struct pwm_entry {
	pin_name_t pin;
	const struct device *dev;
	uint32_t channel;
	int (*route)(void);
#ifdef CONFIG_PINCTRL_SILABS_DBUS
	int (*unroute)(void);
#endif
};

/*
 * One function per entry that applies the pin's element of the pwm node's pinctrl-0.
 * Z_PINCTRL_STATE_PINS_INIT is what PINCTRL_DT_DEFINE uses; the public wrapper for it needs
 * CONFIG_PINCTRL_DYNAMIC.
 */
#define PWM_ROUTE_FN(_pin, _label, _ch, _idx)                                               \
	static int pwm_route_##_label##_##_ch(void)                                        \
	{                                                                                  \
		static const pinctrl_soc_pin_t pins[] =                                    \
			Z_PINCTRL_STATE_PINS_INIT(DT_NODELABEL(_label), pinctrl_0);        \
		return pinctrl_configure_pins(&pins[_idx], 1, PINCTRL_REG_NONE);           \
	}
MIKROSDK_PWM_MAP(PWM_ROUTE_FN)

#ifdef CONFIG_PINCTRL_SILABS_DBUS
/*
 * Elsewhere configuring a pin as GPIO takes it from the timer. On Silicon Labs Series 2 the
 * timer keeps the pin until its route is switched off, which is what a disabled pin mode does.
 */
#define PWM_UNROUTE_FN(_pin, _label, _ch, _idx)                                             \
	static int pwm_unroute_##_label##_##_ch(void)                                      \
	{                                                                                  \
		pinctrl_soc_pin_t pins[] =                                                 \
			Z_PINCTRL_STATE_PINS_INIT(DT_NODELABEL(_label), pinctrl_0);        \
		pins[_idx].mode = SL_GPIO_MODE_DISABLED;                                        \
		return pinctrl_configure_pins(&pins[_idx], 1, PINCTRL_REG_NONE);           \
	}
MIKROSDK_PWM_MAP(PWM_UNROUTE_FN)
#define PWM_UNROUTE(_label, _ch) , pwm_unroute_##_label##_##_ch
#else
#define PWM_UNROUTE(_label, _ch)
#endif

#define PWM_ENTRY(_pin, _label, _ch, _idx)                                                  \
	{ (_pin), DEVICE_DT_GET(DT_NODELABEL(_label)), (_ch),                              \
	  pwm_route_##_label##_##_ch PWM_UNROUTE(_label, _ch) },
static const struct pwm_entry pwm_map[] = { MIKROSDK_PWM_MAP(PWM_ENTRY) };

#ifdef CONFIG_PINCTRL_SILABS_DBUS
/* The PWM driver routes its pins at boot: free them for Clicks that use PWM as GPIO. */
static int pwm_free_pins(void)
{
	for (size_t i = 0; i < ARRAY_SIZE(pwm_map); i++) {
		pwm_map[i].unroute();
	}
	return 0;
}
SYS_INIT(pwm_free_pins, APPLICATION, 0);
#endif

/* Per open object: duty in 1/10000 and whether it runs (mikroSDK keeps it in the HAL). */
struct pwm_state {
	const struct pwm_entry *entry;
	uint16_t duty;
	bool running;
};
static struct pwm_state pwm_states[MAX(ARRAY_SIZE(pwm_map), 1)];

#define STATE(obj) ((struct pwm_state *)(obj)->handle)

void pwm_configure_default(pwm_config_t *config)
{
	if (config) {
		config->pin = HAL_PIN_NC;
		config->freq_hz = 0;
	}
}

/* Write period and pulse for the object's frequency, duty and run state. */
static err_t pwm_apply(pwm_t *obj)
{
	struct pwm_state *s = STATE(obj);
	uint64_t rate;

	if (!s || !obj->config.freq_hz) {
		return PWM_ERROR;
	}
	if (pwm_get_cycles_per_sec(s->entry->dev, s->entry->channel, &rate) != 0) {
		return PWM_ERROR;
	}
	uint32_t period = (uint32_t)(rate / obj->config.freq_hz);
	uint32_t pulse = s->running ? (uint32_t)(((uint64_t)period * s->duty) / 10000U) : 0;

	if (period == 0) {
		return PWM_ERROR;
	}
	return pwm_set_cycles(s->entry->dev, s->entry->channel, period, pulse, 0) ? PWM_ERROR
										   : PWM_SUCCESS;
}

err_t pwm_open(pwm_t *obj, pwm_config_t *config)
{
	for (size_t i = 0; i < ARRAY_SIZE(pwm_map); i++) {
		const struct pwm_entry *e = &pwm_map[i];

		if (e->pin != config->pin || !device_is_ready(e->dev)) {
			continue;
		}
		if (e->route() != 0) {
			return PWM_ERROR;
		}
		pwm_states[i] = (struct pwm_state){ .entry = e };
		obj->handle = (handle_t)&pwm_states[i];
		obj->config = *config;
		return PWM_SUCCESS;
	}
	obj->handle = 0;
	return PWM_ERROR;
}

err_t pwm_set_freq(pwm_t *obj, uint32_t freq_hz)
{
	if (!STATE(obj) || !freq_hz) {
		return PWM_ERROR;
	}
	obj->config.freq_hz = freq_hz;
	return pwm_apply(obj);
}

err_t pwm_start(pwm_t *obj)
{
	if (!STATE(obj)) {
		return PWM_ERROR;
	}
	STATE(obj)->running = true;
	return pwm_apply(obj);
}

err_t pwm_set_duty(pwm_t *obj, float duty_ratio)
{
	if (!STATE(obj)) {
		return PWM_ERROR;
	}
	if (duty_ratio > 1.0f) {
		duty_ratio = 1.0f;
	} else if (duty_ratio < 0.0f) {
		duty_ratio = 0.0f;
	}
	STATE(obj)->duty = (uint16_t)(duty_ratio * 10000.0f + 0.5f);
	/* A stopped output keeps the duty for pwm_start, as mikroSDK's HAL does. */
	return STATE(obj)->running ? pwm_apply(obj) : PWM_SUCCESS;
}

err_t pwm_stop(pwm_t *obj)
{
	if (!STATE(obj)) {
		return PWM_ERROR;
	}
	STATE(obj)->running = false;
	STATE(obj)->duty = 0;
	return obj->config.freq_hz ? pwm_apply(obj) : PWM_SUCCESS;
}

err_t pwm_close(pwm_t *obj)
{
	if (STATE(obj) && obj->config.freq_hz) {
		pwm_stop(obj);
	}
#ifdef CONFIG_PINCTRL_SILABS_DBUS
	if (STATE(obj)) {
		STATE(obj)->entry->unroute();
	}
#endif
	obj->handle = 0;
	return PWM_SUCCESS;
}
