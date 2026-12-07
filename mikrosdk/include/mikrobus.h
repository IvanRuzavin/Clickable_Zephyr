/* mikroSDK 2.0 mikrobus.h (identical macros). */
#ifndef _MIKROBUS_H_
#define _MIKROBUS_H_

#define MIKROBUS_AN   AN
#define MIKROBUS_RST  RST
#define MIKROBUS_CS   CS
#define MIKROBUS_SCK  SCK
#define MIKROBUS_MISO MISO
#define MIKROBUS_MOSI MOSI
#define MIKROBUS_PWM  PWM
#define MIKROBUS_INT  INT
#define MIKROBUS_RX   RX
#define MIKROBUS_TX   TX
#define MIKROBUS_SCL  SCL
#define MIKROBUS_SDA  SDA

#define MIKROBUS(index, pinout)      MIKROBUS_IMPL(index, pinout)
#define MIKROBUS_IMPL(index, pinout) MIKROBUS_##index##_##pinout

#endif /* _MIKROBUS_H_ */
