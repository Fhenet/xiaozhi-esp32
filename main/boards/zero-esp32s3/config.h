#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

// TEMPORARY: only the zero-mic-loopback-test branch enables this standalone test.
// Rebuild trigger after fixing the dedicated workflow's variant selection.
#define ZERO_MIC_LOOPBACK_TEST 1

// ================= AUDIO =================

#define AUDIO_INPUT_SAMPLE_RATE 16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

#define AUDIO_I2S_METHOD_SIMPLEX

#ifdef AUDIO_I2S_METHOD_SIMPLEX

// Proposed I2S wiring for the INMP441 microphone.
#define AUDIO_I2S_MIC_GPIO_WS GPIO_NUM_40
#define AUDIO_I2S_MIC_GPIO_SCK GPIO_NUM_42
#define AUDIO_I2S_MIC_GPIO_DIN GPIO_NUM_41

// Proposed I2S wiring for the MAX98357A-compatible amplifier.
// Confirm the exact amplifier module and wiring before powering the board.
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_21
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_47
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_18

#endif

// ================= LED =================

// The onboard LED is not used for ZERO's emotional status indicator.
#define BUILTIN_LED_GPIO GPIO_NUM_NC

// Proposed data pin for the single PL9823 RGB LED.
// Driver/timing compatibility still needs to be verified on hardware.
#define ZERO_STATUS_LED_GPIO GPIO_NUM_6

// ================= BUTTONS / ENCODER =================

#define BOOT_BUTTON_GPIO GPIO_NUM_0
// External momentary listen toggle button (GPIO wiring reserved; handler integration pending).
#define ZERO_LISTEN_BUTTON_GPIO GPIO_NUM_14
#define TOUCH_BUTTON_GPIO GPIO_NUM_NC
#define VOLUME_UP_BUTTON_GPIO GPIO_NUM_NC
#define VOLUME_DOWN_BUTTON_GPIO GPIO_NUM_NC

// Proposed KY-040 rotary encoder pins.
// The encoder must not control Xiaozhi screen expressions.
#define ZERO_ENCODER_A_GPIO GPIO_NUM_4
#define ZERO_ENCODER_B_GPIO GPIO_NUM_5
#define ZERO_ENCODER_SW_GPIO GPIO_NUM_7

// ================= DISPLAY =================

// ST7789 IPS - 240 x 240, 7-pin module (no exposed CS).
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

// 7-pin ST7789: MOSI=11, SCLK=12, DC=9, RST=8; CS is not exposed.
#define DISPLAY_MOSI_PIN GPIO_NUM_11
#define DISPLAY_CLK_PIN GPIO_NUM_12
#define DISPLAY_DC_PIN GPIO_NUM_9
#define DISPLAY_RST_PIN GPIO_NUM_8
#define DISPLAY_CS_PIN GPIO_NUM_NC

// Backlight is wired directly to 3.3V.
#define DISPLAY_BACKLIGHT_PIN GPIO_NUM_NC
#define DISPLAY_BACKLIGHT_OUTPUT_INVERT false

// The 7-pin ST7789 configuration uses SPI mode 3.
#define DISPLAY_SPI_MODE 3

#endif // _BOARD_CONFIG_H_

// Rebuild isolated loopback test after raw low-16-bit alignment diagnostic.
