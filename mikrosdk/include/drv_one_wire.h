/*
 * mikroSDK 2.0 One Wire master driver API, bit-banged on Zephyr GPIO. The bus needs its pull-up
 * resistor (1-Wire Clicks carry one).
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef _DRV_ONE_WIRE_H_
#define _DRV_ONE_WIRE_H_

#include "drv_name.h"
#include "hal_gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	ONE_WIRE_SUCCESS = 0,
	ONE_WIRE_ERROR = (-1)
} one_wire_error_t;

/* Family code, 48-bit serial number, CRC. */
typedef struct {
	uint8_t address[8];
} one_wire_rom_address_t;

typedef struct {
	pin_name_t data_pin;
	bool state;             /* set by one_wire_open() */
	hal_gpio_pin_t pin;     /* Zephyr GPIO of data_pin */
	bool open_drain;        /* the GPIO driver has open-drain outputs */
} one_wire_t;

void  one_wire_configure_default(one_wire_t *obj);
err_t one_wire_open(one_wire_t *obj);

/* Reset pulse; ONE_WIRE_ERROR when no device answers with a presence pulse. */
err_t one_wire_reset(one_wire_t *obj);

/* These three start with a reset. Read ROM and Skip ROM are for a bus with one device. */
err_t one_wire_read_rom(one_wire_t *obj, one_wire_rom_address_t *device_rom_address);
err_t one_wire_skip_rom(one_wire_t *obj);
err_t one_wire_match_rom(one_wire_t *obj, one_wire_rom_address_t *device_rom_address);

/*
 * Enumerate the devices of a bus. The next search continues from the address in
 * one_wire_device_list, so pass the one the last search filled in. ONE_WIRE_ERROR when there is
 * no (further) device; mikroSDK returns success there too and leaves the address unchanged.
 */
err_t one_wire_search_first_device(one_wire_t *obj, one_wire_rom_address_t *one_wire_device_list);
err_t one_wire_search_next_device(one_wire_t *obj, one_wire_rom_address_t *one_wire_device_list);

err_t one_wire_write_byte(one_wire_t *obj, uint8_t *write_data_buffer, size_t write_data_length);
err_t one_wire_read_byte(one_wire_t *obj, uint8_t *read_data_buffer, size_t read_data_length);

/*
 * Bus timing (Maxim application note 126 names). Weak, as in mikroSDK: an application can
 * define its own. a, c, e and i run with interrupts masked, so keep them short.
 */
void one_wire_timing_value_a(void);  /* write 1 / read: bus low */
void one_wire_timing_value_b(void);  /* write 1: rest of the slot */
void one_wire_timing_value_c(void);  /* write 0: bus low */
void one_wire_timing_value_d(void);  /* write 0: recovery */
void one_wire_timing_value_e(void);  /* read: release to sample */
void one_wire_timing_value_f(void);  /* read: rest of the slot */
void one_wire_timing_value_h(void);  /* reset: bus low */
void one_wire_timing_value_i(void);  /* reset: release to presence sample */
void one_wire_timing_value_j(void);  /* reset: rest of the presence time */

#ifdef __cplusplus
}
#endif
#endif /* _DRV_ONE_WIRE_H_ */
