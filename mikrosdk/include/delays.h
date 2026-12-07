/*
 * mikroSDK core-package delays for Zephyr.
 * Millisecond delays SLEEP (other threads keep running); microsecond delays busy-wait.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef __DELAYS_H__
#define __DELAYS_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void Delay_Cyc(uint32_t cycles_div_by_10);
void Delay_us(uint32_t time_us);
void Delay_ms(uint32_t time_ms);
void Delay_Advanced_ms(uint32_t time_ms, uint32_t current_fosc_khz);

#define Delay_1us()    Delay_us(1)
#define Delay_5us()    Delay_us(5)
#define Delay_6us()    Delay_us(6)
#define Delay_9us()    Delay_us(9)
#define Delay_10us()   Delay_us(10)
#define Delay_22us()   Delay_us(22)
#define Delay_50us()   Delay_us(50)
#define Delay_55us()   Delay_us(55)
#define Delay_60us()   Delay_us(60)
#define Delay_64us()   Delay_us(64)
#define Delay_70us()   Delay_us(70)
#define Delay_80us()   Delay_us(80)
#define Delay_410us()  Delay_us(410)
#define Delay_480us()  Delay_us(480)
#define Delay_500us()  Delay_us(500)
#define Delay_5500us() Delay_us(5500)
#define Delay_1ms()    Delay_ms(1)
#define Delay_5ms()    Delay_ms(5)
#define Delay_8ms()    Delay_ms(8)
#define Delay_10ms()   Delay_ms(10)
#define Delay_100ms()  Delay_ms(100)
#define Delay_1sec()   Delay_ms(1000)

#ifdef __cplusplus
}
#endif
#endif /* __DELAYS_H__ */
