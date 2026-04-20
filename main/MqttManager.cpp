#include "MqttManager.h"
#include <esp_log.h>
#include <esp_mac.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <cstring>
#include <new>
#include "RGBLed.h"
#include "BatteryMonitor.h"

extern RGBLed led; // Оголошуємо зовнішній об'єкт світильника
extern BatteryMonitor battery_monitor; // Оголошуємо зовнішній об'єкт батареї

std::unique_ptr<MQTTRemote> MqttManager::_mqtt_remote;
std::unique_ptr<HaBridge> MqttManager::_ha_bridge;
std::unique_ptr<HaEntityLight> MqttManager::_ha_entity_light;
std::unique_ptr<HaEntitySwitch> MqttManager::_ha_entity_switch;
std::unique_ptr<HaEntityString> MqttManager::_ha_entity_battery_level;
std::unique_ptr<HaEntityVoltage> MqttManager::_ha_entity_battery_voltage;
static uint32_t _mqtt_connect_tick = 0;
static bool _mqtt_commands_enabled = false;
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
    lightConfig.retain = true; // Повертаємо retain для станів, це важливо для HA
    
    _ha_entity_light = std::make_unique<HaEntityLight>(*_ha_bridge, "Світильник", std::string("light"), lightConfig);

    // Створюємо сутність Switch для режиму "Тільки вночі"
    HaEntitySwitch::Configuration switchConfig;
    switchConfig.retain = true; // Повертаємо retain
    _ha_entity_switch = std::make_unique<HaEntitySwitch>(*_ha_bridge, "Тільки темрява", std::string("dark"), switchConfig);

    // Створюємо сутність Sensor для рівня заряду батареї (%)
    HaEntityString::Configuration batLevelConfig;
    batLevelConfig.device_class = "battery";
    batLevelConfig.force_update = true; // Дозволяємо HA бачити оновлення навіть якщо % той самий
    _ha_entity_battery_level = std::make_unique<HaEntityString>(*_ha_bridge, "Заряд батареї", std::string("battery"), batLevelConfig);

    // Створюємо сутність Sensor для напруги батареї (В)
    HaEntityVoltage::Configuration batVolConfig;
    batVolConfig.unit = HaEntityVoltage::Unit::V;
    _ha_entity_battery_voltage = std::make_unique<HaEntityVoltage>(*_ha_bridge, "Напруга батареї", std::string("voltage"), batVolConfig);

    // Коллбеки від Home Assistant
    _ha_entity_light->setOnOn([&](bool on) {
        if (!_mqtt_commands_enabled) return;
        ESP_LOGI(TAG, "MQTT Command: Light %s", on ? "ON" : "OFF");
        led.setOn(on);
    });

    _ha_entity_light->setOnBrightness([&](uint8_t brightness) {
        if (!_mqtt_commands_enabled) return;
        // У Home Assistant яскравість 0-255. У нас у класі RGBLed - 0-100.
        uint8_t percent = (uint32_t)brightness * 100 / 255;
        ESP_LOGI(TAG, "MQTT Command: Brightness %d (%d%%)", brightness, percent);
        led.setBrightness(percent);
    });

    _ha_entity_light->setOnRgb([&](HaEntityLight::RGB rgb) {
        if (!_mqtt_commands_enabled) return;
        ESP_LOGI(TAG, "MQTT Command: RGB Color (%d, %d, %d)", rgb.r, rgb.g, rgb.b);
        led.setColor(rgb.r, rgb.g, rgb.b);
    });

    _ha_entity_switch->setOnState([&](bool on) {
        if (!_mqtt_commands_enabled) return;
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
        // Публікуємо поточний стан світла
        _ha_entity_light->publishIsOn(led.isOn());
        
        // Масштабуємо яскравість 0-100 в 0-255 для HA
        uint8_t ha_brightness = (uint32_t)led.getBrightness() * 255 / 100;
        _ha_entity_light->publishBrightness(ha_brightness);
        
        _ha_entity_light->publishRgb(led.getR(), led.getG(), led.getB());
        _ha_entity_switch->publishSwitch(led.getNightModeOnly());

        char bat_buf[16];
        snprintf(bat_buf, sizeof(bat_buf), "%d%%", battery_monitor.getPercentage());
        _ha_entity_battery_level->publishString(bat_buf);

        _ha_entity_battery_voltage->publishVoltage(battery_monitor.getVoltage());
    }
}

void MqttManager::mqtt_task(void *pvParameters) {
    bool last_connected = false;
    uint32_t last_periodic_sync = 0;

    while (1) {
        bool connected = (_mqtt_remote && _mqtt_remote->connected());
        
        if (connected) {
            // Якщо тільки-но підключилися — публікуємо конфігурацію та стан
            if (!last_connected) {
                _mqtt_connect_tick = xTaskGetTickCount();
                _mqtt_commands_enabled = false; // Вимикаємо команди при підключенні
                ESP_LOGI(TAG, "MQTT Connected! Sending config and waiting for cooldown...");
                
                // Публікуємо конфігурацію лише один раз при підключенні
                _ha_entity_light->publishConfiguration();
                _ha_entity_switch->publishConfiguration();
                _ha_entity_battery_level->publishConfiguration();
                _ha_entity_battery_voltage->publishConfiguration();

                MqttManager::publishAll();
                last_periodic_sync = xTaskGetTickCount();
            }
            
            // Вмикаємо команди лише через 10 секунд стабільного підключення
            if (!_mqtt_commands_enabled && (xTaskGetTickCount() - _mqtt_connect_tick > pdMS_TO_TICKS(10000))) {
                _mqtt_commands_enabled = true;
                ESP_LOGI(TAG, "MQTT Commands now ENABLED");
            }
            
            // Періодична синхронізація стану раз на 30 секунд (частіше для батареї)
            if (xTaskGetTickCount() - last_periodic_sync > pdMS_TO_TICKS(30000)) {
                MqttManager::publishAll();
                last_periodic_sync = xTaskGetTickCount();
            }
        } else {
            _mqtt_commands_enabled = false;
        }
        
        last_connected = connected;
        vTaskDelay(pdMS_TO_TICKS(1000)); // Перевіряємо статус щосекунди
    }
}
