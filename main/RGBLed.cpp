#include "RGBLed.h"
#include "MqttManager.h"
#include "driver/ledc.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include "SunTimeManager.h"

static const char* TAG = "RGBLed";

RGBLed::RGBLed(gpio_num_t r, gpio_num_t g, gpio_num_t b)
    : pin_r(r), pin_g(g), pin_b(b), state_on(false), night_mode_only(false),
      color_r(255), color_g(255), color_b(255), brightness(100) {
}

void RGBLed::init() {
    // Налаштовуємо таймер для ШИМ
    ledc_timer_config_t ledc_timer = {};
    ledc_timer.speed_mode       = LEDC_LOW_SPEED_MODE;
    ledc_timer.duty_resolution  = LEDC_TIMER_8_BIT; // 0-255
    ledc_timer.timer_num        = LEDC_TIMER_0;
    ledc_timer.freq_hz          = 5000;             // 5 kHz частота
    ledc_timer.clk_cfg          = LEDC_AUTO_CLK;
    ledc_timer_config(&ledc_timer);

    // Налаштовуємо канали для R, G, B
    ledc_channel_config_t ledc_channel[3] = {}; // Ініціалізуємо нулями, щоб уникнути помилок missing-field-initializers
    
    // Red
    ledc_channel[0].gpio_num       = pin_r;
    ledc_channel[0].speed_mode     = LEDC_LOW_SPEED_MODE;
    ledc_channel[0].channel        = LEDC_CHANNEL_0;
    ledc_channel[0].intr_type      = LEDC_INTR_DISABLE;
    ledc_channel[0].timer_sel      = LEDC_TIMER_0;
    ledc_channel[0].duty           = 0;
    ledc_channel[0].hpoint         = 0;
    
    // Green
    ledc_channel[1].gpio_num       = pin_g;
    ledc_channel[1].speed_mode     = LEDC_LOW_SPEED_MODE;
    ledc_channel[1].channel        = LEDC_CHANNEL_1;
    ledc_channel[1].intr_type      = LEDC_INTR_DISABLE;
    ledc_channel[1].timer_sel      = LEDC_TIMER_0;
    ledc_channel[1].duty           = 0;
    ledc_channel[1].hpoint         = 0;
    
    // Blue
    ledc_channel[2].gpio_num       = pin_b;
    ledc_channel[2].speed_mode     = LEDC_LOW_SPEED_MODE;
    ledc_channel[2].channel        = LEDC_CHANNEL_2;
    ledc_channel[2].intr_type      = LEDC_INTR_DISABLE;
    ledc_channel[2].timer_sel      = LEDC_TIMER_0;
    ledc_channel[2].duty           = 0;
    ledc_channel[2].hpoint         = 0;
    
    for (int i = 0; i < 3; i++) {
        ledc_channel_config(&ledc_channel[i]);
    }

    // Завантажуємо стан із NVS
    loadFromNVS();

    // Застосовуємо завантажений стан
    if (state_on) {
        setOn(true);
    } else {
        setOn(false);
    }
}

void RGBLed::setColor(uint8_t r, uint8_t g, uint8_t b) {
    color_r = r;
    color_g = g;
    color_b = b;
    saveToNVS();
    updatePhysical();
}

void RGBLed::setOn(bool on) {
    if (state_on != on) {
        state_on = on;
        saveToNVS();
        MqttManager::publishAll();
    }
    updatePhysical();
}

void RGBLed::updatePhysical() {
    bool physically_on = state_on;
    
    // Якщо увімкнено "Тільки вночі", перевіряємо чи зараз ніч
    if (state_on && night_mode_only) {
        if (!SunTimeManager::isNight()) {
            physically_on = false;
        }
    }

    uint32_t r_duty = physically_on ? (color_r * brightness / 100) : 0;
    uint32_t g_duty = physically_on ? (color_g * brightness / 100) : 0;
    uint32_t b_duty = physically_on ? (color_b * brightness / 100) : 0;
    
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, r_duty);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, g_duty);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2, b_duty);
    
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2);
}

void RGBLed::toggle() {
    setOn(!state_on);
}

void RGBLed::prepareForSleep() {
    state_on = false;
    updatePhysical();
    
    // Перемикаємо піни з LEDC (ШИМ) на звичайний GPIO вихід
    gpio_reset_pin(pin_r);
    gpio_reset_pin(pin_g);
    gpio_reset_pin(pin_b);
    
    gpio_set_direction(pin_r, GPIO_MODE_OUTPUT);
    gpio_set_direction(pin_g, GPIO_MODE_OUTPUT);
    gpio_set_direction(pin_b, GPIO_MODE_OUTPUT);
    
    // Встановлюємо 0 (вимкнено)
    gpio_set_level(pin_r, 0);
    gpio_set_level(pin_g, 0);
    gpio_set_level(pin_b, 0);
    
    // Фіксуємо стан піна для Deep Sleep
    gpio_hold_en(pin_r);
    gpio_hold_en(pin_g);
    gpio_hold_en(pin_b);
}

void RGBLed::setBrightness(uint8_t br) {
    brightness = (br > 100) ? 100 : br;
    saveToNVS();
    updatePhysical();
}

void RGBLed::setNightModeOnly(bool night_mode) {
    if (night_mode_only != night_mode) {
        night_mode_only = night_mode;
        saveToNVS();
        MqttManager::publishAll();
        updatePhysical();
    }
}

bool RGBLed::isOn() const {
    return state_on;
}

void RGBLed::loadFromNVS() {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("storage", NVS_READONLY, &my_handle);
    if (err != ESP_OK) return;
    
    uint8_t temp_on = 0, temp_night = 0;
    nvs_get_u8(my_handle, "color_r", &color_r);
    nvs_get_u8(my_handle, "color_g", &color_g);
    nvs_get_u8(my_handle, "color_b", &color_b);
    nvs_get_u8(my_handle, "brightness", &brightness);
    
    if (nvs_get_u8(my_handle, "state_on", &temp_on) == ESP_OK) {
        state_on = (temp_on == 1);
    }
    if (nvs_get_u8(my_handle, "night_only", &temp_night) == ESP_OK) {
        night_mode_only = (temp_night == 1);
    }
    nvs_close(my_handle);
    ESP_LOGI(TAG, "Loaded from NVS: On=%d, RGB=(%d,%d,%d), Br=%d, NightOnly=%d", state_on, color_r, color_g, color_b, brightness, night_mode_only);
}

void RGBLed::saveToNVS() {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("storage", NVS_READWRITE, &my_handle);
    if (err != ESP_OK) return;
    
    nvs_set_u8(my_handle, "color_r", color_r);
    nvs_set_u8(my_handle, "color_g", color_g);
    nvs_set_u8(my_handle, "color_b", color_b);
    nvs_set_u8(my_handle, "brightness", brightness);
    nvs_set_u8(my_handle, "state_on", state_on ? 1 : 0);
    nvs_set_u8(my_handle, "night_only", night_mode_only ? 1 : 0);
    
    nvs_commit(my_handle);
    nvs_close(my_handle);
}
