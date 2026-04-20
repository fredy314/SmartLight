#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include <memory>
#include <string>
#include <HaBridge.h>
#include <MQTTRemote.h>
#include <entities/HaEntityLight.h>
#include <entities/HaEntitySwitch.h>
#include <entities/HaEntityVoltage.h>
#include <entities/HaEntityString.h>
#include <nlohmann/json.hpp>

class MqttManager {
public:
    static void init();
    static void publishAll();
    static void mqtt_task(void *pvParameters);

private:
    static std::unique_ptr<MQTTRemote> _mqtt_remote;
    static std::unique_ptr<HaBridge> _ha_bridge;
    static std::unique_ptr<HaEntityLight> _ha_entity_light;
    static std::unique_ptr<HaEntitySwitch> _ha_entity_switch;
    static std::unique_ptr<HaEntityString> _ha_entity_battery_level;
    static std::unique_ptr<HaEntityVoltage> _ha_entity_battery_voltage;
    static nlohmann::json _json_this_device_doc;

    static const char* TAG;
};

#endif // MQTT_MANAGER_H
