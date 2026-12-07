/*
 * mikroSDK board.h for Clicker 4 for STM32F407VG.
 * Pin mapping copied from mikroSDK 2.0 (bsp/board/include/boards/clicker_4_for_stm32f4/board.h).
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef _BOARD_H_
#define _BOARD_H_

#ifdef __cplusplus
extern "C" {
#endif

#define BOARD_REV_MAJOR (1)
#define BOARD_REV_MINOR (01)
#define BOARD_NAME "Clicker 4 for STM32F407VG"

#include "drv_name.h"
#include "mikrobus.h"

#define MIKROBUS_1 1
#define MIKROBUS_1_AN GPIO_PC4
#define MIKROBUS_1_RST GPIO_PC15
#define MIKROBUS_1_CS GPIO_PA4
#define MIKROBUS_1_SCK GPIO_PA5
#define MIKROBUS_1_MISO GPIO_PA6
#define MIKROBUS_1_MOSI GPIO_PA7
#define MIKROBUS_1_PWM GPIO_PE9
#define MIKROBUS_1_INT GPIO_PD0
#define MIKROBUS_1_RX GPIO_PA3
#define MIKROBUS_1_TX GPIO_PA2
#define MIKROBUS_1_SCL GPIO_PB10
#define MIKROBUS_1_SDA GPIO_PB11

#define MIKROBUS_2 2
#define MIKROBUS_2_AN GPIO_PC5
#define MIKROBUS_2_RST GPIO_PE7
#define MIKROBUS_2_CS GPIO_PE8
#define MIKROBUS_2_SCK GPIO_PA5
#define MIKROBUS_2_MISO GPIO_PA6
#define MIKROBUS_2_MOSI GPIO_PA7
#define MIKROBUS_2_PWM GPIO_PD12
#define MIKROBUS_2_INT GPIO_PB2
#define MIKROBUS_2_RX GPIO_PB7
#define MIKROBUS_2_TX GPIO_PB6
#define MIKROBUS_2_SCL GPIO_PB10
#define MIKROBUS_2_SDA GPIO_PB11

#define MIKROBUS_3 3
#define MIKROBUS_3_AN GPIO_PB0
#define MIKROBUS_3_RST GPIO_PD11
#define MIKROBUS_3_CS GPIO_PD13
#define MIKROBUS_3_SCK GPIO_PA5
#define MIKROBUS_3_MISO GPIO_PA6
#define MIKROBUS_3_MOSI GPIO_PA7
#define MIKROBUS_3_PWM GPIO_PC6
#define MIKROBUS_3_INT GPIO_PC7
#define MIKROBUS_3_RX GPIO_PB7
#define MIKROBUS_3_TX GPIO_PB6
#define MIKROBUS_3_SCL GPIO_PB10
#define MIKROBUS_3_SDA GPIO_PB11

#define MIKROBUS_4 4
#define MIKROBUS_4_AN GPIO_PB1
#define MIKROBUS_4_RST GPIO_PD14
#define MIKROBUS_4_CS GPIO_PD15
#define MIKROBUS_4_SCK GPIO_PC10
#define MIKROBUS_4_MISO GPIO_PC11
#define MIKROBUS_4_MOSI GPIO_PC12
#define MIKROBUS_4_PWM GPIO_PC9
#define MIKROBUS_4_INT GPIO_PB14
#define MIKROBUS_4_RX GPIO_PD9
#define MIKROBUS_4_TX GPIO_PD8
#define MIKROBUS_4_SCL GPIO_PB10
#define MIKROBUS_4_SDA GPIO_PB11

// LEDs
#define LED_1 GPIO_PC8
#define LED_2 GPIO_PA8
#define LED_3 GPIO_PB13
#define LED_4 GPIO_PB5
#define LED_5 GPIO_PB15
#define LED_6 GPIO_PA10

// Buttons
#define BUTTON_1 GPIO_PE10
#define BUTTON_2 GPIO_PE11
#define BUTTON_3 GPIO_PE12
#define BUTTON_4 GPIO_PE13
#define BUTTON_5 GPIO_PB12
#define BUTTON_6 GPIO_PD10

/* No USB-UART on this board: log output goes to the Zephyr console instead
 * (USART3 on mikroBUS 4, or RTT with `-S rtt-console`). */
#define USB_UART_TX HAL_PIN_NC
#define USB_UART_RX HAL_PIN_NC

#ifdef __cplusplus
}
#endif
#endif /* _BOARD_H_ */
