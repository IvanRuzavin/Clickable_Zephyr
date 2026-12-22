/*
 * mikroSDK 2.0 log API for Zephyr. All output goes to the Zephyr console
 * (UART or RTT, whatever `zephyr,console` / snippets select), so the pins
 * given in log_cfg_t are ignored.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef _API_LOG_LOG_H_
#define _API_LOG_LOG_H_

#include <stdarg.h>
#include "drv_name.h"
#include "generic_pointer.h"  /* examples use __generic_ptr with only log.h included */
#ifdef CONFIG_MIKROSDK_UART
#include "drv_uart.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	LOG_SUCCESS = 0,
	LOG_ERROR = (-1)
} log_err_t;

typedef enum {
	LOG_LEVEL_DEBUG   = 0x00,
	LOG_LEVEL_INFO    = 0x01,
	LOG_LEVEL_WARNING = 0x02,
	LOG_LEVEL_ERROR   = 0x03,
	LOG_LEVEL_FATAL   = 0x04
} log_level_t;

typedef struct {
#ifdef CONFIG_MIKROSDK_UART
	/* The console UART, as in mikroSDK: examples bridge it with uart_read/uart_write
	 * (&logger.uart). Opened by log_init when the console is an interrupt-driven UART. */
	uart_t uart;
#endif
	log_level_t log_level;
} log_t;

typedef struct {
	hal_pin_name_t rx_pin;
	hal_pin_name_t tx_pin;
	uint32_t baud;
	bool is_interrupt;
	log_level_t level;
} log_cfg_t;

#define LOG_MAP_USB_UART(cfg) \
	cfg.rx_pin = USB_UART_RX; \
	cfg.tx_pin = USB_UART_TX; \
	cfg.baud = 115200; \
	cfg.is_interrupt = true; \
	cfg.level = LOG_LEVEL_DEBUG;

#define LOG_MAP_MIKROBUS(cfg, mikrobus) \
	cfg.rx_pin = MIKROBUS(mikrobus, MIKROBUS_RX); \
	cfg.tx_pin = MIKROBUS(mikrobus, MIKROBUS_TX); \
	cfg.baud = 115200; \
	cfg.is_interrupt = true; \
	cfg.level = LOG_LEVEL_DEBUG;

/* Zephyr has its own log_init() etc., so rename ours at the preprocessor level. */
#define log_init    mikrosdk_log_init
#define log_printf  mikrosdk_log_printf
#define log_clear   mikrosdk_log_clear
#define log_read    mikrosdk_log_read
#define log_info    mikrosdk_log_info
#define log_error   mikrosdk_log_error
#define log_fatal   mikrosdk_log_fatal
#define log_debug   mikrosdk_log_debug
#define log_warning mikrosdk_log_warning
#define log_log     mikrosdk_log_log

log_err_t log_init(log_t *log, log_cfg_t *cfg);
void   log_printf(log_t *log, const char *f, ...);
void   log_clear(log_t *log);
int8_t log_read(log_t *log, uint8_t *rx_data_buf, uint8_t max_len);
void   log_info(log_t *log, const char *f, ...);
void   log_error(log_t *log, const char *f, ...);
void   log_fatal(log_t *log, const char *f, ...);
void   log_debug(log_t *log, const char *f, ...);
void   log_warning(log_t *log, const char *f, ...);
void   log_log(log_t *log, char *prefix, const char *f, ...);

#ifdef __cplusplus
}
#endif
#endif /* _API_LOG_LOG_H_ */
