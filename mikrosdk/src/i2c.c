/* mikroSDK i2c_master on Zephyr I2C. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/drivers/i2c.h>
#include "drv_i2c_master.h"
#include "mikrosdk_internal.h"

static const struct mikrosdk_dev_map i2c_map[] = { MIKROSDK_I2C_MAP(MIKROSDK_MAP_ENTRY) };

#define DEV(obj) ((const struct device *)(obj)->handle)

void i2c_master_configure_default(i2c_master_config_t *config)
{
	config->addr = 0;
	config->sda = HAL_PIN_NC;
	config->scl = HAL_PIN_NC;
	config->speed = I2C_MASTER_SPEED_STANDARD;
	config->timeout_pass_count = 10000;
}

err_t i2c_master_set_speed(i2c_master_t *obj, uint32_t speed)
{
	uint32_t zspeed;

	if (!obj->handle) {
		return I2C_MASTER_ERROR;
	}
	switch (speed) {
	case I2C_MASTER_SPEED_FULL: zspeed = I2C_SPEED_FAST; break;
	case I2C_MASTER_SPEED_FAST: zspeed = I2C_SPEED_FAST_PLUS; break;
	default: zspeed = I2C_SPEED_STANDARD; break;
	}
	obj->config.speed = speed;
	return i2c_configure(DEV(obj), I2C_MODE_CONTROLLER | I2C_SPEED_SET(zspeed))
		       ? I2C_MASTER_ERROR : I2C_MASTER_SUCCESS;
}

err_t i2c_master_open(i2c_master_t *obj, i2c_master_config_t *config)
{
	const struct device *dev = mikrosdk_map_lookup(i2c_map, ARRAY_SIZE(i2c_map), config->scl);

	if (dev == NULL) {
		return I2C_MASTER_ERROR;
	}
	obj->handle = (handle_t)dev;
	obj->config = *config;
	return i2c_master_set_speed(obj, config->speed);
}

err_t i2c_master_set_timeout(i2c_master_t *obj, uint16_t timeout_pass_count)
{
	obj->config.timeout_pass_count = timeout_pass_count;
	return I2C_MASTER_SUCCESS;
}

err_t i2c_master_set_slave_address(i2c_master_t *obj, uint8_t address)
{
	obj->config.addr = address;
	return I2C_MASTER_SUCCESS;
}

err_t i2c_master_write(i2c_master_t *obj, uint8_t *write_data_buf, size_t len_write_data)
{
	if (!obj->handle) {
		return I2C_MASTER_ERROR;
	}
	return i2c_write(DEV(obj), write_data_buf, len_write_data, obj->config.addr)
		       ? I2C_MASTER_ERROR : I2C_MASTER_SUCCESS;
}

err_t i2c_master_read(i2c_master_t *obj, uint8_t *read_data_buf, size_t len_read_data)
{
	if (!obj->handle) {
		return I2C_MASTER_ERROR;
	}
	return i2c_read(DEV(obj), read_data_buf, len_read_data, obj->config.addr)
		       ? I2C_MASTER_ERROR : I2C_MASTER_SUCCESS;
}

err_t i2c_master_write_then_read(i2c_master_t *obj, uint8_t *write_data_buf,
				 size_t len_write_data, uint8_t *read_data_buf,
				 size_t len_read_data)
{
	if (!obj->handle) {
		return I2C_MASTER_ERROR;
	}
	return i2c_write_read(DEV(obj), obj->config.addr, write_data_buf, len_write_data,
			      read_data_buf, len_read_data) ? I2C_MASTER_ERROR : I2C_MASTER_SUCCESS;
}

err_t i2c_master_close(i2c_master_t *obj)
{
	obj->handle = 0;
	return I2C_MASTER_SUCCESS;
}
