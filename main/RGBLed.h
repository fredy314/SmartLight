#pragma once

#include "driver/gpio.h"

class RGBLed {
public:
    RGBLed(gpio_num_t r, gpio_num_t g, gpio_num_t b);
    
    void init();
    void setOn(bool on);
    void toggle();
    bool isOn() const;

private:
    gpio_num_t pin_r;
    gpio_num_t pin_g;
    gpio_num_t pin_b;
    bool state_on;
};
