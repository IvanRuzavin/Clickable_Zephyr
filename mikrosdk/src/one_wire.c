/*
 * mikroSDK one_wire on Zephyr GPIO, bit-banged. SPDX-License-Identifier: Apache-2.0
 *
 * Interrupts are masked only where a late edge or sample would corrupt a bit: the low part of
 * a slot and the time up to its sample (12 us for a read, 60 us for a written 0), and the 70 us
 * up to the presence sample. The rest of a slot and the 480 us reset pulse may be stretched, so
 * other interrupts and threads run there.
 *
 * With an open-drain output the bus is driven by one register write. GPIO drivers without
 * open drain (Microchip SAM D/E and PIC32C, NXP LPC) switch between input and output low.
 */
#include <zephyr/drivers/gpio.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include "drv_one_wire.h"
#include "delays.h"
#include "mikrosdk_internal.h"

#define CMD_SEARCH_ROM 0xF0
#define CMD_READ_ROM   0x33
#define CMD_MATCH_ROM  0x55
#define CMD_SKIP_ROM   0xCC

__weak void one_wire_timing_value_a(void) { Delay_us(5); }
__weak void one_wire_timing_value_b(void) { Delay_us(64); }
__weak void one_wire_timing_value_c(void) { Delay_us(60); }
__weak void one_wire_timing_value_d(void) { Delay_us(6); }
__weak void one_wire_timing_value_e(void) { Delay_us(6); }
__weak void one_wire_timing_value_f(void) { Delay_us(50); }
__weak void one_wire_timing_value_h(void) { Delay_us(480); }
__weak void one_wire_timing_value_i(void) { Delay_us(70); }
__weak void one_wire_timing_value_j(void) { Delay_us(410); }

static void bus_low(one_wire_t *obj)
{
	if (obj->open_drain) {
		gpio_port_clear_bits_raw(obj->pin.base, obj->pin.mask);
	} else {
		gpio_pin_configure(obj->pin.base, MIKROSDK_PIN_NUM(obj->data_pin), GPIO_OUTPUT_LOW);
	}
}

/* Let the pull-up take the bus high. */
static void bus_release(one_wire_t *obj)
{
	if (obj->open_drain) {
		gpio_port_set_bits_raw(obj->pin.base, obj->pin.mask);
	} else {
		gpio_pin_configure(obj->pin.base, MIKROSDK_PIN_NUM(obj->data_pin), GPIO_INPUT);
	}
}

static void write_bit(one_wire_t *obj, uint8_t bit)
{
	unsigned int key = irq_lock();

	bus_low(obj);
	if (bit) {
		one_wire_timing_value_a();
	} else {
		one_wire_timing_value_c();
	}
	bus_release(obj);
	irq_unlock(key);
	if (bit) {
		one_wire_timing_value_b();
	} else {
		one_wire_timing_value_d();
	}
}

static uint8_t read_bit(one_wire_t *obj)
{
	unsigned int key = irq_lock();
	uint8_t bit;

	bus_low(obj);
	if (obj->open_drain) {
		one_wire_timing_value_a();
	} else {
		/* Reconfiguring the pin takes time too: the sample must stay within 15 us. */
		Delay_us(1);
	}
	bus_release(obj);
	one_wire_timing_value_e();
	bit = hal_gpio_read_pin_input(&obj->pin);
	irq_unlock(key);
	one_wire_timing_value_f();
	return bit;
}

static void write_bytes(one_wire_t *obj, const uint8_t *data, size_t len)
{
	for (size_t i = 0; i < len; i++) {
		for (uint8_t bit = 0; bit < 8; bit++) {
			write_bit(obj, (data[i] >> bit) & 1U);
		}
	}
}

static void read_bytes(one_wire_t *obj, uint8_t *data, size_t len)
{
	for (size_t i = 0; i < len; i++) {
		uint8_t value = 0;

		for (uint8_t bit = 0; bit < 8; bit++) {
			value |= read_bit(obj) << bit;
		}
		data[i] = value;
	}
}

/* Reset and send a ROM command. */
static err_t rom_command(one_wire_t *obj, uint8_t command)
{
	if (one_wire_reset(obj) != ONE_WIRE_SUCCESS) {
		return ONE_WIRE_ERROR;
	}
	write_bytes(obj, &command, 1);
	return ONE_WIRE_SUCCESS;
}

void one_wire_configure_default(one_wire_t *obj)
{
	if (obj) {
		*obj = (one_wire_t){ .data_pin = HAL_PIN_NC };
	}
}

err_t one_wire_open(one_wire_t *obj)
{
	const struct device *port;
	uint8_t pin;

	if (!obj || obj->state || mikrosdk_pin_resolve(obj->data_pin, &port, &pin) != 0) {
		return ONE_WIRE_ERROR;
	}
	obj->open_drain = gpio_pin_configure(port, pin, GPIO_INPUT | GPIO_OUTPUT_HIGH |
							GPIO_OPEN_DRAIN) == 0;
	if (!obj->open_drain && gpio_pin_configure(port, pin, GPIO_INPUT) != 0) {
		return ONE_WIRE_ERROR;
	}
	obj->pin = (hal_gpio_pin_t){ .base = port, .mask = BIT(pin) };
	obj->state = true;
	return ONE_WIRE_SUCCESS;
}

err_t one_wire_reset(one_wire_t *obj)
{
	unsigned int key;
	uint8_t level;

	if (!obj || !obj->state) {
		return ONE_WIRE_ERROR;
	}
	bus_low(obj);
	one_wire_timing_value_h();
	key = irq_lock();
	bus_release(obj);
	one_wire_timing_value_i();
	level = hal_gpio_read_pin_input(&obj->pin);
	irq_unlock(key);
	one_wire_timing_value_j();
	/* A device holds the bus low; high means nobody is there. */
	return level ? ONE_WIRE_ERROR : ONE_WIRE_SUCCESS;
}

err_t one_wire_read_rom(one_wire_t *obj, one_wire_rom_address_t *device_rom_address)
{
	if (!device_rom_address || rom_command(obj, CMD_READ_ROM) != ONE_WIRE_SUCCESS) {
		return ONE_WIRE_ERROR;
	}
	read_bytes(obj, device_rom_address->address, sizeof(device_rom_address->address));
	return ONE_WIRE_SUCCESS;
}

err_t one_wire_skip_rom(one_wire_t *obj) { return rom_command(obj, CMD_SKIP_ROM); }

err_t one_wire_match_rom(one_wire_t *obj, one_wire_rom_address_t *device_rom_address)
{
	if (!device_rom_address || rom_command(obj, CMD_MATCH_ROM) != ONE_WIRE_SUCCESS) {
		return ONE_WIRE_ERROR;
	}
	write_bytes(obj, device_rom_address->address, sizeof(device_rom_address->address));
	return ONE_WIRE_SUCCESS;
}

/*
 * Search ROM: every bit is read twice (value, complement). When devices differ in a bit both
 * read 0 and one branch is taken; `branch` remembers the last bit where the 0 branch was taken,
 * so the next search takes the 1 branch there. One search at a time, as in mikroSDK.
 */
static uint8_t branch;      /* 1..64; 0: start over */
static bool last_device;

static err_t search(one_wire_t *obj, uint8_t *rom)
{
	uint8_t last_zero = 0;

	if (last_device || rom_command(obj, CMD_SEARCH_ROM) != ONE_WIRE_SUCCESS) {
		goto none;
	}
	for (uint8_t n = 1; n <= 64; n++) {
		uint8_t *byte = &rom[(n - 1) / 8];
		uint8_t mask = BIT((n - 1) % 8);
		uint8_t value = read_bit(obj);
		uint8_t complement = read_bit(obj);

		if (value && complement) {
			goto none;  /* nobody answers any more */
		}
		if (value == complement) {
			value = n < branch ? (*byte & mask) != 0 : n == branch;
			if (!value) {
				last_zero = n;
			}
		}
		if (value) {
			*byte |= mask;
		} else {
			*byte &= ~mask;
		}
		write_bit(obj, value);
	}
	if (rom[0] == 0) {
		goto none;  /* a bus stuck low reads as all zeros */
	}
	branch = last_zero;
	last_device = last_zero == 0;
	return ONE_WIRE_SUCCESS;
none:
	branch = 0;
	last_device = false;
	return ONE_WIRE_ERROR;
}

err_t one_wire_search_first_device(one_wire_t *obj, one_wire_rom_address_t *one_wire_device_list)
{
	branch = 0;
	last_device = false;
	return one_wire_device_list ? search(obj, one_wire_device_list->address) : ONE_WIRE_ERROR;
}

err_t one_wire_search_next_device(one_wire_t *obj, one_wire_rom_address_t *one_wire_device_list)
{
	return one_wire_device_list ? search(obj, one_wire_device_list->address) : ONE_WIRE_ERROR;
}

err_t one_wire_write_byte(one_wire_t *obj, uint8_t *write_data_buffer, size_t write_data_length)
{
	if (!obj || !obj->state || !write_data_buffer || !write_data_length) {
		return ONE_WIRE_ERROR;
	}
	write_bytes(obj, write_data_buffer, write_data_length);
	return ONE_WIRE_SUCCESS;
}

err_t one_wire_read_byte(one_wire_t *obj, uint8_t *read_data_buffer, size_t read_data_length)
{
	if (!obj || !obj->state || !read_data_buffer || !read_data_length) {
		return ONE_WIRE_ERROR;
	}
	read_bytes(obj, read_data_buffer, read_data_length);
	return ONE_WIRE_SUCCESS;
}
