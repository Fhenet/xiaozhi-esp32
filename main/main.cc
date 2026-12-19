#include <esp_log.h>
#include <esp_err.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <driver/gpio.h>
#include <esp_event.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sdkconfig.h>

#if CONFIG_BOARD_TYPE_ZERO_ESP32S3
#include "boards/zero-esp32s3/config.h"
#endif

#ifdef ZERO_MIC_LOOPBACK_TEST
#include <algorithm>
#include <vector>
#include <esp_timer.h>
#include "audio/codecs/no_audio_codec.h"

#define TAG "ZERO_MIC_LOOPBACK"

static void RunZeroMicLoopbackTest() {
    ESP_LOGI(TAG, "Temporary microphone loopback test starting");
    ESP_LOGI(TAG, "No Wi-Fi, Xiaozhi server, or normal application will be started");

    // Use 16 kHz on both sides so the mic samples can be monitored without resampling.
    // This constructor uses the same GPIO pins and LEFT slots as ZERO's normal board codec.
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
    codec.SetOutputVolume(35);  // Low, temporary monitoring level; restored at test end.

    constexpr size_t kBlockSamples = 160;         // 10 ms at 16 kHz
    constexpr size_t kDelaySamples = 2400;        // 150 ms at 16 kHz
    constexpr int64_t kTestDurationUs = 45000000; // 45 seconds

    std::vector<int16_t> input(kBlockSamples, 0);
    std::vector<int16_t> output(kBlockSamples, 0);
    std::vector<int16_t> delay_line(kDelaySamples, 0);
    size_t delay_position = 0;
    uint32_t read_ok = 0;
    uint32_t read_fail = 0;

    // Call through the public AudioCodec interface; NoAudioCodec overrides these
    // methods as protected implementation details.
    AudioCodec& audio = codec;
    audio.EnableInput(true);
    audio.EnableOutput(true);
    ESP_LOGI(TAG, "LOOPBACK_ACTIVE delay_ms=150 volume=35%% duration_s=45");
    ESP_LOGI(TAG, "Speak near the INMP441; your voice should return through the speaker.");

    const int64_t start_time = esp_timer_get_time();
    int64_t last_status_time = start_time;

    while (esp_timer_get_time() - start_time < kTestDurationUs) {
        if (codec.InputData(input)) {
            ++read_ok;
        } else {
            ++read_fail;
            std::fill(input.begin(), input.end(), 0);
        }

        // Read-before-write circular buffer: output is delayed by 150 ms.
        for (size_t i = 0; i < kBlockSamples; ++i) {
            output[i] = delay_line[delay_position];
            delay_line[delay_position] = input[i];
            delay_position = (delay_position + 1) % delay_line.size();
        }

        codec.OutputData(output);

        const int64_t now = esp_timer_get_time();
        if (now - last_status_time >= 1000000) {
            ESP_LOGI(TAG, "LOOPBACK_STATUS mic_reads_ok=%lu mic_read_fail=%lu",
                     static_cast<unsigned long>(read_ok),
                     static_cast<unsigned long>(read_fail));
            last_status_time = now;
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
    // Initialize NVS flash for WiFi configuration and saved audio volume.
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG_MAIN, "Erasing NVS flash to fix corruption");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

#ifdef ZERO_MIC_LOOPBACK_TEST
    RunZeroMicLoopbackTest();
    // Keep the temporary test firmware idle after the 45-second monitor window.
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
#else
    auto& app = Application::GetInstance();
    app.Initialize();
    app.Run();  // This function runs the main event loop and never returns
#endif
}
