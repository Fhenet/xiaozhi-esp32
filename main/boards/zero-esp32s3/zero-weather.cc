#include "zero-weather.h"

#include "application.h"
#include "display.h"

#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <esp_log.h>
#include <cJSON.h>
#include <atomic>
#include <string>
#include <cstdio>

#define TAG "ZeroWeather"

namespace {
struct HttpBuffer {
    std::string body;
};

esp_err_t WeatherHttpEvent(esp_http_client_event_t* event) {
    auto* buffer = static_cast<HttpBuffer*>(event->user_data);
    if (event->event_id == HTTP_EVENT_ON_DATA && buffer != nullptr && event->data != nullptr) {
        buffer->body.append(static_cast<const char*>(event->data), event->data_len);
    }
    return ESP_OK;
}

bool ReadNumber(cJSON* object, const char* key, double& value) {
    cJSON* item = cJSON_GetObjectItemCaseSensitive(object, key);
    if (!cJSON_IsNumber(item)) return false;
    value = item->valuedouble;
    return true;
}

const char* WeatherDescription(int code) {
    if (code == 0) return "Despejado";
    if (code <= 3) return "Parcialmente nublado";
    if (code == 45 || code == 48) return "Niebla";
    if (code <= 57) return "Llovizna";
    if (code <= 67) return "Lluvia";
    if (code <= 77) return "Nieve";
    if (code <= 82) return "Chubascos";
    if (code <= 86) return "Nieve intensa";
    if (code <= 99) return "Tormentas";
    return "Condiciones variables";
}
}

ZeroWeather::ZeroWeather(Display* display) : display_(display) {}

void ZeroWeather::OnButton() {
    const int state = state_.load();
    if (state == 0) {
        state_ = 1;
        Fetch();
    } else if (state == 1) {
        state_ = 2;
        Fetch();
    } else {
        state_ = 0;
        display_->HideWeatherScreen();
    }
}

// Weather results are rendered by the full-screen LVGL overlay on ZERO.
void ZeroWeather::Fetch() {
    if (fetching_.exchange(true)) {
        display_->ShowWeatherScreen("Consultando el clima...");
        return;
    }
    display_->ShowWeatherScreen("Consultando el clima de Parana...");
    if (xTaskCreate([](void* arg) {
        auto* self = static_cast<ZeroWeather*>(arg);
        HttpBuffer buffer;
        const char* url = "https://api.open-meteo.com/v1/forecast?latitude=-31.74&longitude=-60.53&current=temperature_2m,relative_humidity_2m,apparent_temperature,weather_code&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max&timezone=America%2FArgentina%2FCordoba";
        esp_http_client_config_t config = {};
        config.url = url;
        config.event_handler = WeatherHttpEvent;
        config.user_data = &buffer;
        config.timeout_ms = 20000;
        config.buffer_size = 2048;
        // Use ESP-IDF's built-in CA bundle so HTTPS can validate Open-Meteo's certificate.
        config.crt_bundle_attach = esp_crt_bundle_attach;

        esp_http_client_handle_t client = esp_http_client_init(&config);
        esp_err_t result = client == nullptr ? ESP_FAIL : esp_http_client_perform(client);
        int status = client == nullptr ? 0 : esp_http_client_get_status_code(client);
        if (client != nullptr) esp_http_client_cleanup(client);

        std::string message;
        int weather_code = -1;
        if (result != ESP_OK) {
            ESP_LOGE(TAG, "Weather HTTPS request failed: %s", esp_err_to_name(result));
            if (result == ESP_ERR_HTTP_CONNECT) {
                message = "Sin conexion al servidor del clima";
            } else {
                message = "Fallo HTTPS del clima: ";
                message += esp_err_to_name(result);
            }
        } else if (status != 200) {
            ESP_LOGE(TAG, "Weather HTTP status: %d, body bytes: %u", status,
                     static_cast<unsigned>(buffer.body.size()));
            char error_text[80];
            snprintf(error_text, sizeof(error_text), "Servidor del clima: HTTP %d", status);
            message = error_text;
        } else {
            ESP_LOGI(TAG, "Weather response received: %u bytes",
                     static_cast<unsigned>(buffer.body.size()));
            cJSON* root = cJSON_Parse(buffer.body.c_str());
            cJSON* current = root == nullptr ? nullptr : cJSON_GetObjectItemCaseSensitive(root, "current");
            cJSON* daily = root == nullptr ? nullptr : cJSON_GetObjectItemCaseSensitive(root, "daily");
            double temp = 0, feels = 0, humidity = 0, code = 0, max_temp = 0, min_temp = 0, rain = 0;
            cJSON* codes = daily == nullptr ? nullptr : cJSON_GetObjectItemCaseSensitive(daily, "weather_code");
            cJSON* maxima = daily == nullptr ? nullptr : cJSON_GetObjectItemCaseSensitive(daily, "temperature_2m_max");
            cJSON* minima = daily == nullptr ? nullptr : cJSON_GetObjectItemCaseSensitive(daily, "temperature_2m_min");
            cJSON* rains = daily == nullptr ? nullptr : cJSON_GetObjectItemCaseSensitive(daily, "precipitation_probability_max");
            bool valid = current != nullptr && ReadNumber(current, "temperature_2m", temp) &&
                ReadNumber(current, "apparent_temperature", feels) &&
                ReadNumber(current, "relative_humidity_2m", humidity) &&
                ReadNumber(current, "weather_code", code) &&
                cJSON_IsArray(codes) && cJSON_IsArray(maxima) && cJSON_IsArray(minima) && cJSON_IsArray(rains);
            if (valid) {
                weather_code = static_cast<int>(code);
                cJSON* max0 = cJSON_GetArrayItem(maxima, 0);
                cJSON* min0 = cJSON_GetArrayItem(minima, 0);
                cJSON* rain0 = cJSON_GetArrayItem(rains, 0);
                cJSON* code0 = cJSON_GetArrayItem(codes, 0);
                valid = cJSON_IsNumber(max0) && cJSON_IsNumber(min0) && cJSON_IsNumber(rain0) && cJSON_IsNumber(code0);
                if (valid) {
                    max_temp = max0->valuedouble; min_temp = min0->valuedouble;
                    rain = rain0->valuedouble;
                    char text[220];
                    snprintf(text, sizeof(text),
                        "Parana: %.1f C (%s)\nSensacion: %.1f C | Humedad: %.0f%%\nHoy: %.1f/%.1f C | Lluvia: %.0f%%",
                        temp, WeatherDescription(static_cast<int>(code)), feels, humidity,
                        min_temp, max_temp, rain);
                    message = text;
                }
            }
            if (root != nullptr) cJSON_Delete(root);
            if (!valid) {
                ESP_LOGE(TAG, "Weather JSON invalid or missing expected fields");
                message = "Respuesta del clima invalida";
            }
        }

        self->fetching_ = false;
        Application::GetInstance().Schedule([self, message, weather_code]() {
            if (self->state_.load() != 0) self->display_->ShowWeatherScreen(message, weather_code);
        });
        vTaskDelete(nullptr);
    }, "zero_weather", 7168, this, 4, nullptr) != pdPASS) {
        fetching_ = false;
        display_->ShowNotification("No se pudo iniciar la consulta del clima", 3000);
    }
}
