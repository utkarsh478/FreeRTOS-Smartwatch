#ifndef __SSD1306_CONF_H__
#define __SSD1306_CONF_H__

/* MCU family: pulls in stm32f4xx_hal.h */
#define STM32F4

/* Bus: I2C1 on PB8 (SCL) / PB9 (SDA), handle created by CubeMX in main.c */
#define SSD1306_USE_I2C
#define SSD1306_I2C_PORT        hi2c1
#define SSD1306_I2C_ADDR        (0x3C << 1) // address of oled  0x78

/* Only the fonts the screens use (each costs flash) */
#define SSD1306_INCLUDE_FONT_7x10
#define SSD1306_INCLUDE_FONT_11x18
#define SSD1306_INCLUDE_FONT_16x26

/* 1.3" modules often use the SH1106 controller: if the picture is shifted
 * and the right edge shows garbage, uncomment this. */
/* #define SSD1306_X_OFFSET 2 */

#endif /* __SSD1306_CONF_H__ */
