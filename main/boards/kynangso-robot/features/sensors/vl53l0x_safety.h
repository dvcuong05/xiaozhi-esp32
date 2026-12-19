#ifndef KYNANGSO_VL53L0X_SAFETY_H_
#define KYNANGSO_VL53L0X_SAFETY_H_

#include "core/robot_settings.h"
#include "features/motion/robot_drive.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>

#include <sdkconfig.h>

#if CONFIG_KYNANGSO_ROBOT_VL53L0X_SUPPORT
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <vl53l0x_api.h>
#include <vl53l0x_idf.h>
#endif

namespace kynangso {

struct DistanceSensorStatus {
    DistanceSafetyConfig config;
    bool supported = false;
    bool extension_enabled = false;
    bool sensor_ready = false;
    bool reading_valid = false;
    bool obstacle = false;
    bool table_edge = false;
    bool calibrated = false;
    int range_mm = 0;
    int age_ms = -1;
    int raw_mm = -1;
    int range_status = -1;
    int driver_error = 0;
    std::string state;
    std::string message;
    std::string calibration_state;
};

#if CONFIG_KYNANGSO_ROBOT_VL53L0X_SUPPORT
class Vl53l0xSafety {
public:
    Vl53l0xSafety(RobotSettings& settings, RobotDrive& drive);
    ~Vl53l0xSafety();

    bool Start();
    bool Stop();
    DistanceSensorStatus GetStatus() const;
    bool Configure(const DistanceSafetyConfig& config);
    bool CalibrateDeskSurface();
    bool CanExplore() const;

private:
    static void SensorTask(void* context);
    void RunSensorTask();
    bool InitializeSensor(esp_err_t& probe);
    struct Reading {
        int mm = -1;
        int status = -1;
        VL53L0X_Error error = VL53L0X_ERROR_NONE;
        bool Valid() const;
    };
    Reading ReadRange();
    void EnterStandby();
    bool Calibrate();
    void PublishDriveSafety();
    void UpdateReading(const Reading& sample);
    static const char* PalError(VL53L0X_Error error, char* buffer, size_t size);

    RobotSettings& settings_;
    RobotDrive& drive_;
    mutable std::mutex lifecycle_mutex_;
    mutable std::mutex mutex_;
    DistanceSafetyConfig config_;
    TaskHandle_t task_ = nullptr;
    bool extension_enabled_ = false;
    bool stop_in_progress_ = false;
    std::atomic<bool> stopping_{false};
    std::atomic<bool> calibration_requested_{false};
    bool sensor_ready_ = false;
    bool reading_valid_ = false;
    bool obstacle_ = false;
    bool table_edge_ = false;
    bool calibration_running_ = false;
    std::string calibration_state_ = "idle";
    std::string sensor_error_;
    Reading last_sample_;
    int range_mm_ = 0;
    int obstacle_samples_ = 0;
    int obstacle_clear_samples_ = 0;
    int edge_clear_samples_ = 0;
    int64_t last_read_us_ = 0;
    std::array<int, 3> range_history_{};
    size_t history_count_ = 0;
    size_t history_index_ = 0;
    VL53L0X_Dev_t sensor_{};
    bool sensor_initialized_ = false;
    bool sensor_standby_ = false;
    bool ranging_error_active_ = false;
    int64_t last_ranging_error_log_us_ = 0;
};
#else
class Vl53l0xSafety {
public:
    Vl53l0xSafety(RobotSettings&, RobotDrive&) {}
    bool Start() { return false; }
    bool Stop() { return true; }
    DistanceSensorStatus GetStatus() const {
        DistanceSensorStatus status;
        status.message = "VL53L0X chưa được biên dịch vào firmware.";
        status.state = "unsupported";
        return status;
    }
    bool Configure(const DistanceSafetyConfig&) { return false; }
    bool CalibrateDeskSurface() { return false; }
    bool CanExplore() const { return false; }
};
#endif

}  // namespace kynangso

#endif  // KYNANGSO_VL53L0X_SAFETY_H_
