#include "features/sensors/vl53l0x_safety.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/idf_additions.h>

namespace kynangso {
namespace {
constexpr char kTag[] = "VL53L0XSafety";
constexpr int kSensorPeriodEnabledMs = 120;
constexpr int kSensorPeriodIdleMs = 3000;
constexpr int kSensorFreshnessEnabledMs = 700;
constexpr int kSensorFreshnessIdleMs = 4500;
constexpr int kSensorFailureRetryMs = 1500;
constexpr int kRangingErrorLogIntervalMs = 10000;
constexpr int kMaxRangeMm = 2000;

bool CheckPal(VL53L0X_Error error, const char* operation) {
    if (error == VL53L0X_ERROR_NONE)
        return true;
    char message[VL53L0X_MAX_STRING_LENGTH] = {};
    VL53L0X_GetPalErrorString(error, message);
    ESP_LOGW(kTag, "%s failed (%d): %s", operation, error, message);
    return false;
}

int Median3(const std::array<int, 3>& values) {
    std::array<int, 3> sorted = values;
    std::sort(sorted.begin(), sorted.end());
    return sorted[1];
}
}  // namespace

Vl53l0xSafety::Vl53l0xSafety(RobotSettings& settings, RobotDrive& drive)
    : settings_(settings), drive_(drive), config_(settings.LoadDistanceSafety()) {}

Vl53l0xSafety::~Vl53l0xSafety() {
    if (!Stop()) {
        std::lock_guard<std::mutex> lock(lifecycle_mutex_);
        if (task_ != nullptr) {
            vTaskDelete(task_);
            task_ = nullptr;
        }
        if (sensor_initialized_) {
            vl53l0x_idf_deinit(&sensor_);
            sensor_initialized_ = false;
        }
    }
}

bool Vl53l0xSafety::Start() {
    std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
    if (stop_in_progress_)
        return false;
    if (task_ != nullptr)
        return !stopping_.load();
    stopping_.store(false);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        extension_enabled_ = true;
        sensor_ready_ = false;
        reading_valid_ = false;
        sensor_error_.clear();
        last_read_us_ = 0;
    }
    PublishDriveSafety();
    // Calibration persists its baseline to NVS. Flash operations temporarily
    // disable caches, so this task's stack must stay in internal SRAM.
    if (xTaskCreateWithCaps(SensorTask, "tof_safety", 6144, this, 2, &task_,
                            MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) != pdPASS) {
        task_ = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            extension_enabled_ = false;
            sensor_error_ = "Không tạo được tác vụ đọc cảm biến.";
        }
        PublishDriveSafety();
        return false;
    }
    return true;
}

bool Vl53l0xSafety::Stop() {
    {
        std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
        if (stop_in_progress_)
            return false;
        stop_in_progress_ = true;
        stopping_.store(true);
        if (task_ != nullptr)
            xTaskNotifyGive(task_);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            extension_enabled_ = false;
            sensor_ready_ = false;
            reading_valid_ = false;
            obstacle_ = false;
            table_edge_ = false;
            calibration_running_ = false;
            calibration_state_ = "idle";
            sensor_error_ = "Cảm biến VL53L0X đang tắt trong phần mở rộng tùy chọn.";
        }
    }
    PublishDriveSafety();

    for (int waited_ms = 0; waited_ms < 5000; waited_ms += 10) {
        {
            std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
            if (task_ == nullptr) {
                stop_in_progress_ = false;
                return true;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
    const bool stopped = task_ == nullptr;
    stop_in_progress_ = false;
    return stopped;
}

void Vl53l0xSafety::SensorTask(void* context) {
    static_cast<Vl53l0xSafety*>(context)->RunSensorTask();
}

bool Vl53l0xSafety::InitializeSensor() {
    if (sensor_initialized_)
        return true;
    const vl53l0x_idf_config_t config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = GPIO_NUM_42,
        .scl_io_num = GPIO_NUM_41,
        .scl_speed_hz = 100000,
        .i2c_address_7bit = 0x29,
        .enable_internal_pullup = 1,
        .xshut_gpio_num = GPIO_NUM_NC,
        .gpio1_gpio_num = GPIO_NUM_NC,
        .existing_bus = nullptr,
    };
    const esp_err_t error = vl53l0x_idf_init(&sensor_, &config);
    if (error != ESP_OK) {
        ESP_LOGW(kTag, "I2C init failed on SDA42/SCL41: %s", esp_err_to_name(error));
        return false;
    }
    sensor_initialized_ = true;
    sensor_standby_ = false;

    uint32_t ref_spad_count = 0;
    uint8_t is_aperture_spads = 0;
    uint8_t vhv_settings = 0;
    uint8_t phase_cal = 0;
    const bool initialized =
        CheckPal(VL53L0X_DataInit(&sensor_), "DataInit") &&
        CheckPal(VL53L0X_StaticInit(&sensor_), "StaticInit") &&
        CheckPal(VL53L0X_PerformRefSpadManagement(&sensor_, &ref_spad_count, &is_aperture_spads),
                 "RefSPAD management") &&
        CheckPal(VL53L0X_PerformRefCalibration(&sensor_, &vhv_settings, &phase_cal),
                 "Reference calibration") &&
        CheckPal(VL53L0X_SetDeviceMode(&sensor_, VL53L0X_DEVICEMODE_SINGLE_RANGING),
                 "Set single-ranging mode");
    if (!initialized) {
        vl53l0x_idf_deinit(&sensor_);
        sensor_ = {};
        sensor_initialized_ = false;
        return false;
    }
    ESP_LOGI(kTag, "VL53L0X ready, I2C SDA42/SCL41 address 0x29");
    return true;
}

bool Vl53l0xSafety::ReadRange(int* range_mm, VL53L0X_Error* failure) {
    if (failure != nullptr)
        *failure = VL53L0X_ERROR_NONE;
    if (sensor_standby_) {
        const VL53L0X_Error wake_error =
            VL53L0X_SetPowerMode(&sensor_, VL53L0X_POWERMODE_IDLE_LEVEL1);
        if (wake_error != VL53L0X_ERROR_NONE) {
            if (failure != nullptr)
                *failure = wake_error;
            CheckPal(wake_error, "Wake from standby");
            return false;
        }
        sensor_standby_ = false;
    }
    VL53L0X_RangingMeasurementData_t measurement{};
    const auto error = VL53L0X_PerformSingleRangingMeasurement(&sensor_, &measurement);
    if (error != VL53L0X_ERROR_NONE) {
        if (failure != nullptr)
            *failure = error;
        const int64_t now_us = esp_timer_get_time();
        if (!ranging_error_active_ || now_us - last_ranging_error_log_us_ >=
                                          static_cast<int64_t>(kRangingErrorLogIntervalMs) * 1000) {
            char message[VL53L0X_MAX_STRING_LENGTH] = {};
            VL53L0X_GetPalErrorString(error, message);
            ESP_LOGW(kTag, "Single ranging measurement failed (%d): %s", error, message);
            last_ranging_error_log_us_ = now_us;
        }
        ranging_error_active_ = true;
        return false;
    }
    if (ranging_error_active_) {
        ESP_LOGI(kTag, "Single ranging measurement recovered");
        ranging_error_active_ = false;
        last_ranging_error_log_us_ = 0;
    }
    if (measurement.RangeStatus != 0 || measurement.RangeMilliMeter < 20 ||
        measurement.RangeMilliMeter > kMaxRangeMm)
        return false;
    *range_mm = measurement.RangeMilliMeter;
    return true;
}

void Vl53l0xSafety::EnterStandby() {
    if (!sensor_initialized_ || sensor_standby_)
        return;
    if (CheckPal(VL53L0X_SetPowerMode(&sensor_, VL53L0X_POWERMODE_STANDBY_LEVEL1),
                 "Enter standby")) {
        sensor_standby_ = true;
    }
}

void Vl53l0xSafety::RunSensorTask() {
    int consecutive_failures = 0;
    while (!stopping_.load()) {
        if (!InitializeSensor()) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                sensor_ready_ = false;
                reading_valid_ = false;
                sensor_error_ =
                    "Không đọc được VL53L0X. Kiểm tra nguồn 3,3 V, GND, SDA42 và SCL41.";
            }
            PublishDriveSafety();
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(3000));
            continue;
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!sensor_ready_)
                sensor_error_.clear();
            sensor_ready_ = true;
        }
        PublishDriveSafety();

        if (calibration_requested_.exchange(false)) {
            Calibrate();
            continue;
        }

        int range_mm = 0;
        VL53L0X_Error failure = VL53L0X_ERROR_NONE;
        const bool valid = ReadRange(&range_mm, &failure);
        const bool timeout = failure == VL53L0X_ERROR_TIME_OUT;
        const bool bus_error = failure == VL53L0X_ERROR_CONTROL_INTERFACE;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (valid) {
                sensor_error_.clear();
            } else if (timeout) {
                sensor_error_ = "VL53L0X đo quá thời gian. Robot đã khóa chuyển động.";
            } else if (bus_error) {
                sensor_error_ = "Lỗi giao tiếp I²C với VL53L0X; robot đã khóa chuyển động.";
            } else {
                sensor_error_ = "Mẫu đo VL53L0X không hợp lệ; robot đã khóa chuyển động.";
            }
        }
        UpdateReading(valid, range_mm);

        // A bus failure can leave subsequent measurements timing out.
        // Optical range rejection alone must never restart the bus.
        consecutive_failures = (timeout || bus_error) ? consecutive_failures + 1 : 0;
        if (consecutive_failures >= 3) {
            ESP_LOGW(kTag, "Three consecutive I2C/timeout failures (last=%d), restarting VL53L0X",
                     failure);
            if (sensor_initialized_) {
                vl53l0x_idf_deinit(&sensor_);
                sensor_ = {};
                sensor_initialized_ = false;
                sensor_standby_ = false;
            }
            {
                std::lock_guard<std::mutex> lock(mutex_);
                sensor_ready_ = false;
                reading_valid_ = false;
                sensor_error_ = "Đang khởi tạo lại VL53L0X sau lỗi I²C hoặc quá thời gian đo.";
            }
            consecutive_failures = 0;
            PublishDriveSafety();
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(300));
            continue;
        }

        bool protection_enabled;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            protection_enabled = config_.enabled;
        }
        if (!protection_enabled)
            EnterStandby();
        const int retry_ms = protection_enabled
                                 ? (valid ? kSensorPeriodEnabledMs : kSensorFailureRetryMs)
                                 : kSensorPeriodIdleMs;
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(retry_ms));
    }

    if (sensor_initialized_) {
        vl53l0x_idf_deinit(&sensor_);
        sensor_initialized_ = false;
        sensor_standby_ = false;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        sensor_ready_ = false;
        reading_valid_ = false;
    }
    PublishDriveSafety();
    {
        std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
        task_ = nullptr;
    }
    vTaskDelete(nullptr);
}

void Vl53l0xSafety::UpdateReading(bool valid, int range_mm) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        last_read_us_ = esp_timer_get_time();
        reading_valid_ = valid;
        if (!valid) {
            obstacle_samples_ = 0;
            obstacle_ = false;
            obstacle_clear_samples_ = 0;
            edge_clear_samples_ = 0;
            // A previous edge flag describes an old position. The invalid sample
            // blocks every desk-mode movement; require a fresh valid measurement
            // to classify the robot's current position after communication returns.
            if (config_.mode == DistanceMountMode::Desk)
                table_edge_ = false;
            range_history_ = {};
            history_count_ = history_index_ = 0;
        } else {
            range_history_[history_index_] = range_mm;
            history_index_ = (history_index_ + 1) % range_history_.size();
            history_count_ = std::min(history_count_ + 1, range_history_.size());
            const int filtered = history_count_ == 3 ? Median3(range_history_) : range_mm;
            range_mm_ = filtered;

            bool obstacle_candidate = filtered <= config_.obstacle_threshold_mm;
            bool edge_candidate = false;
            if (config_.mode == DistanceMountMode::Desk && config_.desk_baseline_mm > 0) {
                const int object_delta = std::max<int32_t>(25, config_.edge_margin_mm / 3);
                obstacle_candidate = filtered + object_delta < config_.desk_baseline_mm;
                // Invalid readings (including I2C failures) are unknown, not an edge.
                // Use the current valid sample so filtering cannot delay a stop near a ledge.
                edge_candidate = range_mm > config_.desk_baseline_mm + config_.edge_margin_mm;
            }
            if (obstacle_candidate) {
                ++obstacle_samples_;
                obstacle_clear_samples_ = 0;
                obstacle_ = obstacle_ || obstacle_samples_ >= 2;
            } else {
                obstacle_samples_ = 0;
                obstacle_clear_samples_ = obstacle_ ? obstacle_clear_samples_ + 1 : 0;
                if (obstacle_clear_samples_ >= 2) {
                    obstacle_ = false;
                    obstacle_clear_samples_ = 0;
                }
            }
            if (edge_candidate) {
                // A false positive pauses motion; waiting for another sample can
                // allow the chassis to pass the safe stopping point.
                table_edge_ = true;
                edge_clear_samples_ = 0;
            } else {
                edge_clear_samples_ = table_edge_ ? edge_clear_samples_ + 1 : 0;
                if (edge_clear_samples_ >= 2) {
                    table_edge_ = false;
                    edge_clear_samples_ = 0;
                }
            }
        }
    }
    PublishDriveSafety();
}

void Vl53l0xSafety::PublishDriveSafety() {
    RobotDrive::SafetySnapshot safety;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (extension_enabled_) {
            safety.enabled = config_.enabled;
            safety.sensor_ready = sensor_ready_;
            safety.reading_valid = reading_valid_;
            const int64_t age_us = last_read_us_ == 0 ? std::numeric_limits<int64_t>::max()
                                                      : esp_timer_get_time() - last_read_us_;
            const int freshness_limit_ms =
                config_.enabled ? kSensorFreshnessEnabledMs : kSensorFreshnessIdleMs;
            if (age_us > static_cast<int64_t>(freshness_limit_ms) * 1000)
                safety.reading_valid = false;
            safety.obstacle = obstacle_;
            safety.table_edge = table_edge_;
            safety.desk_mode = config_.mode == DistanceMountMode::Desk;
            safety.calibrated =
                config_.mode == DistanceMountMode::Forward || config_.desk_baseline_mm > 0;
            safety.calibrating = calibration_running_;
            safety.range_mm = range_mm_;
            safety.explore_speed_mm_s = config_.explore_speed_mm_s;
            safety.edge_retreat_min_mm = config_.edge_retreat_min_mm;
            safety.edge_retreat_max_mm = config_.edge_retreat_max_mm;
            safety.edge_clearance_ms = config_.edge_clearance_ms;
            safety.wheel_track_mm = config_.wheel_track_mm;
            safety.edge_turn_angle_degrees = config_.edge_turn_angle_degrees;
        }
    }
    drive_.SetDistanceSafety(safety);
}

DistanceSensorStatus Vl53l0xSafety::GetStatus() const {
    DistanceSensorStatus status;
    std::lock_guard<std::mutex> lock(mutex_);
    status.supported = true;
    status.extension_enabled = extension_enabled_;
    status.config = config_;
    status.sensor_ready = sensor_ready_;
    status.reading_valid = reading_valid_;
    status.obstacle = obstacle_;
    status.table_edge = table_edge_;
    status.calibrated = config_.mode == DistanceMountMode::Forward || config_.desk_baseline_mm > 0;
    status.range_mm = range_mm_;
    status.age_ms =
        last_read_us_ == 0 ? -1 : static_cast<int>((esp_timer_get_time() - last_read_us_) / 1000);
    status.calibration_state = calibration_state_;
    if (!extension_enabled_) {
        status.state = "disabled";
        status.message = sensor_error_;
        return status;
    }
    const bool stale =
        status.age_ms < 0 ||
        status.age_ms > (config_.enabled ? kSensorFreshnessEnabledMs : kSensorFreshnessIdleMs);
    status.reading_valid = status.reading_valid && !stale;

    if (!status.sensor_ready) {
        status.state = "sensor_unavailable";
        status.message = sensor_error_.empty() ? "Đang khởi tạo cảm biến." : sensor_error_;
    } else if (calibration_running_) {
        status.state = "calibrating";
        status.message = "Đang đo mặt bàn; tạm khóa chuyển động.";
    } else if (!status.reading_valid && !sensor_error_.empty()) {
        status.state = "reading_unavailable";
        status.message = sensor_error_;
    } else if (config_.mode == DistanceMountMode::Desk && !status.calibrated) {
        status.state = "calibration_required";
        status.message = "Cần hiệu chuẩn trên mặt bàn trước khi dùng bảo vệ mép.";
    } else if (!status.reading_valid) {
        status.state = "reading_unavailable";
        status.message = sensor_error_.empty()
                             ? "Không có số đo hợp lệ mới; robot đang khóa chuyển động."
                             : sensor_error_;
    } else if (status.table_edge) {
        status.state = "table_edge";
        status.message = "Mẫu hợp lệ vượt ngưỡng mép; bánh tiến và thao tác xoay đã khóa.";
    } else if (status.obstacle) {
        status.state = "obstacle";
        status.message = "Có vật cản trong vùng đo.";
    } else if (config_.enabled) {
        status.state = "clear";
        status.message = "Đường đo đang thông thoáng.";
    } else {
        status.state = "monitoring";
        status.message = "Theo dõi tiết kiệm; bảo vệ chuyển động đang tắt.";
    }
    return status;
}

bool Vl53l0xSafety::Configure(const DistanceSafetyConfig& config) {
    if (!RobotSettings::ValidateDistanceSafety(config))
        return false;
    DistanceSafetyConfig updated = config;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!extension_enabled_)
            return false;
        if (updated.mode != config_.mode && updated.mode == DistanceMountMode::Desk)
            updated.desk_baseline_mm = 0;
    }
    if (settings_.SaveDistanceSafety(updated) != ESP_OK)
        return false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        config_ = updated;
        obstacle_samples_ = 0;
        obstacle_clear_samples_ = edge_clear_samples_ = 0;
        obstacle_ = table_edge_ = false;
        reading_valid_ = false;
        last_read_us_ = 0;
        range_history_ = {};
        history_count_ = history_index_ = 0;
        calibration_state_ =
            updated.mode == DistanceMountMode::Desk && updated.desk_baseline_mm == 0 ? "required"
                                                                                     : "idle";
    }
    PublishDriveSafety();
    if (task_ != nullptr && updated.enabled)
        xTaskNotifyGive(task_);
    return true;
}

bool Vl53l0xSafety::CalibrateDeskSurface() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!extension_enabled_ || !sensor_ready_ || config_.mode != DistanceMountMode::Desk ||
            calibration_running_)
            return false;
        calibration_running_ = true;
        calibration_state_ = "running";
        reading_valid_ = false;
        last_read_us_ = 0;
    }
    PublishDriveSafety();
    drive_.Stop();
    calibration_requested_.store(true);
    if (task_ != nullptr)
        xTaskNotifyGive(task_);
    return true;
}

bool Vl53l0xSafety::Calibrate() {
    std::array<int, 7> samples{};
    bool valid = true;
    for (size_t index = 0; index < samples.size() && !stopping_.load(); ++index) {
        if (!ReadRange(&samples[index])) {
            valid = false;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    std::sort(samples.begin(), samples.end());
    const int spread = samples.back() - samples.front();
    if (!valid || spread > 40 || samples[3] < 20 || samples[3] > kMaxRangeMm) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            calibration_running_ = false;
            calibration_state_ = "failed";
        }
        PublishDriveSafety();
        return false;
    }

    DistanceSafetyConfig updated;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        updated = config_;
        updated.desk_baseline_mm = samples[3];
    }
    if (settings_.SaveDistanceSafety(updated) != ESP_OK) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            calibration_running_ = false;
            calibration_state_ = "failed";
        }
        PublishDriveSafety();
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        config_ = updated;
        calibration_running_ = false;
        calibration_state_ = "success";
        obstacle_samples_ = 0;
        edge_clear_samples_ = obstacle_clear_samples_ = 0;
        table_edge_ = obstacle_ = false;
        reading_valid_ = false;
        last_read_us_ = 0;
        range_history_ = {};
        history_count_ = history_index_ = 0;
    }
    ESP_LOGI(kTag, "Desk surface calibrated at %d mm", updated.desk_baseline_mm);
    PublishDriveSafety();
    return true;
}

bool Vl53l0xSafety::CanExplore() const {
    const auto status = GetStatus();
    return status.extension_enabled && status.config.enabled && status.sensor_ready &&
           status.reading_valid && status.calibrated && status.calibration_state != "running";
}

}  // namespace kynangso
