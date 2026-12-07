/* mikroSDK delays on Zephyr. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include "delays.h"

void Delay_us(uint32_t time_us)
{
	k_busy_wait(time_us);
}

void Delay_ms(uint32_t time_ms)
{
	k_msleep(time_ms);  /* yields the CPU to other threads */
}

void Delay_Advanced_ms(uint32_t time_ms, uint32_t current_fosc_khz)
{
	ARG_UNUSED(current_fosc_khz);
	k_msleep(time_ms);
}

void Delay_Cyc(uint32_t cycles_div_by_10)
{
	uint64_t us = ((uint64_t)cycles_div_by_10 * 10U * 1000000U) /
		      sys_clock_hw_cycles_per_sec();

	k_busy_wait((uint32_t)MAX(us, 1));
}
