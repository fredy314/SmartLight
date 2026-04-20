#pragma once

#include "driver/gpio.h"
#include <stdint.h>

class RGBLed {
public:
    RGBLed(gpio_num_t r, gpio_num_t g, gpio_num_t b);
    
    void init();
    void setOn(bool on);
    void toggle();
    bool isOn() const;
    
    // Повне вимкнення та фіксація пінів перед глибоким сном
    void prepareForSleep();
    
    // Оновлює фізичний стан ШИМ (враховуючи режим 'Тільки вночі')
    void updatePhysical();
    
    // Встановлює колір (0-255 для кожного каналу)
    void setColor(uint8_t r, uint8_t g, uint8_t b);
    
    uint8_t getR() const { return color_r; }
    uint8_t getG() const { return color_g; }
    uint8_t getB() const { return color_b; }

    // Встановлює загальну яскравість (0-100%)
    void setBrightness(uint8_t br);
    uint8_t getBrightness() const { return brightness; }

    // Режим "Тільки вночі"
    void setNightModeOnly(bool night_mode);
    bool getNightModeOnly() const { return night_mode_only; }

    // Збереження/Завантаження з NVS
    void loadFromNVS();
    void saveToNVS();

private:
    gpio_num_t pin_r;
    gpio_num_t pin_g;
    gpio_num_t pin_b;
    bool state_on;
    bool night_mode_only;
    
    uint8_t color_r;
    uint8_t color_g;
    uint8_t color_b;
    uint8_t brightness; // 0-100%
};
