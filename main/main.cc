#include <esp_log.h>
#include <esp_err.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <driver/gpio.h>
#include <esp_event.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sdkconfig.h>
#include <esp_timer.h>

#if CONFIG_BOARD_TYPE_ZERO_ESP32S3
#include "boards/zero-esp32s3/config.h"
#endif

#ifdef ZERO_MIC_LOOPBACK_TEST
#ifndef ZERO_MIC_PCM_SHIFT
#define ZERO_MIC_PCM_SHIFT 12
#endif
#include <algorithm>
#include <vector>
#include "audio/codecs/no_audio_codec.h"

#define TAG "ZERO_MIC_LOOPBACK"

static void RunZeroMicLoopbackTest() {
    ESP_LOGI(TAG, "Temporary ZERO microphone loopback test starting");
    ESP_LOGI(TAG, "INMP441: WS=%d SCK=%d SD=%d slot=LEFT pcm_shift=%d",
             AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_SCK,
             AUDIO_I2S_MIC_GPIO_DIN, ZERO_MIC_PCM_SHIFT);

    // Same GPIOs and LEFT slot as the normal ZERO board codec.
    static NoAudioCodecSimplex codec(
        16000, 16000,
        AUDIO_I2S_SPK_GPIO_BCLK,
        AUDIO_I2S_SPK_GPIO_LRCK,
        AUDIO_I2S_SPK_GPIO_DOUT,
        I2S_STD_SLOT_LEFT,
        AUDIO_I2S_MIC_GPIO_SCK,
        AUDIO_I2S_MIC_GPIO_WS,
        AUDIO_I2S_MIC_GPIO_DIN,
        I2S_STD_SLOT_LEFT
    );

    codec.Start();
    const int saved_volume = codec.output_volume();
    codec.SetOutputVolume(30);

    constexpr size_t kBlockSamples = 160;
    constexpr size_t kDelaySamples = 2400;  // 150 ms at 16 kHz
    std::vector<int16_t> input(kBlockSamples, 0);
    std::vector<int16_t> output(kBlockSamples, 0);
    std::vector<int16_t> delay_line(kDelaySamples, 0);
    size_t delay_position = 0;
    uint32_t reads_ok = 0;
    uint32_t reads_empty = 0;

    AudioCodec& audio = codec;
    audio.EnableInput(true);
    audio.EnableOutput(true);
    ESP_LOGI(TAG, "LOOPBACK_ACTIVE delay_ms=150 volume=30 duration_s=45");
    ESP_LOGI(TAG, "Speak near the INMP441; audio should return through the speaker.");

    const int64_t start = esp_timer_get_time();
    int64_t last_log = start;
    while (esp_timer_get_time() - start < 45000000) {
        if (audio.InputData(input)) {
            ++reads_ok;
        } else {
            ++reads_empty;
            std::fill(input.begin(), input.end(), 0);
        }

        for (size_t i = 0; i < kBlockSamples; ++i) {
            output[i] = delay_line[delay_position];
            delay_line[delay_position] = input[i];
            delay_position = (delay_position + 1) % delay_line.size();
        }
        audio.OutputData(output);

        const int64_t now = esp_timer_get_time();
        if (now - last_log >= 1000000) {
            ESP_LOGI(TAG, "LOOPBACK_STATUS reads_ok=%lu reads_empty=%lu",
                     static_cast<unsigned long>(reads_ok),
                     static_cast<unsigned long>(reads_empty));
            last_log = now;
        }
    }

    audio.EnableInput(false);
    audio.EnableOutput(false);
    codec.SetOutputVolume(saved_volume);
    ESP_LOGI(TAG, "LOOPBACK_FINISHED settings_restored=true");
}
#else
#include "application.h"
#endif

#define TAG_MAIN "main"

extern "C" void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG_MAIN, "Erasing NVS flash to fix corruption");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

#ifdef ZERO_MIC_LOOPBACK_TEST
    RunZeroMicLoopbackTest();
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
#else
    auto& app = Application::GetInstance();
    app.Initialize();
    app.Run();
#endif
}
