#include "SoftCapacitiveSensor.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "esp_cpu.h" // Для esp_cpu_get_cycle_count()
#include "esp_pm.h"

static const char* TAG = "SoftCapacitiveSensor";
static esp_pm_lock_handle_t pm_lock = NULL;

SoftCapacitiveSensor::SoftCapacitiveSensor(gpio_num_t send, gpio_num_t receive, uint32_t thresh)
    : send_pin(send), receive_pin(receive), threshold(thresh), 
      filtered_value(0), is_touched(false), touch_cooldown_ms(500), last_touch_time(0) {
}

void SoftCapacitiveSensor::init() {
    gpio_set_direction(send_pin, GPIO_MODE_OUTPUT);
    gpio_set_level(send_pin, 0);
    
    gpio_set_direction(receive_pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode(receive_pin, GPIO_FLOATING);
    
    // Встановлюємо початкове значення для фільтра
    filtered_value = readRaw(10);
    ESP_LOGI(TAG, "Сенсор (Digital RC + CPU Cycles) ініціалізовано. Базове значення: %lu", filtered_value);

#if CONFIG_PM_ENABLE
    esp_err_t err = esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "sensor_lock", &pm_lock);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create PM lock!");
    }
#endif
}

uint32_t SoftCapacitiveSensor::readRaw(uint8_t samples) {
    uint32_t total_cycles = 0;
    
#if CONFIG_PM_ENABLE
    if (pm_lock) {
        esp_pm_lock_acquire(pm_lock);
    }
#endif
    
    for (uint8_t s = 0; s < samples; s++) {
        // 1. Розряджаємо RC-ланцюг
        gpio_set_direction(receive_pin, GPIO_MODE_OUTPUT);
        gpio_set_level(receive_pin, 0);
        gpio_set_level(send_pin, 0);
        esp_rom_delay_us(500); 
        
        // 2. Готуємо receive_pin як вхід
        gpio_set_direction(receive_pin, GPIO_MODE_INPUT);
        gpio_set_pull_mode(receive_pin, GPIO_FLOATING);
        
        // 3. Подаємо напругу (починаємо заряджати RC-ланцюг)
        gpio_set_level(send_pin, 1);
        
        // 4. Підрахунок тактів
        uint32_t start_cycle = esp_cpu_get_cycle_count();
        uint32_t timeout_cycle = start_cycle + 5000000; 
        
        while (gpio_get_level(receive_pin) == 0) {
            if (esp_cpu_get_cycle_count() > timeout_cycle) {
                break; // Timeout
            }
        }
        uint32_t end_cycle = esp_cpu_get_cycle_count();
        total_cycles += (end_cycle - start_cycle);
        
        // Повертаємо send_pin в 0 для безпеки
        gpio_set_level(send_pin, 0);
    }
    
#if CONFIG_PM_ENABLE
    if (pm_lock) {
        esp_pm_lock_release(pm_lock);
    }
#endif
    
    return total_cycles / samples;
}

bool SoftCapacitiveSensor::update() {
    uint32_t raw_val = readRaw(10); // 10 зразків для стабільності
    
    // Експоненційне згладжування (EMA)
    filtered_value = (raw_val * 2 + filtered_value * 8) / 10;
    
    int64_t current_time = esp_timer_get_time() / 1000; 
    bool trigger_action = false;

    // УВАГА: Я подивився на твої логи і зрозумів головну таємницю!
    // Без дотику кількість тактів становить ~1000.
    // При дотику твоє тіло вносить напругу на пін і ПРИСКОРЮЄ зарядку!
    // Тому при дотику кількість тактів ПАДАЄ до ~100.
    // Значить, ми фіксуємо дотик, коли значення МЕНШЕ за поріг!
    if (filtered_value < threshold) {
        if (!is_touched && (current_time - last_touch_time > touch_cooldown_ms)) {
            is_touched = true;
            trigger_action = true; 
            last_touch_time = current_time;
        }
    } else {
        // Відпускання фіксуємо, коли значення підніметься назад (вище порогу)
        if (filtered_value > threshold + (threshold / 5)) {
            is_touched = false;
        }
    }

    return trigger_action;
}

