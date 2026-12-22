/* mikroSDK log on the Zephyr console (printk). SPDX-License-Identifier: Apache-2.0 */
#include <stdio.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/devicetree.h>
#include "log.h"

#define LOG_BUF_SIZE 256

static void vout(const char *prefix, const char *f, va_list ap)
{
	char buf[LOG_BUF_SIZE];

	vsnprintf(buf, sizeof(buf), f, ap);
	if (prefix) {
		printk("%s%s\n", prefix, buf);
	} else {
		printk("%s", buf);
	}
}

#define LOG_FN(name, level, prefix)                                   \
	void name(log_t *log, const char *f, ...)                     \
	{                                                             \
		if (log && log->log_level > (level)) {                \
			return;                                       \
		}                                                     \
		va_list ap;                                           \
		va_start(ap, f);                                      \
		vout(prefix, f, ap);                                  \
		va_end(ap);                                           \
	}

#if defined(CONFIG_MIKROSDK_UART) && DT_HAS_CHOSEN(zephyr_console) && defined(CONFIG_UART_CONSOLE)
#define LOG_HAS_UART 1
#include "mikrosdk_internal.h"
static uint8_t log_rx_ring[256];
#endif

log_err_t log_init(log_t *log, log_cfg_t *cfg)
{
	log->log_level = cfg->level;
#ifdef LOG_HAS_UART
	/* log->uart is the console UART: output still goes through printk, input arrives in
	 * the ring. Its line settings stay the devicetree's, so the console keeps working. */
	if (log->uart.handle == 0) {
		uart_config_t uart_cfg;

		uart_configure_default(&uart_cfg);
		uart_cfg.baud = cfg->baud;
		uart_cfg.rx_ring_size = sizeof(log_rx_ring);
		log->uart.rx_ring_buffer = log_rx_ring;
		(void)mikrosdk_uart_open_device(&log->uart, &uart_cfg,
						DEVICE_DT_GET(DT_CHOSEN(zephyr_console)), false);
	}
#endif
	return LOG_SUCCESS;
}

void log_printf(log_t *log, const char *f, ...)
{
	va_list ap;

	ARG_UNUSED(log);
	va_start(ap, f);
	vout(NULL, f, ap);
	va_end(ap);
}

LOG_FN(log_debug, LOG_LEVEL_DEBUG, "[DEBUG] ")
LOG_FN(log_info, LOG_LEVEL_INFO, "[INFO] ")
LOG_FN(log_warning, LOG_LEVEL_WARNING, "[WARNING] ")
LOG_FN(log_error, LOG_LEVEL_ERROR, "[ERROR] ")
LOG_FN(log_fatal, LOG_LEVEL_FATAL, "[FATAL] ")

void log_log(log_t *log, char *prefix, const char *f, ...)
{
	va_list ap;

	ARG_UNUSED(log);
	va_start(ap, f);
	vout(prefix, f, ap);
	va_end(ap);
}

void log_clear(log_t *log)
{
	ARG_UNUSED(log);
}

int8_t log_read(log_t *log, uint8_t *rx_data_buf, uint8_t max_len)
{
#ifdef LOG_HAS_UART
	if (log && log->uart.handle) {
		err_t n = uart_read(&log->uart, rx_data_buf, max_len);

		return n < 0 ? 0 : (int8_t)n;
	}
#endif
	ARG_UNUSED(log);
#if DT_HAS_CHOSEN(zephyr_console) && defined(CONFIG_UART_CONSOLE)
	const struct device *dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
	uint8_t n = 0;

	while (n < max_len && uart_poll_in(dev, &rx_data_buf[n]) == 0) {
		n++;
	}
	return (int8_t)n;
#else
	ARG_UNUSED(rx_data_buf);
	ARG_UNUSED(max_len);
	return 0;
#endif
}
