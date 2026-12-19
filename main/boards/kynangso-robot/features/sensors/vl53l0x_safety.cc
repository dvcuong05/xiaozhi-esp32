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
// Delays follow single-shot conversion. Never shorten the optical timing budget.
constexpr int kSensorPeriodEnabledMs = 60;
constexpr int kSensorPeriodMovingMs = 10;
constexpr int kSensorPeriodIdleMs = 3000;
constexpr int kSensorFreshnessEnabledMs = RobotDrive::kSafetyFreshnessMs;
constexpr int kSensorFreshnessIdleMs = 4500;
constexpr int kSensorFailureRetryMs = 150;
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
        calibration_requested_.store(false);
        history_count_ = history_index_ = 0;
        obstacle_samples_ = obstacle_clear_samples_ = edge_clear_samples_ = 0;
        last_sample_ = {};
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

bool Vl53l0xSafety::InitializeSensor(esp_err_t& probe) {
    probe = ESP_OK;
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
    // Registering an IDF device handle does not confirm a physical ACK.
    const auto bus = static_cast<i2c_master_bus_handle_t>(sensor_.i2c_bus_handle);
    probe = i2c_master_probe(bus, config.i2c_address_7bit, 50);
    if (probe == ESP_ERR_TIMEOUT && sensor_.owns_i2c_bus && i2c_master_bus_reset(bus) == ESP_OK)
        probe = i2c_master_probe(bus, config.i2c_address_7bit, 50);
    if (probe != ESP_OK) {
        vl53l0x_idf_deinit(&sensor_);
        sensor_ = {};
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

bool Vl53l0xSafety::Reading::Valid() const {
    // A valid near return is useful on low-mounted boards. Never convert a
    // zero, missing return or failed optical quality check into a safe desk.
    return error == VL53L0X_ERROR_NONE && status == 0 && mm > 0 && mm <= kMaxRangeMm;
}

Vl53l0xSafety::Reading Vl53l0xSafety::ReadRange() {
    if (sensor_standby_) {
        const VL53L0X_Error wake_error =
            VL53L0X_SetPowerMode(&sensor_, VL53L0X_POWERMODE_IDLE_LEVEL1);
        if (wake_error != VL53L0X_ERROR_NONE) {
            CheckPal(wake_error, "Wake from standby");
            return {.error = wake_error};
        }
        sensor_standby_ = false;
    }
    VL53L0X_RangingMeasurementData_t measurement{};
    const auto error = VL53L0X_PerformSingleRangingMeasurement(&sensor_, &measurement);
    if (error != VL53L0X_ERROR_NONE) {
        const int64_t now_us = esp_timer_get_time();
        if (!ranging_error_active_ || now_us - last_ranging_error_log_us_ >=
                                          static_cast<int64_t>(kRangingErrorLogIntervalMs) * 1000) {
            char message[VL53L0X_MAX_STRING_LENGTH] = {};
            VL53L0X_GetPalErrorString(error, message);
            ESP_LOGW(kTag, "Single ranging measurement failed (%d): %s", error, message);
            last_ranging_error_log_us_ = now_us;
        }
        ranging_error_active_ = true;
        return {.error = error};
    }
    if (ranging_error_active_) {
        ESP_LOGI(kTag, "Single ranging measurement recovered");
        ranging_error_active_ = false;
        last_ranging_error_log_us_ = 0;
    }
    return {.mm = measurement.RangeMilliMeter, .status = measurement.RangeStatus};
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
    int init_retry_ms = 500;
    esp_err_t previous_probe = ESP_OK;
    while (!stopping_.load()) {
        esp_err_t probe;
        if (!InitializeSensor(probe)) {
            if (probe != ESP_OK && probe != previous_probe)
                ESP_LOGW(kTag, "VL53L0X probe at 0x29 (SDA42/SCL41): %s", esp_err_to_name(probe));
            previous_probe = probe;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                sensor_ready_ = false;
                reading_valid_ = false;
                last_read_us_ = 0;
                range_mm_ = 0;
                if (calibration_running_) {
                    calibration_requested_.store(false);
                    calibration_running_ = false;
                    calibration_state_ = "failed";
                }
                if (probe == ESP_ERR_NOT_FOUND)
                    sensor_error_ =
                        "Không có phản hồi I²C tại 0x29. Kiểm tra 3,3 V, GND, SDA42 và SCL41.";
                else if (probe == ESP_ERR_TIMEOUT)
                    sensor_error_ =
                        "Bus I²C quá thời gian. Kiểm tra dây và điện trở kéo lên SDA42/SCL41.";
                else
                    sensor_error_ = "Không khởi tạo được VL53L0X. Kiểm tra kết nối và nguồn.";
            }
            PublishDriveSafety();
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(init_retry_ms));
            init_retry_ms = std::min(init_retry_ms * 2, 5000);
            continue;
        }
        previous_probe = ESP_OK;
        init_retry_ms = 500;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!sensor_ready_)
                sensor_error_.clear();
            sensor_ready_ = true;
        }

        if (calibration_requested_.exchange(false)) {
            Calibrate();
            continue;
        }

        const Reading sample = ReadRange();
        const auto failure = sample.error;
        const bool timeout = failure == VL53L0X_ERROR_TIME_OUT;
        const bool bus_error = failure == VL53L0X_ERROR_CONTROL_INTERFACE;
        UpdateReading(sample);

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
        int retry_ms = kSensorPeriodIdleMs;
        if (protection_enabled) {
            retry_ms = drive_.NeedsFastRanging() ? kSensorPeriodMovingMs : kSensorPeriodEnabledMs;
            if (failure != VL53L0X_ERROR_NONE)
                retry_ms = kSensorFailureRetryMs;
        }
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

void Vl53l0xSafety::UpdateReading(const Reading& sample) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!extension_enabled_ || calibration_running_)
            return;
        const int range_mm = sample.mm;
        const int64_t now = esp_timer_get_time();
        if (config_.enabled && now - last_read_us_ >= kSensorFreshnessEnabledMs * 1000) {
            history_count_ = history_index_ = 0;
            edge_clear_samples_ = obstacle_clear_samples_ = 0;
        }
        last_sample_ = sample;
        last_read_us_ = now;
        reading_valid_ = sample.Valid();
        if (!reading_valid_) {
            range_mm_ = 0;
            if (sample.error == VL53L0X_ERROR_TIME_OUT)
                sensor_error_ = "VL53L0X đo quá thời gian.";
            else if (sample.error == VL53L0X_ERROR_CONTROL_INTERFACE)
                sensor_error_ = "Lỗi giao tiếp I²C với VL53L0X.";
            else if (sample.error != VL53L0X_ERROR_NONE)
                sensor_error_ = "Lỗi trình điều khiển VL53L0X.";
            else if (sample.status == 1)
                sensor_error_ = "Nhiễu quang học. Kiểm tra ánh sáng chiếu vào cảm biến.";
            else if (sample.status == 2)
                sensor_error_ = "Tín hiệu phản xạ yếu. Kiểm tra bề mặt và cửa sổ cảm biến.";
            else if (sample.status == 3 || (sample.status == 0 && sample.mm == 0))
                sensor_error_ = "Khoảng cách quá gần hoặc bằng 0. Thử nâng vị trí lắp cảm biến.";
            else if (sample.status == 4)
                sensor_error_ = "Lỗi pha đo. Kiểm tra vật che và phản xạ gần cảm biến.";
            else if (sample.status == 5)
                sensor_error_ = "VL53L0X báo lỗi phần cứng.";
            else
                sensor_error_ = "Mẫu đo ngoài dải hoặc chưa cập nhật.";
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
            sensor_error_.clear();
            range_history_[history_index_] = range_mm;
            history_index_ = (history_index_ + 1) % range_history_.size();
            history_count_ = std::min(history_count_ + 1, range_history_.size());
            const int filtered = history_count_ == 3 ? Median3(range_history_) : range_mm;
            range_mm_ = filtered;
            // After a gap never release the desk interlock on one clear sample.
            if (config_.enabled && config_.mode == DistanceMountMode::Desk && history_count_ < 2) {
                reading_valid_ = false;
                sensor_error_ = "Đang xác nhận lại mặt bàn.";
            }

            const bool obstacle_candidate = config_.mode == DistanceMountMode::Forward &&
                                            range_mm <= config_.obstacle_threshold_mm;
            bool edge_candidate = false;
            if (config_.mode == DistanceMountMode::Desk && config_.desk_baseline_mm > 0) {
                const int object_delta = std::max<int32_t>(25, config_.edge_margin_mm / 3);
                if (range_mm + object_delta < config_.desk_baseline_mm) {
                    // A shifted mounting height is not evidence of an escape path.
                    reading_valid_ = false;
                    sensor_error_ =
                        "Gần hơn nhiều so với mốc bàn. Kiểm tra vật che hoặc hiệu chuẩn lại khi "
                        "robot đứng trên bánh.";
                    history_count_ = history_index_ = 0;
                }
                // Invalid readings (including I2C failures) are unknown, not an edge.
                // Use the current valid sample so filtering cannot delay a stop near a ledge.
                edge_candidate = range_mm > config_.desk_baseline_mm + config_.edge_margin_mm;
            }
            if (obstacle_candidate) {
                obstacle_samples_ = std::min(2, obstacle_samples_ + 1);
                obstacle_clear_samples_ = 0;
                obstacle_ = obstacle_ || obstacle_samples_ >= 2 || range_mm < 20;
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
                range_mm_ = range_mm;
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
            safety.sample_ms = static_cast<uint32_t>(last_read_us_ / 1000);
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
            safety.calibrated = config_.mode == DistanceMountMode::Forward ||
                                (config_.desk_baseline_mm > 0 && calibration_state_ != "failed");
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
    status.calibrated = config_.mode == DistanceMountMode::Forward ||
                        (config_.desk_baseline_mm > 0 && calibration_state_ != "failed");
    status.range_mm = range_mm_;
    if (last_read_us_ != 0) {
        status.raw_mm = last_sample_.mm;
        status.range_status = last_sample_.status;
        status.driver_error = last_sample_.error;
    }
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
        status.age_ms >= (config_.enabled ? kSensorFreshnessEnabledMs : kSensorFreshnessIdleMs);
    status.reading_valid = status.reading_valid && !stale;
    if (!status.reading_valid) {
        status.range_mm = 0;
        status.obstacle = status.table_edge = false;
    }

    if (!status.sensor_ready) {
        status.state = "sensor_unavailable";
        status.message = sensor_error_.empty() ? "Đang khởi tạo cảm biến." : sensor_error_;
    } else if (calibration_running_) {
        status.state = "calibrating";
        status.message = "Đang đo mặt bàn; tạm khóa chuyển động.";
    } else if (!stale && !status.reading_valid && last_sample_.Valid() &&
               config_.mode == DistanceMountMode::Desk && status.calibrated) {
        status.state = history_count_ == 0 ? "baseline_mismatch" : "confirming";
        status.message = sensor_error_;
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
    std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
    DistanceSafetyConfig updated = config;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!extension_enabled_ || calibration_running_ || stopping_.load())
            return false;
        updated.desk_baseline_mm = config_.desk_baseline_mm;
        if (updated.mode != config_.mode && updated.mode == DistanceMountMode::Desk)
            updated.desk_baseline_mm = 0;
    }
    if (settings_.SaveDistanceSafety(updated) != ESP_OK)
        return false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        config_ = updated;
        sensor_error_.clear();
        obstacle_samples_ = 0;
        obstacle_clear_samples_ = edge_clear_samples_ = 0;
        obstacle_ = table_edge_ = false;
        reading_valid_ = false;
        last_read_us_ = 0;
        range_history_ = {};
        history_count_ = history_index_ = 0;
        if (calibration_state_ != "failed" || updated.mode != DistanceMountMode::Desk)
            calibration_state_ =
                updated.mode == DistanceMountMode::Desk && updated.desk_baseline_mm == 0
                    ? "required"
                    : "idle";
    }
    PublishDriveSafety();
    if (task_ != nullptr && updated.enabled)
        xTaskNotifyGive(task_);
    return true;
}

bool Vl53l0xSafety::CalibrateDeskSurface() {
    std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex_);
    if (stopping_.load() || task_ == nullptr)
        return false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!extension_enabled_ || !sensor_ready_ || config_.mode != DistanceMountMode::Desk ||
            calibration_running_)
            return false;
        calibration_running_ = true;
        sensor_error_.clear();
        history_count_ = history_index_ = 0;
        obstacle_samples_ = obstacle_clear_samples_ = edge_clear_samples_ = 0;
        obstacle_ = table_edge_ = false;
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
    // Allow transient optical rejection, but require seven consecutive
    // usable returns. Never mix measurements across a communication error.
    size_t count = 0;
    for (int attempt = 0; attempt < 12 && count < samples.size(); ++attempt) {
        if (stopping_.load())
            return false;
        const auto sample = ReadRange();
        if (sample.error != VL53L0X_ERROR_NONE)
            break;
        if (sample.Valid())
            samples[count++] = sample.mm;
        else
            count = 0;
        if (count < samples.size())
            vTaskDelay(pdMS_TO_TICKS(40));
    }
    if (stopping_.load())
        return false;
    std::sort(samples.begin(), samples.end());
    const int spread = samples.back() - samples.front();
    const int max_spread = std::clamp(samples[3] / 3, 12, 40);
    if (count != samples.size() || spread > max_spread) {
        ESP_LOGW(kTag, "Desk calibration rejected: valid streak=%u, spread=%d mm",
                 static_cast<unsigned>(count), spread);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            calibration_running_ = false;
            calibration_state_ = "failed";
            reading_valid_ = false;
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
            reading_valid_ = false;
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
