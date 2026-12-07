/*
 * mikroSDK spi_master on Zephyr SPI.
 * Chip select is handled by mikroSDK (spi_master_select_device / digital_out),
 * so Zephyr transfers run without a CS line.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <string.h>
#include <zephyr/drivers/spi.h>
#include "drv_spi_master.h"
#include "mikrosdk_internal.h"

struct spi_ctx {
	const struct device *dev;
	struct spi_config cfg;
	uint8_t dummy;
	bool used;
};

static struct spi_ctx pool[CONFIG_MIKROSDK_SPI_MAX_OBJECTS];
static const struct mikrosdk_dev_map spi_map[] = { MIKROSDK_SPI_MAP(MIKROSDK_MAP_ENTRY) };
static spi_master_chip_select_polarity_t cs_polarity = SPI_MASTER_CHIP_SELECT_DEFAULT_POLARITY;

#define CTX(obj) ((struct spi_ctx *)(obj)->handle)

static void apply_config(struct spi_ctx *c, const spi_master_config_t *cfg)
{
	static const uint16_t modes[] = {
		0, SPI_MODE_CPHA, SPI_MODE_CPOL, SPI_MODE_CPOL | SPI_MODE_CPHA,
	};

	memset(&c->cfg, 0, sizeof(c->cfg));
	c->cfg.frequency = cfg->speed;
	c->cfg.operation = SPI_OP_MODE_CONTROLLER | SPI_WORD_SET(8) | SPI_TRANSFER_MSB |
			   modes[cfg->mode & 3];
	c->dummy = cfg->default_write_data;
}

void spi_master_configure_default(spi_master_config_t *config)
{
	config->default_write_data = 0x00;
	config->sck = HAL_PIN_NC;
	config->miso = HAL_PIN_NC;
	config->mosi = HAL_PIN_NC;
	config->speed = 100000;
	config->mode = SPI_MASTER_MODE_DEFAULT;
}

err_t spi_master_open(spi_master_t *obj, spi_master_config_t *config)
{
	const struct device *dev = mikrosdk_map_lookup(spi_map, ARRAY_SIZE(spi_map), config->sck);
	struct spi_ctx *c = NULL;

	if (dev == NULL) {
		return SPI_MASTER_ERROR;
	}
	for (size_t i = 0; i < ARRAY_SIZE(pool); i++) {
		if (!pool[i].used) {
			c = &pool[i];
			break;
		}
	}
	if (c == NULL) {
		return SPI_MASTER_ERROR;  /* raise CONFIG_MIKROSDK_SPI_MAX_OBJECTS */
	}
	c->used = true;
	c->dev = dev;
	obj->config = *config;
	obj->handle = (handle_t)c;
	apply_config(c, config);
	return SPI_MASTER_SUCCESS;
}

void spi_master_set_chip_select_polarity(spi_master_chip_select_polarity_t polarity)
{
	cs_polarity = polarity;
}

void spi_master_select_device(pin_name_t chip_select)
{
	mikrosdk_pin_drive(chip_select, cs_polarity == SPI_MASTER_CHIP_SELECT_POLARITY_ACTIVE_HIGH);
}

void spi_master_deselect_device(pin_name_t chip_select)
{
	mikrosdk_pin_drive(chip_select, cs_polarity != SPI_MASTER_CHIP_SELECT_POLARITY_ACTIVE_HIGH);
}

err_t spi_master_set_default_write_data(spi_master_t *obj, uint8_t default_write_data)
{
	if (!obj->handle) {
		return SPI_MASTER_ERROR;
	}
	obj->config.default_write_data = default_write_data;
	CTX(obj)->dummy = default_write_data;
	return SPI_MASTER_SUCCESS;
}

err_t spi_master_set_speed(spi_master_t *obj, uint32_t speed)
{
	if (!obj->handle) {
		return SPI_MASTER_ERROR;
	}
	obj->config.speed = speed;
	apply_config(CTX(obj), &obj->config);
	return SPI_MASTER_SUCCESS;
}

err_t spi_master_set_mode(spi_master_t *obj, spi_master_mode_t mode)
{
	if (!obj->handle || mode > SPI_MASTER_MODE_3) {
		return SPI_MASTER_ERROR;
	}
	obj->config.mode = mode;
	apply_config(CTX(obj), &obj->config);
	return SPI_MASTER_SUCCESS;
}

/* Full-duplex transfer; tx == NULL sends the default write data byte. */
static err_t xfer(struct spi_ctx *c, const uint8_t *tx, uint8_t *rx, size_t len)
{
	uint8_t fill[32];

	if (len == 0) {
		return SPI_MASTER_SUCCESS;
	}
	if (tx != NULL || c->dummy == 0x00) {
		/* Zephyr clocks out zeros when tx is NULL. */
		struct spi_buf tb = { .buf = (void *)tx, .len = len };
		struct spi_buf rb = { .buf = rx, .len = len };
		struct spi_buf_set ts = { .buffers = &tb, .count = 1 };
		struct spi_buf_set rs = { .buffers = &rb, .count = 1 };

		return spi_transceive(c->dev, &c->cfg, &ts, rx ? &rs : NULL) ? SPI_MASTER_ERROR
									      : SPI_MASTER_SUCCESS;
	}
	memset(fill, c->dummy, sizeof(fill));
	while (len) {
		size_t n = MIN(len, sizeof(fill));
		struct spi_buf tb = { .buf = fill, .len = n };
		struct spi_buf rb = { .buf = rx, .len = n };
		struct spi_buf_set ts = { .buffers = &tb, .count = 1 };
		struct spi_buf_set rs = { .buffers = &rb, .count = 1 };

		if (spi_transceive(c->dev, &c->cfg, &ts, &rs)) {
			return SPI_MASTER_ERROR;
		}
		rx += n;
		len -= n;
	}
	return SPI_MASTER_SUCCESS;
}

err_t spi_master_write(spi_master_t *obj, uint8_t *write_data_buffer, size_t write_data_length)
{
	if (!obj->handle) {
		return SPI_MASTER_ERROR;
	}
	return xfer(CTX(obj), write_data_buffer, NULL, write_data_length);
}

err_t spi_master_read(spi_master_t *obj, uint8_t *read_data_buffer, size_t read_data_length)
{
	if (!obj->handle) {
		return SPI_MASTER_ERROR;
	}
	return xfer(CTX(obj), NULL, read_data_buffer, read_data_length);
}

err_t spi_master_write_then_read(spi_master_t *obj, uint8_t *write_data_buffer,
				 size_t length_write_data, uint8_t *read_data_buffer,
				 size_t length_read_data)
{
	if (spi_master_write(obj, write_data_buffer, length_write_data) != SPI_MASTER_SUCCESS) {
		return SPI_MASTER_ERROR;
	}
	return spi_master_read(obj, read_data_buffer, length_read_data);
}

err_t spi_master_transfer(spi_master_t *obj, uint8_t *write_data_buffer,
			  uint8_t *read_data_buffer, size_t data_length)
{
	if (!obj->handle) {
		return SPI_MASTER_ERROR;
	}
	return xfer(CTX(obj), write_data_buffer, read_data_buffer, data_length);
}

err_t spi_master_close(spi_master_t *obj)
{
	if (!obj->handle) {
		return SPI_MASTER_ERROR;
	}
	spi_release(CTX(obj)->dev, &CTX(obj)->cfg);
	CTX(obj)->used = false;
	obj->handle = 0;
	return SPI_MASTER_SUCCESS;
}
