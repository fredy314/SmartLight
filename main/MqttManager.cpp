#include "MqttManager.h"
#include <esp_log.h>
#include <esp_mac.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <cstring>
#include <new>
#include "RGBLed.h"

extern RGBLed led; // Оголошуємо зовнішній об'єкт світильника

std::unique_ptr<MQTTRemote> MqttManager::_mqtt_remote;
std::unique_ptr<HaBridge> MqttManager::_ha_bridge;
std::unique_ptr<HaEntityLight> MqttManager::_ha_entity_light;
std::unique_ptr<HaEntitySwitch> MqttManager::_ha_entity_switch;
nlohmann::json MqttManager::_json_this_device_doc;

const char* MqttManager::TAG = "MqttManager";

void MqttManager::init() {
    ESP_LOGI(TAG, "Initializing MQTT Manager...");

    // Отримуємо MAC-адресу для унікальності
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char suffix[7];
    snprintf(suffix, sizeof(suffix), "%02X%02X%02X", mac[3], mac[4], mac[5]);

    std::string deviceId = std::string("esp32_smartlight_") + suffix;
    std::string deviceName = std::string("Smart Light ") + suffix;

    _json_this_device_doc["identifiers"] = deviceId;
    _json_this_device_doc["name"] = deviceName;
    _json_this_device_doc["sw_version"] = "1.0.0";
    _json_this_device_doc["model"] = "ESP32 RGB Light";
    _json_this_device_doc["manufacturer"] = "Custom";

    // Підключення до mqtt.lan на порту 1883
    // Хак для виправлення бага MQTTRemote (неініціалізовані _started і _connected)
    std::string mqttClientId = deviceId;
    void* mem = ::operator new(sizeof(MQTTRemote));
    std::memset(mem, 0, sizeof(MQTTRemote));
    // Збільшуємо keepAlive до 120 секунд для сумісності з Light Sleep
    MQTTRemote* remote = new (mem) MQTTRemote(mqttClientId.c_str(), "mqtt.lan", 1883, "", "", 2048, 120);
    _mqtt_remote.reset(remote);

    _ha_bridge = std::make_unique<HaBridge>(*_mqtt_remote, deviceId, _json_this_device_doc);

    // Створюємо сутність Light з підтримкою яскравості та RGB
    HaEntityLight::Configuration lightConfig;
    lightConfig.with_brightness = true;
    lightConfig.with_rgb_color = true;
    lightConfig.retain = true;
    
    _ha_entity_light = std::make_unique<HaEntityLight>(*_ha_bridge, "Світильник", std::string("light"), lightConfig);

    // Створюємо сутність Switch для режиму "Тільки вночі"
    HaEntitySwitch::Configuration switchConfig;
    switchConfig.retain = true;
    _ha_entity_switch = std::make_unique<HaEntitySwitch>(*_ha_bridge, "Тільки темрява", std::string("dark"), switchConfig);

    // Коллбеки від Home Assistant
    _ha_entity_light->setOnOn([&](bool on) {
        ESP_LOGI(TAG, "MQTT Command: Light %s", on ? "ON" : "OFF");
        led.setOn(on);
    });

    _ha_entity_light->setOnBrightness([&](uint8_t brightness) {
        // У Home Assistant яскравість 0-255. У нас у класі RGBLed - 0-100.
        uint8_t percent = (uint32_t)brightness * 100 / 255;
        ESP_LOGI(TAG, "MQTT Command: Brightness %d (%d%%)", brightness, percent);
        led.setBrightness(percent);
    });

    _ha_entity_light->setOnRgb([&](HaEntityLight::RGB rgb) {
        ESP_LOGI(TAG, "MQTT Command: RGB Color (%d, %d, %d)", rgb.r, rgb.g, rgb.b);
        led.setColor(rgb.r, rgb.g, rgb.b);
    });

    _ha_entity_switch->setOnState([&](bool on) {
        ESP_LOGI(TAG, "MQTT Command: Darkness Only %s", on ? "ON" : "OFF");
        led.setNightModeOnly(on);
    });

    // Запуск MQTT підключення
    _mqtt_remote->start();

    // Запускаємо задачу для періодичної публікації станів (раз на хвилину)
    xTaskCreate(MqttManager::mqtt_task, "mqtt_task", 4096, NULL, 5, NULL);
}

void MqttManager::publishAll() {
    if (_mqtt_remote && _mqtt_remote->connected()) {
        // Публікація конфігурацій Home Assistant
        _ha_entity_light->publishConfiguration();
        _ha_entity_switch->publishConfiguration();

        // Публікуємо поточний стан
        _ha_entity_light->publishIsOn(led.isOn());
        
        // Масштабуємо яскравість 0-100 в 0-255 для HA
        uint8_t ha_brightness = (uint32_t)led.getBrightness() * 255 / 100;
        _ha_entity_light->publishBrightness(ha_brightness);
        
        _ha_entity_light->publishRgb(led.getR(), led.getG(), led.getB());
        _ha_entity_switch->publishSwitch(led.getNightModeOnly());
    }
}

void MqttManager::mqtt_task(void *pvParameters) {
    while (1) {
        MqttManager::publishAll();
        vTaskDelay(pdMS_TO_TICKS(60000)); // Затримка 60 секунд
    }
}
