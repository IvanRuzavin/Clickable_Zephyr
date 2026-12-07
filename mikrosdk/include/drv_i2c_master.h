/* mikroSDK 2.0 I2C Master driver API, implemented on Zephyr I2C. SPDX-License-Identifier: Apache-2.0 */
#ifndef _DRV_I2C_MASTER_H_
#define _DRV_I2C_MASTER_H_

#include "drv_name.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	I2C_MASTER_SUCCESS = 0,
	I2C_MASTER_ERROR = (-1)
} i2c_master_err_t;

typedef enum {
	I2C_MASTER_SPEED_STANDARD = 0,  /* 100 kHz */
	I2C_MASTER_SPEED_FULL,          /* 400 kHz */
	I2C_MASTER_SPEED_FAST           /* 1 MHz */
} i2c_master_speed_t;

typedef struct {
	uint8_t addr;
	pin_name_t sda;
	pin_name_t scl;
	uint32_t speed;
	uint16_t timeout_pass_count;
} i2c_master_config_t;

typedef struct {
	handle_t handle;              /* -> Zephyr I2C device */
	i2c_master_config_t config;
} i2c_master_t;

void  i2c_master_configure_default(i2c_master_config_t *config);
err_t i2c_master_open(i2c_master_t *obj, i2c_master_config_t *config);
err_t i2c_master_set_speed(i2c_master_t *obj, uint32_t speed);
err_t i2c_master_set_timeout(i2c_master_t *obj, uint16_t timeout_pass_count);
err_t i2c_master_set_slave_address(i2c_master_t *obj, uint8_t address);
err_t i2c_master_write(i2c_master_t *obj, uint8_t *write_data_buf, size_t len_write_data);
err_t i2c_master_read(i2c_master_t *obj, uint8_t *read_data_buf, size_t len_read_data);
err_t i2c_master_write_then_read(i2c_master_t *obj, uint8_t *write_data_buf,
				 size_t len_write_data, uint8_t *read_data_buf,
				 size_t len_read_data);
err_t i2c_master_close(i2c_master_t *obj);

#ifdef __cplusplus
}
#endif
#endif /* _DRV_I2C_MASTER_H_ */
