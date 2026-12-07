/* mikroSDK analog_in on Zephyr ADC. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/drivers/adc.h>
#include "drv_analog_in.h"
#include "mikrosdk_internal.h"

struct adc_entry {
	pin_name_t pin;
	const struct device *dev;
	uint8_t channel;
};

#define ADC_ENTRY(_pin, _label, _ch) { (_pin), DEVICE_DT_GET(DT_NODELABEL(_label)), (_ch) },
static const struct adc_entry adc_map[] = { MIKROSDK_ADC_MAP(ADC_ENTRY) };

#define ENTRY(obj) ((const struct adc_entry *)(obj)->handle)

static const uint8_t res_bits[] = { 12, 6, 8, 10, 12, 14, 16 };

void analog_in_configure_default(analog_in_config_t *config)
{
	config->input_pin = HAL_PIN_NC;
	config->resolution = ANALOG_IN_RESOLUTION_DEFAULT;
	config->vref_input = ANALOG_IN_VREF_EXTERNAL;
	config->vref_value = 3.3f;
}

err_t analog_in_open(analog_in_t *obj, analog_in_config_t *config)
{
	for (size_t i = 0; i < ARRAY_SIZE(adc_map); i++) {
		const struct adc_entry *e = &adc_map[i];

		if (e->pin != config->input_pin || !device_is_ready(e->dev)) {
			continue;
		}
		struct adc_channel_cfg ch = {
			.gain = ADC_GAIN_1,
			.reference = ADC_REF_INTERNAL,
			.acquisition_time = ADC_ACQ_TIME_DEFAULT,
			.channel_id = e->channel,
		};

		if (adc_channel_setup(e->dev, &ch) != 0) {
			return ADC_ERROR;
		}
		obj->handle = (handle_t)e;
		obj->config = *config;
		return ADC_SUCCESS;
	}
	return ADC_ERROR;
}

err_t analog_in_set_resolution(analog_in_t *obj, analog_in_resolution_t resolution)
{
	obj->config.resolution = resolution;
	return ADC_SUCCESS;
}

err_t analog_in_set_vref_input(analog_in_t *obj, analog_in_vref_t vref)
{
	obj->config.vref_input = vref;
	return ADC_SUCCESS;
}

err_t analog_in_set_vref_value(analog_in_t *obj, float vref_value)
{
	obj->config.vref_value = vref_value;
	return ADC_SUCCESS;
}

err_t analog_in_read(analog_in_t *obj, uint16_t *readDatabuf)
{
	int16_t sample;
	struct adc_sequence seq = {
		.channels = BIT(ENTRY(obj)->channel),
		.buffer = &sample,
		.buffer_size = sizeof(sample),
		.resolution = res_bits[obj->config.resolution % ARRAY_SIZE(res_bits)],
	};

	if (!obj->handle || adc_read(ENTRY(obj)->dev, &seq) != 0) {
		return ADC_ERROR;
	}
	*readDatabuf = (uint16_t)sample;
	return ADC_SUCCESS;
}

err_t analog_in_read_voltage(analog_in_t *obj, float *readDatabuf)
{
	uint16_t raw;

	if (analog_in_read(obj, &raw) != ADC_SUCCESS) {
		return ADC_ERROR;
	}
	uint8_t bits = res_bits[obj->config.resolution % ARRAY_SIZE(res_bits)];

	*readDatabuf = (float)raw * obj->config.vref_value / (float)((1U << bits) - 1U);
	return ADC_SUCCESS;
}

err_t analog_in_close(analog_in_t *obj)
{
	obj->handle = 0;
	return ADC_SUCCESS;
}
