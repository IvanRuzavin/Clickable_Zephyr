/* mikroSDK 2.0 UART driver API, implemented on Zephyr UART (IRQ-driven RX). SPDX-License-Identifier: Apache-2.0 */
#ifndef _DRV_UART_H_
#define _DRV_UART_H_

#include "drv_name.h"
#include "ring.h"
/* Pull in the vendor HAL headers now, so the renames below cannot touch them. */
#include <zephyr/kernel.h>

#ifdef BSP_OVERRIDE_UART_DATA_BITS_T
/* Renesas FSP (RA4C1, RA4L1, ...) declares its own UART_DATA_BITS_x enumerators. */
#define UART_DATA_BITS_7       MIKROSDK_UART_DATA_BITS_7
#define UART_DATA_BITS_8       MIKROSDK_UART_DATA_BITS_8
#define UART_DATA_BITS_9       MIKROSDK_UART_DATA_BITS_9
#define UART_DATA_BITS_DEFAULT MIKROSDK_UART_DATA_BITS_DEFAULT
#define uart_data_bits_t       mikrosdk_uart_data_bits_t
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	UART_SUCCESS = 0,
	UART_ERROR = (-1)
} uart_err_t;

typedef enum {
	UART_DATA_BITS_7 = 0,
	UART_DATA_BITS_8,
	UART_DATA_BITS_9,
	UART_DATA_BITS_DEFAULT = UART_DATA_BITS_8
} uart_data_bits_t;

/* STM32Cube HAL (pulled in by Zephyr SoC headers) #defines these names too. */
#undef UART_PARITY_NONE
#undef UART_PARITY_EVEN
#undef UART_PARITY_ODD

typedef enum {
	UART_PARITY_NONE = 0,
	UART_PARITY_EVEN,
	UART_PARITY_ODD,
	UART_PARITY_DEFAULT = UART_PARITY_NONE
} uart_parity_t;

typedef enum {
	UART_STOP_BITS_HALF = 0,
	UART_STOP_BITS_ONE,
	UART_STOP_BITS_ONE_AND_A_HALF,
	UART_STOP_BITS_TWO,
	UART_STOP_BITS_DEFAULT = UART_STOP_BITS_ONE
} uart_stop_bits_t;

typedef struct {
	pin_name_t tx_pin;
	pin_name_t rx_pin;
	uint32_t baud;
	uart_data_bits_t data_bits;
	uart_parity_t parity;
	uart_stop_bits_t stop_bits;
	ring_buf8_t tx_buf;           /* always empty: TX is synchronous (Clicks wait on it) */
	ring_buf8_t rx_buf;           /* not used: see uart_bytes_available() */
	size_t tx_ring_size;
	size_t rx_ring_size;
	bool is_interrupt;
	uint32_t timeout_polling_write;
} uart_config_t;

typedef struct {
	handle_t handle;              /* -> internal Zephyr context */
	uart_config_t config;
	uint8_t *tx_ring_buffer;      /* unused: TX is synchronous */
	uint8_t *rx_ring_buffer;      /* backing storage for the RX ring */
	bool is_tx_irq_enabled;
	bool is_rx_irq_enabled;
	bool is_blocking;
} uart_t;

/* Avoid clashing with Zephyr's own uart_* symbols. */
#define uart_configure_default         mikrosdk_uart_configure_default
#define uart_open                      mikrosdk_uart_open
#define uart_set_baud                  mikrosdk_uart_set_baud
#define uart_set_parity                mikrosdk_uart_set_parity
#define uart_set_stop_bits             mikrosdk_uart_set_stop_bits
#define uart_set_data_bits             mikrosdk_uart_set_data_bits
#define uart_set_polling_write_timeout mikrosdk_uart_set_polling_write_timeout
#define uart_set_blocking              mikrosdk_uart_set_blocking
#define uart_write                     mikrosdk_uart_write
#define uart_print                     mikrosdk_uart_print
#define uart_println                   mikrosdk_uart_println
#define uart_read                      mikrosdk_uart_read
#define uart_bytes_available           mikrosdk_uart_bytes_available
#define uart_clear                     mikrosdk_uart_clear
#define uart_close                     mikrosdk_uart_close

void   uart_configure_default(uart_config_t *config);
err_t  uart_open(uart_t *obj, uart_config_t *config);
err_t  uart_set_baud(uart_t *obj, uint32_t baud);
err_t  uart_set_parity(uart_t *obj, uart_parity_t parity);
err_t  uart_set_stop_bits(uart_t *obj, uart_stop_bits_t stop);
err_t  uart_set_data_bits(uart_t *obj, uart_data_bits_t bits);
err_t  uart_set_polling_write_timeout(uart_t *obj, uint32_t timeout_polling_write);
void   uart_set_blocking(uart_t *obj, bool blocking);
err_t  uart_write(uart_t *obj, uint8_t *buffer, size_t size);
err_t  uart_print(uart_t *obj, char *text);
err_t  uart_println(uart_t *obj, char *text);
err_t  uart_read(uart_t *obj, uint8_t *buffer, size_t size);
size_t uart_bytes_available(uart_t *obj);
void   uart_clear(uart_t *obj);
err_t  uart_close(uart_t *obj);

#ifdef __cplusplus
}
#endif
#endif /* _DRV_UART_H_ */
