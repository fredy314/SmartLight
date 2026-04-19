#include "RGBLed.h"

RGBLed::RGBLed(gpio_num_t r, gpio_num_t g, gpio_num_t b)
    : pin_r(r), pin_g(g), pin_b(b), state_on(false) {
}

void RGBLed::init() {
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << pin_r) | (1ULL << pin_g) | (1ULL << pin_b);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&io_conf);

    // Встановлюємо початковий стан (вимкнено)
    setOn(false);
}

void RGBLed::setOn(bool on) {
    state_on = on;
    // Пряма логіка: 1 - світиться, 0 - вимкнено
    uint32_t level = state_on ? 1 : 0;
    gpio_set_level(pin_r, level);
    gpio_set_level(pin_g, level);
    gpio_set_level(pin_b, level);
}

void RGBLed::toggle() {
    setOn(!state_on);
}

bool RGBLed::isOn() const {
    return state_on;
}
