#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "RGBLed.h"
#include "SoftCapacitiveSensor.h"

static const char *TAG = "SmartLightApp";

// Піни RGB світлодіодів
#define LIGHT_PIN_R GPIO_NUM_3
#define LIGHT_PIN_G GPIO_NUM_4
#define LIGHT_PIN_B GPIO_NUM_10

// Піни програмного сенсора
#define TOUCH_SEND_PIN GPIO_NUM_1
#define TOUCH_RECEIVE_PIN GPIO_NUM_0

// Порогове значення для спрацьовування. Потребує експериментального калібрування!
#define TOUCH_THRESHOLD 150 

extern "C" void app_main(void)
{
    ESP_LOGI(TAG, "Ініціалізація Smart Light (C++ Refactored)...");

    RGBLed led(LIGHT_PIN_R, LIGHT_PIN_G, LIGHT_PIN_B);
    led.init();

    SoftCapacitiveSensor sensor(TOUCH_SEND_PIN, TOUCH_RECEIVE_PIN, TOUCH_THRESHOLD);
    sensor.init();

    // Лічильник для періодичного логування
    uint32_t log_counter = 0;

    while (1) {
        // Оновлюємо стан сенсора. Повертає true, якщо зафіксовано нове натискання.
        if (sensor.update()) {
            led.toggle();
            ESP_LOGI(TAG, ">>> ДОТИК ЗАФІКСОВАНО! Світло: %s", led.isOn() ? "УВІМКНЕНО" : "ВИМКНЕНО");
        }

        // Кожні 500 мс (приблизно) виводимо лог для калібрування
        if (++log_counter >= 16) { // 16 * 30ms ~= 480ms
            sensor.logValues();
            log_counter = 0;
        }

        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
