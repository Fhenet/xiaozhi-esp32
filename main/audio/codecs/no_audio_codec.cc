// ZERO normal firmware rebuild marker: retain mic #16 alignment and DC filter settings.
#include "no_audio_codec.h"

#include <esp_log.h>
#include <esp_timer.h>
#include <cmath>
#include <cstdint>
#include <cstring>

#define TAG "NoAudioCodec"

// ZERO INMP441: preserve the upper 24-bit microphone payload in the 32-bit I2S slot.
// The previous shift=11 attenuated the already small decoded samples by another 8x.
#ifndef ZERO_MIC_PCM_SHIFT
#define ZERO_MIC_PCM_SHIFT 8
#endif

// Keep the tested DC blocker enabled in the normal ZERO firmware as well.
#ifndef ZERO_MIC_DC_FILTER
#define ZERO_MIC_DC_FILTER 1
#endif


NoAudioCodec::~NoAudioCodec() {
    if (rx_handle_ != nullptr) {
        ESP_ERROR_CHECK(i2s_channel_disable(rx_handle_));
    }
    if (tx_handle_ != nullptr) {
        ESP_ERROR_CHECK(i2s_channel_disable(tx_handle_));
    }
}

NoAudioCodecDuplex::NoAudioCodecDuplex(int input_sample_rate, int output_sample_rate, gpio_num_t bclk, gpio_num_t ws, gpio_num_t dout, gpio_num_t din) {
    duplex_ = true;
    input_sample_rate_ = input_sample_rate;
    output_sample_rate_ = output_sample_rate;

    i2s_chan_config_t chan_cfg = {
        .id = XIAOZHI_I2S_PORT(0),
        .role = I2S_ROLE_MASTER,
        .dma_desc_num = AUDIO_CODEC_DMA_DESC_NUM,
        .dma_frame_num = AUDIO_CODEC_DMA_FRAME_NUM,
        .auto_clear_after_cb = true,
        .auto_clear_before_cb = false,
        .intr_priority = 0,
    };
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &tx_handle_, &rx_handle_));

    i2s_std_config_t std_cfg = {
        .clk_cfg = {
            .sample_rate_hz = (uint32_t)output_sample_rate_,
            .clk_src = I2S_CLK_SRC_DEFAULT,
#if SOC_I2S_HW_VERSION_2
            .ext_clk_freq_hz = 0,
#endif
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,

        },
        .slot_cfg = {
            .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_MONO,
            .slot_mask = I2S_STD_SLOT_LEFT,
            .ws_width = I2S_DATA_BIT_WIDTH_32BIT,
            .ws_pol = false,
            .bit_shift = true,
#if SOC_I2S_HW_VERSION_2
            .left_align = true,
            .big_endian = false,
            .bit_order_lsb = false
#endif

        },
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = bclk,
            .ws = ws,
            .dout = dout,
            .din = din,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false
            }
        }
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_handle_, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_handle_, &std_cfg));
    ESP_LOGI(TAG, "Duplex channels created");
}


NoAudioCodecSimplex::NoAudioCodecSimplex(int input_sample_rate, int output_sample_rate, gpio_num_t spk_bclk, gpio_num_t spk_ws, gpio_num_t spk_dout, gpio_num_t mic_sck, gpio_num_t mic_ws, gpio_num_t mic_din) {
    duplex_ = false;
    input_sample_rate_ = input_sample_rate;
    output_sample_rate_ = output_sample_rate;
    mic_16bit_input_ = mic_16bit_input;

    // Create a new channel for speaker
    i2s_chan_config_t chan_cfg = {
        .id = XIAOZHI_I2S_PORT(0),
        .role = I2S_ROLE_MASTER,
        .dma_desc_num = AUDIO_CODEC_DMA_DESC_NUM,
        .dma_frame_num = AUDIO_CODEC_DMA_FRAME_NUM,
        .auto_clear_after_cb = true,
        .auto_clear_before_cb = false,
        .intr_priority = 0,
    };
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &tx_handle_, nullptr));

    i2s_std_config_t std_cfg = {
        .clk_cfg = {
            .sample_rate_hz = (uint32_t)output_sample_rate_,
            .clk_src = I2S_CLK_SRC_DEFAULT,
#if SOC_I2S_HW_VERSION_2
            .ext_clk_freq_hz = 0,
#endif
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,

        },
        .slot_cfg = {
            .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_MONO,
            .slot_mask = I2S_STD_SLOT_LEFT,
            .ws_width = I2S_DATA_BIT_WIDTH_32BIT,
            .ws_pol = false,
            .bit_shift = true,
#if SOC_I2S_HW_VERSION_2
            .left_align = true,
            .big_endian = false,
            .bit_order_lsb = false
#endif

        },
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = spk_bclk,
            .ws = spk_ws,
            .dout = spk_dout,
            .din = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false
            }
        }
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_handle_, &std_cfg));

    // Create a new channel for MIC
    chan_cfg.id = XIAOZHI_I2S_PORT(1);
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, nullptr, &rx_handle_));
    std_cfg.clk_cfg.sample_rate_hz = (uint32_t)input_sample_rate_;
    std_cfg.gpio_cfg.bclk = mic_sck;
    std_cfg.gpio_cfg.ws = mic_ws;
    std_cfg.gpio_cfg.dout = I2S_GPIO_UNUSED;
    std_cfg.gpio_cfg.din = mic_din;
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_handle_, &std_cfg));
    ESP_LOGI(TAG, "Simplex channels created");
}

NoAudioCodecSimplex::NoAudioCodecSimplex(int input_sample_rate, int output_sample_rate, gpio_num_t spk_bclk, gpio_num_t spk_ws, gpio_num_t spk_dout, i2s_std_slot_mask_t spk_slot_mask, gpio_num_t mic_sck, gpio_num_t mic_ws, gpio_num_t mic_din, i2s_std_slot_mask_t mic_slot_mask, bool mic_16bit_input){
    duplex_ = false;
    input_sample_rate_ = input_sample_rate;
    output_sample_rate_ = output_sample_rate;

    // Create a new channel for speaker
    i2s_chan_config_t chan_cfg = {
        .id = XIAOZHI_I2S_PORT(0),
        .role = I2S_ROLE_MASTER,
        .dma_desc_num = AUDIO_CODEC_DMA_DESC_NUM,
        .dma_frame_num = AUDIO_CODEC_DMA_FRAME_NUM,
        .auto_clear_after_cb = true,
        .auto_clear_before_cb = false,
        .intr_priority = 0,
    };
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &tx_handle_, nullptr));

    i2s_std_config_t std_cfg = {
        .clk_cfg = {
            .sample_rate_hz = (uint32_t)output_sample_rate_,
            .clk_src = I2S_CLK_SRC_DEFAULT,
#if SOC_I2S_HW_VERSION_2
            .ext_clk_freq_hz = 0,
#endif
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,

        },
        .slot_cfg = {
            .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_MONO,
            .slot_mask = spk_slot_mask,
            .ws_width = I2S_DATA_BIT_WIDTH_32BIT,
            .ws_pol = false,
            .bit_shift = true,
#if SOC_I2S_HW_VERSION_2
            .left_align = true,
            .big_endian = false,
            .bit_order_lsb = false
#endif

        },
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = spk_bclk,
            .ws = spk_ws,
            .dout = spk_dout,
            .din = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false
            }
        }
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_handle_, &std_cfg));

    // Create a new channel for MIC
    chan_cfg.id = XIAOZHI_I2S_PORT(1);
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, nullptr, &rx_handle_));
    std_cfg.clk_cfg.sample_rate_hz = (uint32_t)input_sample_rate_;
    std_cfg.slot_cfg.slot_mask = mic_slot_mask;
    if (mic_16bit_input_) {
        // Keep the INMP441's 32-bit I2S slot, but let the driver deliver the
        // upper 16 bits directly as PCM instead of shifting 32-bit words in software.
        std_cfg.slot_cfg.data_bit_width = I2S_DATA_BIT_WIDTH_16BIT;
        std_cfg.slot_cfg.slot_bit_width = I2S_SLOT_BIT_WIDTH_32BIT;
        std_cfg.slot_cfg.ws_width = I2S_DATA_BIT_WIDTH_32BIT;
#if SOC_I2S_HW_VERSION_2
        std_cfg.slot_cfg.left_align = true;
#endif
    }
    std_cfg.gpio_cfg.bclk = mic_sck;
    std_cfg.gpio_cfg.ws = mic_ws;
    std_cfg.gpio_cfg.dout = I2S_GPIO_UNUSED;
    std_cfg.gpio_cfg.din = mic_din;
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_handle_, &std_cfg));
    ESP_LOGI(TAG, "Simplex channels created");
}

int NoAudioCodec::Write(const int16_t* data, int samples) {
    std::lock_guard<std::mutex> lock(data_if_mutex_);
    std::vector<int32_t> buffer(samples);

    // output_volume_: 0-100
    // volume_factor_: 0-65536
    int32_t volume_factor = pow(double(output_volume_) / 100.0, 2) * 65536;
    for (int i = 0; i < samples; i++) {
        int64_t temp = int64_t(data[i]) * volume_factor; // 使用 int64_t 进行乘法运算
        if (temp > INT32_MAX) {
            buffer[i] = INT32_MAX;
        } else if (temp < INT32_MIN) {
            buffer[i] = INT32_MIN;
        } else {
            buffer[i] = static_cast<int32_t>(temp);
        }
    }

    size_t bytes_written;
    ESP_ERROR_CHECK(i2s_channel_write(tx_handle_, buffer.data(), samples * sizeof(int32_t), &bytes_written, portMAX_DELAY));
    return bytes_written / sizeof(int32_t);
}

int NoAudioCodec::Read(int16_t* dest, int samples) {
    size_t bytes_read = 0;
    constexpr uint32_t kReadTimeoutMs = 200;

    if (mic_16bit_input_) {
        std::vector<int16_t> pcm_buffer(samples);
        const esp_err_t read_err = i2s_channel_read(
            rx_handle_, pcm_buffer.data(), samples * sizeof(int16_t), &bytes_read,
            kReadTimeoutMs);
        if (read_err != ESP_OK || bytes_read == 0) {
            return 0;
        }

        samples = bytes_read / sizeof(int16_t);
#if ZERO_MIC_DC_FILTER
        // Preserve the existing slow DC blocker; only the I2S sample extraction changes.
        static int64_t dc_estimate_q8 = 0;
        static bool dc_estimate_initialized = false;
#endif
        for (int i = 0; i < samples; ++i) {
            const int16_t sample = pcm_buffer[i];
#if ZERO_MIC_DC_FILTER
            const int64_t input_q8 = static_cast<int64_t>(sample) << 8;
            if (!dc_estimate_initialized) {
                dc_estimate_q8 = input_q8;
                dc_estimate_initialized = true;
            } else {
                dc_estimate_q8 += (input_q8 - dc_estimate_q8) >> 8;
            }
            const int32_t filtered = static_cast<int32_t>(sample) -
                                     static_cast<int32_t>(dc_estimate_q8 >> 8);
            dest[i] = static_cast<int16_t>(
                filtered > INT16_MAX ? INT16_MAX :
                (filtered < -INT16_MAX ? -INT16_MAX : filtered));
#else
            dest[i] = sample;
#endif
        }
        return samples;
    }

    std::vector<int32_t> bit32_buffer(samples);
    const int64_t read_start_us = esp_timer_get_time();
    const esp_err_t read_err = i2s_channel_read(
        rx_handle_, bit32_buffer.data(), samples * sizeof(int32_t), &bytes_read,
        kReadTimeoutMs);
    if (read_err != ESP_OK) {
        static uint32_t read_error_count = 0;
        if (++read_error_count <= 5 || read_error_count % 20 == 0) {
            ESP_LOGW(TAG,
                     "I2S_MIC_READ_ERROR err=%s(0x%x) bytes=%u requested=%u timeout_ms=%u count=%lu",
                     esp_err_to_name(read_err), static_cast<unsigned>(read_err),
                     static_cast<unsigned>(bytes_read),
                     static_cast<unsigned>(samples * sizeof(int32_t)),
                     static_cast<unsigned>(kReadTimeoutMs),
                     static_cast<unsigned long>(read_error_count));
        }
        return 0;
    }
    if (bytes_read == 0) {
        static uint32_t empty_read_count = 0;
        if (++empty_read_count <= 5 || empty_read_count % 20 == 0) {
            ESP_LOGW(TAG, "I2S_MIC_READ_EMPTY bytes=0 requested=%u count=%lu",
                     static_cast<unsigned>(samples * sizeof(int32_t)),
                     static_cast<unsigned long>(empty_read_count));
        }
        return 0;
    }

    const uint32_t read_duration_us = static_cast<uint32_t>(esp_timer_get_time() - read_start_us);
    samples = bytes_read / sizeof(int32_t);
    uint32_t raw_peak = 0;
    uint32_t raw_changed_samples = 0;
    uint32_t raw_delta_peak = 0;
    int32_t raw_min = INT32_MAX;
    int32_t raw_max = INT32_MIN;
    uint32_t pcm_peak = 0;
    uint32_t filtered_peak = 0;
    uint32_t nonzero_samples = 0;
    uint64_t pcm_sum_squares = 0;
    uint64_t filtered_sum_squares = 0;
#if ZERO_MIC_DC_FILTER
    // DC blocker implemented as x minus a slowly tracking DC estimate.
    // Q8 state preserves fractional precision and is seeded from the first
    // sample to avoid a startup transient being mistaken for microphone audio.
    static int64_t dc_estimate_q8 = 0;
    static bool dc_estimate_initialized = false;
#endif
    uint32_t raw_hash = 2166136261u;
    for (int i = 0; i < samples; i++) {
        const int32_t raw = bit32_buffer[i];
        const uint32_t raw_magnitude = static_cast<uint32_t>(raw < 0 ? -static_cast<int64_t>(raw) : raw);
        if (raw_magnitude > raw_peak) raw_peak = raw_magnitude;
        if (raw < raw_min) raw_min = raw;
        if (raw > raw_max) raw_max = raw;
        raw_hash = (raw_hash ^ static_cast<uint32_t>(raw)) * 16777619u;
        if (i > 0) {
            const int64_t delta = static_cast<int64_t>(raw) - bit32_buffer[i - 1];
            const uint32_t magnitude = static_cast<uint32_t>(delta < 0 ? -delta : delta);
            if (magnitude != 0) ++raw_changed_samples;
            if (magnitude > raw_delta_peak) raw_delta_peak = magnitude;
        }

        // The diagnostic firmware can sweep supported alignments without changing board wiring.
        const int32_t value = bit32_buffer[i] >> ZERO_MIC_PCM_SHIFT;
        const int16_t pcm_before_dc = (value > INT16_MAX) ? INT16_MAX
                                  : (value < -INT16_MAX) ? -INT16_MAX
                                  : static_cast<int16_t>(value);
        const uint32_t pcm_magnitude = static_cast<uint32_t>(
            pcm_before_dc < 0 ? -static_cast<int32_t>(pcm_before_dc) : pcm_before_dc);
        if (pcm_magnitude > pcm_peak) pcm_peak = pcm_magnitude;
        pcm_sum_squares += static_cast<uint64_t>(
            static_cast<int32_t>(pcm_before_dc) * static_cast<int32_t>(pcm_before_dc));

#if ZERO_MIC_DC_FILTER
        const int64_t input_q8 = static_cast<int64_t>(pcm_before_dc) << 8;
        if (!dc_estimate_initialized) {
            dc_estimate_q8 = input_q8;
            dc_estimate_initialized = true;
        } else {
            // 1/256 update per sample: high-pass corner is approximately
            // 10 Hz at 16 kHz, while preserving speech-band variation.
            dc_estimate_q8 += (input_q8 - dc_estimate_q8) >> 8;
        }
        const int32_t dc_estimate = static_cast<int32_t>(dc_estimate_q8 >> 8);
        const int32_t filtered = static_cast<int32_t>(pcm_before_dc) - dc_estimate;
        dest[i] = static_cast<int16_t>(
            filtered > INT16_MAX ? INT16_MAX : (filtered < -INT16_MAX ? -INT16_MAX : filtered));
#else
        dest[i] = pcm_before_dc;
#endif
        const uint32_t output_magnitude = static_cast<uint32_t>(
            dest[i] < 0 ? -static_cast<int32_t>(dest[i]) : dest[i]);
        if (output_magnitude > filtered_peak) filtered_peak = output_magnitude;
        filtered_sum_squares += static_cast<uint64_t>(
            static_cast<int32_t>(dest[i]) * static_cast<int32_t>(dest[i]));
        if (dest[i] != 0) ++nonzero_samples;
    }

    const uint32_t pcm_rms = samples > 0
        ? static_cast<uint32_t>(std::sqrt(static_cast<double>(pcm_sum_squares) / samples))
        : 0;
    const uint32_t filtered_rms = samples > 0
        ? static_cast<uint32_t>(std::sqrt(static_cast<double>(filtered_sum_squares) / samples))
        : 0;

    // Detect stale/repeated DMA blocks and whether reads are paced like 160 samples at 16 kHz (~10 ms).
    static uint32_t previous_block_hash = 0;
    static bool have_previous_block = false;
    static uint32_t identical_block_count = 0;
    if (have_previous_block && raw_hash == previous_block_hash) {
        ++identical_block_count;
    } else {
        identical_block_count = 0;
    }
    previous_block_hash = raw_hash;
    have_previous_block = true;

    // Diagnostic only: compare multiple signed alignments without changing PCM sent to AFE.
    // Use int64_t absolute values and double accumulation to avoid signed/unsigned RMS artifacts.
    static uint32_t diagnostic_read_count = 0;
    if (++diagnostic_read_count >= 100) {
        diagnostic_read_count = 0;
        constexpr int kShifts[] = {0, 4, 8, 11, 12, 16};
        uint32_t candidate_peaks[6] = {};
        double candidate_squares[6] = {};
        for (int i = 0; i < samples; ++i) {
            const int32_t raw = bit32_buffer[i];
            for (int j = 0; j < 6; ++j) {
                const int32_t candidate = raw >> kShifts[j];
                const int64_t magnitude = candidate < 0 ? -static_cast<int64_t>(candidate) : candidate;
                if (static_cast<uint64_t>(magnitude) > candidate_peaks[j]) {
                    candidate_peaks[j] = static_cast<uint32_t>(magnitude);
                }
                candidate_squares[j] += static_cast<double>(candidate) * static_cast<double>(candidate);
            }
        }
        uint32_t candidate_rms[6] = {};
        for (int j = 0; j < 6; ++j) {
            candidate_rms[j] = samples > 0
                ? static_cast<uint32_t>(std::sqrt(candidate_squares[j] / samples))
                : 0;
        }
        ESP_LOGI(TAG,
                 "MIC_ALIGN samples=%d raw_min=%ld raw_max=%ld raw_peak=%u peak[s0,s4,s8,s11,s12,s16]=[%u,%u,%u,%u,%u,%u] rms=[%u,%u,%u,%u,%u,%u] first8=[%08lx,%08lx,%08lx,%08lx,%08lx,%08lx,%08lx,%08lx]",
                 samples, static_cast<long>(raw_min), static_cast<long>(raw_max),
                 static_cast<unsigned>(raw_peak),
                 candidate_peaks[0], candidate_peaks[1], candidate_peaks[2],
                 candidate_peaks[3], candidate_peaks[4], candidate_peaks[5],
                 candidate_rms[0], candidate_rms[1], candidate_rms[2],
                 candidate_rms[3], candidate_rms[4], candidate_rms[5],
                 static_cast<unsigned long>(static_cast<uint32_t>(bit32_buffer[0])),
                 static_cast<unsigned long>(static_cast<uint32_t>(bit32_buffer[1])),
                 static_cast<unsigned long>(static_cast<uint32_t>(bit32_buffer[2])),
                 static_cast<unsigned long>(static_cast<uint32_t>(bit32_buffer[3])),
                 static_cast<unsigned long>(static_cast<uint32_t>(bit32_buffer[4])),
                 static_cast<unsigned long>(static_cast<uint32_t>(bit32_buffer[5])),
                 static_cast<unsigned long>(static_cast<uint32_t>(bit32_buffer[6])),
                 static_cast<unsigned long>(static_cast<uint32_t>(bit32_buffer[7])));
        ESP_LOGI(TAG,
                 "MIC_DIAG samples=%d bytes=%u read_us=%u raw_peak=%u raw_changed=%u raw_delta_peak=%u repeat_blocks=%u pcm_before_dc_peak=%u pcm_before_dc_rms=%u dc_out_peak=%u dc_out_rms=%u nonzero=%u shift=%d dc_filter=%d",
                 samples, static_cast<unsigned>(bytes_read), static_cast<unsigned>(read_duration_us),
                 static_cast<unsigned>(raw_peak), static_cast<unsigned>(raw_changed_samples),
                 static_cast<unsigned>(raw_delta_peak), static_cast<unsigned>(identical_block_count),
                 static_cast<unsigned>(pcm_peak), static_cast<unsigned>(pcm_rms),
                 static_cast<unsigned>(filtered_peak), static_cast<unsigned>(filtered_rms),
                 static_cast<unsigned>(nonzero_samples), ZERO_MIC_PCM_SHIFT, ZERO_MIC_DC_FILTER);
    }
    return samples;
}

void NoAudioCodec::EnableInput(bool enable) {
    std::lock_guard<std::mutex> lock(data_if_mutex_);
    if (enable == input_enabled_) {
        return;
    }
    if (enable) {
        ESP_ERROR_CHECK(i2s_channel_enable(rx_handle_));
    } else {
        ESP_ERROR_CHECK(i2s_channel_disable(rx_handle_));
    }
    AudioCodec::EnableInput(enable);
}

void NoAudioCodec::EnableOutput(bool enable) {
    std::lock_guard<std::mutex> lock(data_if_mutex_);
    if (enable == output_enabled_) {
        return;
    }
    if (enable) {
        ESP_ERROR_CHECK(i2s_channel_enable(tx_handle_));
    } else {
        ESP_ERROR_CHECK(i2s_channel_disable(tx_handle_));
    }
    AudioCodec::EnableOutput(enable);
}

// Delegating constructor: calls the main constructor with default slot mask
NoAudioCodecSimplexPdm::NoAudioCodecSimplexPdm(int input_sample_rate, int output_sample_rate, gpio_num_t spk_bclk, gpio_num_t spk_ws, gpio_num_t spk_dout, gpio_num_t mic_sck, gpio_num_t mic_din) 
    : NoAudioCodecSimplexPdm(input_sample_rate, output_sample_rate, spk_bclk, spk_ws, spk_dout, I2S_STD_SLOT_LEFT, mic_sck, mic_din) {
    // All initialization is handled by the delegated constructor
}

NoAudioCodecSimplexPdm::NoAudioCodecSimplexPdm(int input_sample_rate, int output_sample_rate, gpio_num_t spk_bclk, gpio_num_t spk_ws, gpio_num_t spk_dout, i2s_std_slot_mask_t spk_slot_mask, gpio_num_t mic_sck, gpio_num_t mic_din) {
    duplex_ = false;
    input_sample_rate_ = input_sample_rate;
    output_sample_rate_ = output_sample_rate;

    // Create a new channel for speaker
    i2s_chan_config_t tx_chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(XIAOZHI_I2S_PORT(1), I2S_ROLE_MASTER);
    tx_chan_cfg.dma_desc_num = AUDIO_CODEC_DMA_DESC_NUM;
    tx_chan_cfg.dma_frame_num = AUDIO_CODEC_DMA_FRAME_NUM;
    tx_chan_cfg.auto_clear_after_cb = true;
    tx_chan_cfg.auto_clear_before_cb = false;
    tx_chan_cfg.intr_priority = 0;
    ESP_ERROR_CHECK(i2s_new_channel(&tx_chan_cfg, &tx_handle_, NULL));


    i2s_std_config_t tx_std_cfg = {
        .clk_cfg = {
            .sample_rate_hz = (uint32_t)output_sample_rate_,
            .clk_src = I2S_CLK_SRC_DEFAULT,
#if SOC_I2S_HW_VERSION_2
            .ext_clk_freq_hz = 0,
#endif
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,

        },
        .slot_cfg = {
            .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_MONO,
            .slot_mask = spk_slot_mask,
            .ws_width = I2S_DATA_BIT_WIDTH_32BIT,
            .ws_pol = false,
            .bit_shift = true,
#if SOC_I2S_HW_VERSION_2
            .left_align = true,
            .big_endian = false,
            .bit_order_lsb = false
#endif

        },
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = spk_bclk,
            .ws = spk_ws,
            .dout = spk_dout,
            .din = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv   = false,
            },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_handle_, &tx_std_cfg));
#if SOC_I2S_SUPPORTS_PDM_RX
    // Create a new channel for MIC in PDM mode
    i2s_chan_config_t rx_chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(XIAOZHI_I2S_PORT(0), I2S_ROLE_MASTER);
    ESP_ERROR_CHECK(i2s_new_channel(&rx_chan_cfg, NULL, &rx_handle_));
    i2s_pdm_rx_config_t pdm_rx_cfg = {
        .clk_cfg = I2S_PDM_RX_CLK_DEFAULT_CONFIG((uint32_t)input_sample_rate_),
        /* The data bit-width of PDM mode is fixed to 16 */
        .slot_cfg = I2S_PDM_RX_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .clk = mic_sck,
            .din = mic_din,

            .invert_flags = {
                .clk_inv = false,
            },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_pdm_rx_mode(rx_handle_, &pdm_rx_cfg));
#else
    ESP_LOGE(TAG, "PDM is not supported");
#endif
    ESP_LOGI(TAG, "Simplex channels created");
}

int NoAudioCodecSimplexPdm::Read(int16_t* dest, int samples) {
    size_t bytes_read;

    // PDM 解调后的数据位宽为 16 位，直接读取到目标缓冲区
    if (i2s_channel_read(rx_handle_, dest, samples * sizeof(int16_t), &bytes_read, portMAX_DELAY) != ESP_OK) {
        ESP_LOGE(TAG, "Read Failed!");
        return 0;
    }

    samples = bytes_read / sizeof(int16_t);
    if (input_gain_ > 0) {
        int gain_factor = (int)input_gain_;
        for (int i = 0; i < samples; i++) {
            int32_t amplified = dest[i] * gain_factor;
            dest[i] = (amplified > INT16_MAX) ? INT16_MAX : (amplified < -INT16_MAX) ? -INT16_MAX : (int16_t)amplified;
        }
    }
    return samples;
}
