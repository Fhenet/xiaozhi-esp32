#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

// ================= AUDIO =================

#define AUDIO_INPUT_SAMPLE_RATE 16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

#define AUDIO_I2S_METHOD_SIMPLEX

#ifdef AUDIO_I2S_METHOD_SIMPLEX

#define AUDIO_I2S_MIC_GPIO_WS GPIO_NUM_40
#define AUDIO_I2S_MIC_GPIO_SCK GPIO_NUM_42
#define AUDIO_I2S_MIC_GPIO_DIN GPIO_NUM_41
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_21
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_47
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_18

#endif

// ================= LED =================

// No utilizamos el LED integrado de la placa.
#define BUILTIN_LED_GPIO GPIO_NUM_NC

// ================= BOTONES =================

#define BOOT_BUTTON_GPIO GPIO_NUM_0
#define TOUCH_BUTTON_GPIO GPIO_NUM_NC
#define VOLUME_UP_BUTTON_GPIO GPIO_NUM_NC
#define VOLUME_DOWN_BUTTON_GPIO GPIO_NUM_NC

// ================= PANTALLA =================

// ST7789 IPS - 240 x 240 - 7 pines

#define LCD_TYPE_ST7789_SERIAL

#define DISPLAY_WIDTH 240
#define DISPLAY_HEIGHT 240

#define DISPLAY_MIRROR_X false
#define DISPLAY_MIRROR_Y false
#define DISPLAY_SWAP_XY false
#define DISPLAY_INVERT_COLOR true
#define DISPLAY_RGB_ORDER LCD_RGB_ELEMENT_ORDER_RGB

#define DISPLAY_OFFSET_X 0
#define DISPLAY_OFFSET_Y 0

// Conexiones de pantalla ZERO (conserva el pinout validado en Wokwi)
// MOSI=11, SCLK=12, CS=10, DC=9, RST=8

#define DISPLAY_MOSI_PIN GPIO_NUM_11
#define DISPLAY_CLK_PIN GPIO_NUM_12
#define DISPLAY_DC_PIN GPIO_NUM_9
#define DISPLAY_RST_PIN GPIO_NUM_8

// Iluminación de pantalla
#define DISPLAY_BACKLIGHT_PIN GPIO_NUM_NC // Backlight not PWM-controlled until its wiring is confirmed
#define DISPLAY_BACKLIGHT_OUTPUT_INVERT false

// Sin CS
#define DISPLAY_CS_PIN GPIO_NUM_10

#define DISPLAY_SPI_MODE 0

#endif // _BOARD_CONFIG_H_
