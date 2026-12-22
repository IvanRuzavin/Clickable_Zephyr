/*
 * Which Zephyr peripheral serves a mikroSDK pin.
 * mikroSDK drivers pick a peripheral from the pins they are given
 * (e.g. SCK = PA5 -> SPI1). Every entry's node label must be enabled in the
 * board devicetree (with matching pinctrl).
 *
 *   X(<key pin>, <devicetree node label>[, <extra>])
 * SPI key = SCK, I2C key = SCL, UART key = TX, ADC key = analog pin (+ channel),
 * PWM key = PWM pin (+ timer channel, index in the pwm node's pinctrl-0).
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef _MIKROSDK_BOARD_MAP_H_
#define _MIKROSDK_BOARD_MAP_H_

#define MIKROSDK_SPI_MAP(X)  X(GPIO_PA5, spi1) X(GPIO_PC10, spi3)
#define MIKROSDK_I2C_MAP(X)  X(GPIO_PB10, i2c2)
#define MIKROSDK_UART_MAP(X) X(GPIO_PA2, usart2) X(GPIO_PB6, usart1) X(GPIO_PD8, usart3)
#define MIKROSDK_ADC_MAP(X)  X(GPIO_PC4, adc1, 14) X(GPIO_PC5, adc1, 15) \
			     X(GPIO_PB0, adc1, 8)  X(GPIO_PB1, adc1, 9)
#define MIKROSDK_PWM_MAP(X)  X(GPIO_PE9, mikrosdk_pwm_tim1, 1, 0) X(GPIO_PD12, mikrosdk_pwm_tim4, 1, 0) \
			     X(GPIO_PC6, mikrosdk_pwm_tim3, 1, 0) X(GPIO_PC9, mikrosdk_pwm_tim8, 4, 0)

#endif
