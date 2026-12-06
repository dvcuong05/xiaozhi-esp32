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

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <vl53l0x_api.h>
#include <vl53l0x_idf.h>

namespace kynangso {

struct DistanceSensorStatus {
    DistanceSafetyConfig config;
    bool sensor_ready = false;
    bool reading_valid = false;
    bool obstacle = false;
    bool table_edge = false;
    bool calibrated = false;
    int range_mm = 0;
    int age_ms = -1;
    std::string state;
    std::string message;
    std::string calibration_state;
};

// Board-local, low-rate VL53L0X service. Sensor I/O and calibration run outside
// the audio and application event-loop tasks.
class Vl53l0xSafety {
public:
    Vl53l0xSafety(RobotSettings& settings, RobotDrive& drive);
    ~Vl53l0xSafety();

    bool Start();
    DistanceSensorStatus GetStatus() const;
    bool Configure(const DistanceSafetyConfig& config);
    bool CalibrateDeskSurface();
    bool CanExplore() const;

private:
    static void SensorTask(void* context);
    void RunSensorTask();
    bool InitializeSensor();
    bool ReadRange(int* range_mm, bool* communication_error = nullptr);
    void EnterStandby();
    bool Calibrate();
    void PublishDriveSafety();
    void UpdateReading(bool valid, int range_mm);
    static const char* PalError(VL53L0X_Error error, char* buffer, size_t size);

    RobotSettings& settings_;
    RobotDrive& drive_;
    mutable std::mutex mutex_;
    DistanceSafetyConfig config_;
    TaskHandle_t task_ = nullptr;
    std::atomic<bool> stopping_{false};
    std::atomic<bool> calibration_requested_{false};
    bool sensor_ready_ = false;
    bool reading_valid_ = false;
    bool obstacle_ = false;
    bool table_edge_ = false;
    bool calibration_running_ = false;
    std::string calibration_state_ = "idle";
    std::string sensor_error_;
    int range_mm_ = 0;
    int obstacle_samples_ = 0;
    int obstacle_clear_samples_ = 0;
    int edge_clear_samples_ = 0;
    int consecutive_i2c_errors_ = 0;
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

}  // namespace kynangso

#endif  // KYNANGSO_VL53L0X_SAFETY_H_
