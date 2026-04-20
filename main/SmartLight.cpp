#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_pm.h"

#include "RGBLed.h"
#include "SoftCapacitiveSensor.h"
#include "WifiManager.h"
#include "SunTimeManager.h"
#include "EspNowTimeSync.h"
#include "WebServerManager.h"
#include "MqttManager.h"
#include "BatteryMonitor.h"
#include "esp_sleep.h"

static const char *TAG = "SmartLightApp";

// Налаштування Wi-Fi
#define WIFI_SSID "HomeF"
#define WIFI_PASSWORD "21122112"
#define HOSTNAME "smartlight"

// Піни RGB світлодіодів
#define LIGHT_PIN_R GPIO_NUM_3
#define LIGHT_PIN_G GPIO_NUM_4
#define LIGHT_PIN_B GPIO_NUM_10

// Піни програмного сенсора
#define TOUCH_SEND_PIN GPIO_NUM_1
#define TOUCH_RECEIVE_PIN GPIO_NUM_0

// Порогове значення для спрацьовування. Потребує експериментального калібрування!
#define TOUCH_THRESHOLD 150 

RGBLed led(LIGHT_PIN_R, LIGHT_PIN_G, LIGHT_PIN_B);
BatteryMonitor battery_monitor(0); // ADC1_CH0 на GPIO 0

extern "C" void app_main(void)
{
    // Ініціалізація NVS (необхідно для Wi-Fi та SPIFFS)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "Ініціалізація Smart Light (C++ Refactored)...");

#if CONFIG_PM_ENABLE
    // Налаштування Power Management (DFS та Light Sleep)
    esp_pm_config_t pm_config = {
        .max_freq_mhz = 160,
        .min_freq_mhz = 40,
        .light_sleep_enable = true
    };
    ESP_ERROR_CHECK(esp_pm_configure(&pm_config));
    ESP_LOGI(TAG, "Power Management enabled: DFS (160-40 MHz) + Light Sleep");
#endif

    // Ініціалізація батареї
    battery_monitor.init();
    
    // Робимо кілька швидких зчитувань для наповнення буфера
    for (int i = 0; i < 10; i++) {
        battery_monitor.update();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    
    // Перевірка заряду перед стартом системи
    if (battery_monitor.getPercentage() < 5) {
        ESP_LOGE(TAG, "КРИТИЧНО НИЗЬКИЙ ЗАРЯД БАТАРЕЇ: %d%%. Перехід у Deep Sleep...", battery_monitor.getPercentage());
        led.prepareForSleep(); // Повне вимкнення та фіксація 0 на пінах
        esp_sleep_enable_timer_wakeup(3600ULL * 1000000ULL); // Сон на 1 годину (3600 секунд)
        // Дозволяємо пробудження, якщо напруга на GPIO 0 стане HIGH (наприклад, підключили зарядку)
        gpio_wakeup_enable(GPIO_NUM_0, GPIO_INTR_HIGH_LEVEL);
        esp_sleep_enable_gpio_wakeup();
        esp_deep_sleep_start();
    }

    // Ініціалізація світлодіодів (завантажує стан з NVS)
    led.init();

    SoftCapacitiveSensor sensor(TOUCH_SEND_PIN, TOUCH_RECEIVE_PIN, TOUCH_THRESHOLD);
    sensor.init();

    // 1. Ініціалізуємо SPIFFS
    WebServerManager::init_spiffs();
    
    // 2. Ініціалізуємо WiFi
    WifiManager::init(WIFI_SSID, WIFI_PASSWORD);
    WifiManager::setHostName(HOSTNAME);
    
    // 3. Ініціалізуємо NTP (SunTimeManager)
    SunTimeManager::init();
    
    // 4. Ініціалізуємо Web Server
    WebServerManager::start_server();
    
    // 5. Ініціалізуємо MQTT Manager
    MqttManager::init();
    
    // 6. Ініціалізуємо ESP-NOW Time Sync
    EspNowTimeSync::init();

    uint32_t loop_counter = 0;

    while (1) {
        // Оновлюємо стан сенсора. Повертає true, якщо зафіксовано нове натискання.
        /*if (sensor.update()) { // TODO: ввімкнути коли буде стабільна робота
            led.toggle();
            ESP_LOGI(TAG, ">>> ДОТИК ЗАФІКСОВАНО! Світло: %s", led.isOn() ? "УВІМКНЕНО" : "ВИМКНЕНО");
        }*/

        // Щосекунди перевіряємо режим "Тільки вночі" та стан батареї
        if (++loop_counter >= 33) { // 33 * 30ms ~= 1000ms
            loop_counter = 0;
            
            // Перевірка батареї
            if (battery_monitor.getPercentage() < 5) {
                ESP_LOGE(TAG, "Критично низький заряд під час роботи: %d%%. Deep Sleep...", battery_monitor.getPercentage());
                led.prepareForSleep();
                esp_sleep_enable_timer_wakeup(3600ULL * 1000000ULL); // 1 година
                gpio_wakeup_enable(GPIO_NUM_0, GPIO_INTR_HIGH_LEVEL);
        esp_sleep_enable_gpio_wakeup();
                esp_deep_sleep_start();
            }

            // Оновлюємо фізичний стан світла (на випадок зміни дня/ночі)
            led.updatePhysical();
        }

        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
