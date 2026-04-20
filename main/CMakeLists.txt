idf_component_register(SRCS "SmartLight.cpp" "SoftCapacitiveSensor.cpp" "RGBLed.cpp" "WifiManager.cpp" "WebServerManager.cpp" "SunTimeManager.cpp" "EspNowTimeSync.cpp" "MqttManager.cpp" "BatteryMonitor.cpp"
                    INCLUDE_DIRS "."
                    REQUIRES nvs_flash esp_pm esp_driver_ledc esp_driver_gpio esp_timer esp_system esp_wifi esp_http_server esp_netif lwip spiffs app_update mbedtls esp_adc)

spiffs_create_partition_image(storage ../files FLASH_IN_PROJECT)
