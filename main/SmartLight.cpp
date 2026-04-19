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

    led.init();
    // Встановлюємо початковий колір, наприклад, приємний теплий білий/жовтуватий:
    led.setColor(255, 200, 50); 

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

        // Щосекунди перевіряємо режим "Тільки вночі"
        if (++loop_counter >= 33) { // 33 * 30ms ~= 1000ms
            loop_counter = 0;
            if (led.getNightModeOnly() && led.isOn()) {
                if (!SunTimeManager::isNight()) {
                    ESP_LOGI(TAG, "Daytime detected, Night Mode is ON. Turning off light.");
                    led.setOn(false);
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
