#pragma once

#include "driver/gpio.h"

class SoftCapacitiveSensor {
public:
    // Конструктор приймає піни та порогове значення
    SoftCapacitiveSensor(gpio_num_t send_pin, gpio_num_t receive_pin, uint32_t threshold);
    
    void init();
    
    // Читає значення, згладжує його та повертає true, якщо виявлено нове натискання
    bool update();
    
    // Виводить в лог поточні значення для налаштування порогу
    void logValues();

private:
    gpio_num_t send_pin;
    gpio_num_t receive_pin;
    uint32_t threshold;
    
    uint32_t filtered_value;
    bool is_touched;
    uint32_t touch_cooldown_ms;
    int64_t last_touch_time;

    uint32_t readRaw(uint8_t samples);
};
