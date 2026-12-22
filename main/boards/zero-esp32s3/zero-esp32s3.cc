#include "wifi_board.h"
#include "codecs/no_audio_codec.h"
#include "display/lcd_display.h"
#include "application.h"
#include "button.h"
#include "knob.h"
#include "led/led.h"
#include "config.h"

#include <led_strip.h>
#include <algorithm>
#include <cstring>
#include <string>
#include <ctime>

#include <esp_log.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <driver/spi_master.h>

#define TAG "ZeroEsp32s3"

// Temporary diagnostics for the ZERO Wi-Fi cache panic. This only reports
// heap integrity and internal-memory headroom; it does not change allocation policy.
static void LogZeroHeap(const char* stage) {
    const size_t free_internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const size_t largest_internal = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const bool intact = heap_caps_check_integrity_all(true);
    ESP_LOGI(TAG, "HEAP[%s]: integrity=%s internal_free=%u largest_internal=%u",
             stage, intact ? "OK" : "CORRUPT",
             static_cast<unsigned>(free_internal), static_cast<unsigned>(largest_internal));
}

// The display backlight is wired directly to 3.3V. The 7-pin ST7789 module
// does not expose CS, so the panel is configured without a CS GPIO.
class ZeroFixedBacklight : public Backlight {
protected:
    void SetBrightnessImpl(uint8_t) override {}
};

// PL9823-compatible single-pixel status LED. Timing/color order must be
// verified with the actual LED module before treating this driver as final.
class ZeroEmotionLed : public Led {
public:
    explicit ZeroEmotionLed(gpio_num_t gpio) {
        if (gpio == GPIO_NUM_NC) {
            return;
        }

        led_strip_config_t strip_config = {};
        strip_config.strip_gpio_num = gpio;
        strip_config.max_leds = 1;
        strip_config.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;
        strip_config.led_model = LED_MODEL_WS2812;

        led_strip_rmt_config_t rmt_config = {};
        rmt_config.resolution_hz = 10 * 1000 * 1000;
        ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &strip_));
        led_strip_clear(strip_);
    }

    ~ZeroEmotionLed() override {
        if (strip_ != nullptr) {
            led_strip_del(strip_);
        }
    }

    void OnStateChanged() override {}

    void SetEmotion(const char* emotion) override {
        if (strip_ == nullptr || emotion == nullptr) {
            return;
        }

        // Keep the LED semantic channel independent from Xiaozhi's face/GIF renderer.
        uint8_t r = 20, g = 14, b = 0;  // neutral: warm yellow
        if (strcmp(emotion, "thinking") == 0 || strcmp(emotion, "curious") == 0 ||
            strcmp(emotion, "curiosity") == 0) {
            r = 0; g = 20; b = 0;       // thinking/curious: green
        } else if (strcmp(emotion, "angry") == 0 || strcmp(emotion, "anger") == 0 ||
                   strcmp(emotion, "mad") == 0) {
            r = 24; g = 0; b = 0;       // angry: red
        } else if (strcmp(emotion, "love") == 0 || strcmp(emotion, "loving") == 0 ||
                   strcmp(emotion, "romantic") == 0 || strcmp(emotion, "in-love") == 0) {
            r = 24; g = 0; b = 8;       // love: pink
        } else if (strcmp(emotion, "sarcastic") == 0 || strcmp(emotion, "sarcasm") == 0 ||
                   strcmp(emotion, "ironic") == 0) {
            r = 10; g = 0; b = 24;      // sarcastic: violet
        }

        led_strip_set_pixel(strip_, 0, r, g, b);
        led_strip_refresh(strip_);
    }

private:
    led_strip_handle_t strip_ = nullptr;
};

class ZeroEsp32s3 : public WifiBoard {
private:
    Button boot_button_;
    Button listen_button_;
    Button encoder_button_;
    Knob encoder_;
    ZeroEmotionLed status_led_;
    Display* display_ = nullptr;
    esp_lcd_panel_io_handle_t panel_io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;

    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = DISPLAY_MOSI_PIN;
        buscfg.miso_io_num = GPIO_NUM_NC;
        buscfg.sclk_io_num = DISPLAY_CLK_PIN;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz =
            DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);

        ESP_ERROR_CHECK(
            spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO)
        );
    }

    void InitializeDisplay() {
        ESP_LOGI(TAG, "Initializing ST7789 display");

        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS_PIN;
        io_config.dc_gpio_num = DISPLAY_DC_PIN;
        io_config.spi_mode = DISPLAY_SPI_MODE;
        io_config.pclk_hz = 40 * 1000 * 1000;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;

        ESP_ERROR_CHECK(
            esp_lcd_new_panel_io_spi(
                SPI3_HOST, &io_config, &panel_io_
            )
        );

        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST_PIN;
        panel_config.rgb_ele_order = DISPLAY_RGB_ORDER;
        panel_config.bits_per_pixel = 16;

        ESP_ERROR_CHECK(
            esp_lcd_new_panel_st7789(
                panel_io_, &panel_config, &panel_
            )
        );

        ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_));
        ESP_ERROR_CHECK(esp_lcd_panel_init(panel_));

        ESP_ERROR_CHECK(
            esp_lcd_panel_invert_color(panel_, DISPLAY_INVERT_COLOR)
        );

        ESP_ERROR_CHECK(
            esp_lcd_panel_swap_xy(panel_, DISPLAY_SWAP_XY)
        );

        ESP_ERROR_CHECK(
            esp_lcd_panel_mirror(
                panel_, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y
            )
        );

        ESP_ERROR_CHECK(
            esp_lcd_panel_disp_on_off(panel_, true)
        );

        display_ = new SpiLcdDisplay(
            panel_io_,
            panel_,
            DISPLAY_WIDTH,
            DISPLAY_HEIGHT,
            DISPLAY_OFFSET_X,
            DISPLAY_OFFSET_Y,
            DISPLAY_MIRROR_X,
            DISPLAY_MIRROR_Y,
            DISPLAY_SWAP_XY
        );

        ESP_LOGI(TAG, "ST7789 initialized");
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();

            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }

            app.ToggleChatState();
        });

        // External momentary button: one click starts listening; the next stops it.
        // It is intentionally separate from BOOT, which remains available for Wi-Fi setup/programming.
        listen_button_.OnClick([]() {
            Application::GetInstance().ToggleChatState();
        });

        // KY-040 push switch: show the synchronized local time without changing chat state.
        encoder_button_.OnClick([this]() {
            Application::GetInstance().WakeFromIdle();
            const std::time_t now = std::time(nullptr);
            std::tm local_time = {};
            char time_text[16] = {};
            if (now > 0 && localtime_r(&now, &local_time) != nullptr) {
                std::strftime(time_text, sizeof(time_text), "%H:%M", &local_time);
                GetDisplay()->ShowNotification(std::string("Hora: ") + time_text, 5000);
            } else {
                GetDisplay()->ShowNotification("Hora no sincronizada", 3000);
            }
        });

        // KY-040 rotation adjusts speaker volume only; it never changes screen expressions.
        encoder_.OnRotate([this](bool clockwise) {
            Application::GetInstance().WakeFromIdle();
            Application::GetInstance().Schedule([this, clockwise]() {
                auto codec = GetAudioCodec();
                if (codec == nullptr) {
                    return;
                }

                const int delta = clockwise ? 5 : -5;
                const int volume = std::clamp(codec->output_volume() + delta, 0, 100);
                codec->SetOutputVolume(volume);

                const std::string message = "Volumen: " + std::to_string(volume) + "%";
                GetDisplay()->ShowNotification(message, 1200);
            });
        });
    }

public:
    ZeroEsp32s3()
        : boot_button_(BOOT_BUTTON_GPIO),
          listen_button_(ZERO_LISTEN_BUTTON_GPIO),
          encoder_button_(ZERO_ENCODER_SW_GPIO),
          encoder_(ZERO_ENCODER_A_GPIO, ZERO_ENCODER_B_GPIO),
          status_led_(ZERO_STATUS_LED_GPIO) {
        LogZeroHeap("before_spi");
        InitializeSpi();
        LogZeroHeap("after_spi");
        InitializeDisplay();
        LogZeroHeap("after_display");
        InitializeButtons();
        LogZeroHeap("after_buttons");

        GetBacklight()->RestoreBrightness();

        ESP_LOGI(TAG, "ZERO board initialized");
    }

    virtual AudioCodec* GetAudioCodec() override {
        static NoAudioCodecSimplex audio_codec(
            AUDIO_INPUT_SAMPLE_RATE,
            AUDIO_OUTPUT_SAMPLE_RATE,

            AUDIO_I2S_SPK_GPIO_BCLK,
            AUDIO_I2S_SPK_GPIO_LRCK,
            AUDIO_I2S_SPK_GPIO_DOUT,
            I2S_STD_SLOT_LEFT,

            AUDIO_I2S_MIC_GPIO_SCK,
            AUDIO_I2S_MIC_GPIO_WS,
            AUDIO_I2S_MIC_GPIO_DIN,
            I2S_STD_SLOT_LEFT,
            true  // Capture 16-bit PCM from a 32-bit I2S slot, like the reference project.
        );

        return &audio_codec;
    }

    virtual Display* GetDisplay() override {
        return display_;
    }

    virtual Led* GetLed() override {
        return &status_led_;
    }

    virtual Backlight* GetBacklight() override {
        static ZeroFixedBacklight backlight;

        return &backlight;
    }
};

DECLARE_BOARD(ZeroEsp32s3);
// Keep ZERO in the changed-board CI matrix when validating firmware updates.
