/*
 * mikroSDK uart on Zephyr UART: interrupt-driven RX into a ring buffer that
 * uses the click's own rx_ring_buffer storage; TX is synchronous (poll_out).
 * SPDX-License-Identifier: Apache-2.0
 */
#include <string.h>
#include "drv_uart.h"
#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/ring_buffer.h>
#include "drv_uart.h"
#include "mikrosdk_internal.h"

struct uart_ctx {
	const struct device *dev;
	struct ring_buf rx;
	bool used;
};

static struct uart_ctx pool[CONFIG_MIKROSDK_UART_MAX_OBJECTS];
static const struct mikrosdk_dev_map uart_map[] = { MIKROSDK_UART_MAP(MIKROSDK_MAP_ENTRY) };

#define CTX(obj) ((struct uart_ctx *)(obj)->handle)

static void uart_isr(const struct device *dev, void *user_data)
{
	struct uart_ctx *c = user_data;
	uint8_t buf[16];

	uart_irq_update(dev);
	while (uart_irq_rx_ready(dev)) {
		int n = uart_fifo_read(dev, buf, sizeof(buf));

		if (n <= 0) {
			break;
		}
		ring_buf_put(&c->rx, buf, n);  /* drops bytes if the ring is full */
	}
}

static err_t apply_line_config(uart_t *obj)
{
	static const uint8_t parity[] = { UART_CFG_PARITY_NONE, UART_CFG_PARITY_EVEN,
					  UART_CFG_PARITY_ODD };
	static const uint8_t stop[] = { UART_CFG_STOP_BITS_0_5, UART_CFG_STOP_BITS_1,
					UART_CFG_STOP_BITS_1_5, UART_CFG_STOP_BITS_2 };
	static const uint8_t data[] = { UART_CFG_DATA_BITS_7, UART_CFG_DATA_BITS_8,
					UART_CFG_DATA_BITS_9 };
	struct uart_config cfg = {
		.baudrate = obj->config.baud,
		.parity = parity[obj->config.parity % 3],
		.stop_bits = stop[obj->config.stop_bits % 4],
		.data_bits = data[obj->config.data_bits % 3],
		.flow_ctrl = UART_CFG_FLOW_CTRL_NONE,
	};

	return uart_configure(CTX(obj)->dev, &cfg) ? UART_ERROR : UART_SUCCESS;
}

void uart_configure_default(uart_config_t *config)
{
	memset(config, 0, sizeof(*config));
	config->tx_pin = HAL_PIN_NC;
	config->rx_pin = HAL_PIN_NC;
	config->baud = 115200;
	config->data_bits = UART_DATA_BITS_DEFAULT;
	config->parity = UART_PARITY_DEFAULT;
	config->stop_bits = UART_STOP_BITS_DEFAULT;
	config->is_interrupt = true;
}

err_t uart_open(uart_t *obj, uart_config_t *config)
{
	const struct device *dev = mikrosdk_map_lookup(uart_map, ARRAY_SIZE(uart_map),
						       config->tx_pin);

	return mikrosdk_uart_open_device(obj, config, dev, true);
}

err_t mikrosdk_uart_open_device(uart_t *obj, uart_config_t *config, const struct device *dev,
				bool configure)
{
	struct uart_ctx *c = NULL;

	if (dev == NULL || obj->rx_ring_buffer == NULL || config->rx_ring_size == 0) {
		return UART_ERROR;
	}
	for (size_t i = 0; i < ARRAY_SIZE(pool); i++) {
		if (!pool[i].used) {
			c = &pool[i];
			break;
		}
	}
	if (c == NULL) {
		return UART_ERROR;  /* raise CONFIG_MIKROSDK_UART_MAX_OBJECTS */
	}
	c->used = true;
	c->dev = dev;
	ring_buf_init(&c->rx, config->rx_ring_size, obj->rx_ring_buffer);
	obj->handle = (handle_t)c;
	obj->config = *config;
	obj->is_blocking = false;

	if (configure && apply_line_config(obj) != UART_SUCCESS) {
		/* Some drivers lack runtime configure; devicetree settings still apply. */
	}
	if (uart_irq_callback_user_data_set(dev, uart_isr, c) != 0) {
		c->used = false;
		obj->handle = 0;
		return UART_ERROR;  /* no interrupt-driven API on this UART */
	}
	uart_irq_rx_enable(dev);
	obj->is_rx_irq_enabled = true;
	return UART_SUCCESS;
}

err_t uart_set_baud(uart_t *obj, uint32_t baud)
{
	obj->config.baud = baud;
	return obj->handle ? apply_line_config(obj) : UART_ERROR;
}

err_t uart_set_parity(uart_t *obj, uart_parity_t parity)
{
	obj->config.parity = parity;
	return obj->handle ? apply_line_config(obj) : UART_ERROR;
}

err_t uart_set_stop_bits(uart_t *obj, uart_stop_bits_t stop)
{
	obj->config.stop_bits = stop;
	return obj->handle ? apply_line_config(obj) : UART_ERROR;
}

err_t uart_set_data_bits(uart_t *obj, uart_data_bits_t bits)
{
	obj->config.data_bits = bits;
	return obj->handle ? apply_line_config(obj) : UART_ERROR;
}

err_t uart_set_polling_write_timeout(uart_t *obj, uint32_t timeout_polling_write)
{
	obj->config.timeout_polling_write = timeout_polling_write;
	return UART_SUCCESS;
}

void uart_set_blocking(uart_t *obj, bool blocking)
{
	obj->is_blocking = blocking;
}

err_t uart_write(uart_t *obj, uint8_t *buffer, size_t size)
{
	if (!obj->handle || buffer == NULL) {
		return UART_ERROR;
	}
	for (size_t i = 0; i < size; i++) {
		uart_poll_out(CTX(obj)->dev, buffer[i]);
	}
	return (err_t)size;
}

err_t uart_print(uart_t *obj, char *text)
{
	return uart_write(obj, (uint8_t *)text, strlen(text));
}

err_t uart_println(uart_t *obj, char *text)
{
	err_t n = uart_print(obj, text);

	if (n < 0) {
		return n;
	}
	return n + uart_write(obj, (uint8_t *)"\r\n", 2);
}

/* Same semantics as mikroSDK: returns bytes read; blocking mode waits for at least one. */
err_t uart_read(uart_t *obj, uint8_t *buffer, size_t size)
{
	if (!obj->handle || buffer == NULL) {
		return UART_ERROR;
	}
	while (obj->is_blocking && ring_buf_is_empty(&CTX(obj)->rx)) {
		k_msleep(1);
	}
	unsigned int key = irq_lock();
	uint32_t n = ring_buf_get(&CTX(obj)->rx, buffer, size);

	irq_unlock(key);
	return (err_t)n;
}

size_t uart_bytes_available(uart_t *obj)
{
	return obj->handle ? ring_buf_size_get(&CTX(obj)->rx) : 0;
}

void uart_clear(uart_t *obj)
{
	if (obj->handle) {
		unsigned int key = irq_lock();

		ring_buf_reset(&CTX(obj)->rx);
		irq_unlock(key);
	}
}

err_t uart_close(uart_t *obj)
{
	if (!obj->handle) {
		return UART_ERROR;
	}
	uart_irq_rx_disable(CTX(obj)->dev);
	CTX(obj)->used = false;
	obj->handle = 0;
	return UART_SUCCESS;
}
