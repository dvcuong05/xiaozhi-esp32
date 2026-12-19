#ifndef KYNANGSO_ROBOT_DRIVE_H_
#define KYNANGSO_ROBOT_DRIVE_H_

#include "features/motion/exploration_cue.h"

#include <driver/gpio.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <atomic>
#include <functional>
#include <mutex>

// Two DC motors on the two H-bridges of an L298N, not a four-coil stepper.
class RobotDrive {
public:
    using ExplorationObserver = std::function<void(kynangso::ExplorationCue, int)>;

    enum class Direction { Forward, Backward, Left, Right };
    enum class Routine { Lively, Dance, Explore };
    enum class LightCue { Off, Pause, Left, Right, Forward, Backward, DanceWarm, DanceCool };
    enum class SafetyBlockReason { None, SensorUnavailable, Hazard };
    using SafetyObserver = std::function<void(bool, SafetyBlockReason, int, bool)>;
    static constexpr int kSafetyFreshnessMs = 250;
    struct SafetySnapshot {
        uint32_t sample_ms = 0;
        bool enabled = false;
        bool sensor_ready = false;
        bool reading_valid = false;
        bool obstacle = false;
        bool table_edge = false;
        bool desk_mode = false;
        bool calibrated = false;
        bool calibrating = false;
        int range_mm = 0;
        int explore_speed_mm_s = 80;
        int edge_retreat_min_mm = 180;
        int edge_retreat_max_mm = 300;
        int edge_clearance_ms = 700;
        int wheel_track_mm = 100;
        int edge_turn_angle_degrees = 240;
    };
    static constexpr int kMaxSteps = 30000;
    static constexpr int kMinDelayMs = 1;
    static constexpr int kMaxDelayMs = 100;
    static constexpr int kMaxRunTimeMs = 10000;
    static constexpr int kJoystickLeaseMs = 300;

    RobotDrive(gpio_num_t left_a, gpio_num_t left_b, gpio_num_t right_a, gpio_num_t right_b);
    ~RobotDrive();

    bool Move(Direction direction, int steps, int delay_ms = 0);
    bool MoveSlow(Direction direction, int duration_ms, int power_percent);
    bool DriveJoystick(int x, int y, int& turn);
    SafetyBlockReason GetJoystickSafetyBlockReason(int x, int y) const;
    bool Step(int steps, int delay_ms = 0);
    bool StartRoutine(Routine routine);
    bool NeedsFastRanging() const {
        return running_.load() || emotion_active_.load() || IsRoutineRunning();
    }
    bool IsRoutineRunning() const { return routine_running_.load(); }
    bool IsSafetyAlertActive() const { return safety_alert_active_.load(); }
    void CancelRoutineForManualControl();
    LightCue GetRoutineLightCue() const {
        return !routine_running_.load() || routine_cancel_.load() ? LightCue::Off
                                                                  : routine_light_.load();
    }
    void Stop();
    void SetInhibited(bool inhibited) {
        inhibited_.store(inhibited);
        if (inhibited)
            Stop();
    }
    void SetSpeed(int delay_ms);
    bool SetCalibration(bool left_inverted, bool right_inverted, int left_power, int right_power,
                        bool swap_channels);
    void SetDistanceSafety(const SafetySnapshot& status);
    void SetExplorationObserver(ExplorationObserver observer);
    void SetSafetyObserver(SafetyObserver observer);
    SafetySnapshot GetDistanceSafety() const;
    bool CanStartExploration() const;
    void ConfigureEmotionMotion(bool enabled, int intensity);
    void SetSpeaking(bool speaking);
    bool PlayEmotion(int preset, bool preview = false);

private:
    std::atomic<bool> inhibited_{false};
    std::atomic<bool> safety_enabled_{false};
    std::atomic<bool> safety_sensor_ready_{false};
    bool HasFreshReading() const;
    int64_t NextStopCheckUs(int64_t remaining_us) const;
    std::atomic<uint32_t> safety_sample_ms_{0};
    std::atomic<bool> safety_reading_valid_{false};
    std::atomic<bool> safety_obstacle_{false};
    std::atomic<bool> safety_table_edge_{false};
    std::atomic<bool> safety_desk_mode_{false};
    std::atomic<bool> safety_calibrated_{false};
    std::atomic<bool> safety_calibrating_{false};
    std::atomic<int> safety_range_mm_{0};
    std::atomic<int> safety_explore_speed_mm_s_{80};
    std::atomic<int> safety_edge_retreat_min_mm_{180};
    std::atomic<int> safety_edge_retreat_max_mm_{300};
    std::atomic<int> safety_edge_clearance_ms_{700};
    std::atomic<int> safety_wheel_track_mm_{100};
    std::atomic<int> safety_edge_turn_angle_degrees_{240};
    gpio_num_t left_a_;
    gpio_num_t left_b_;
    gpio_num_t right_a_;
    gpio_num_t right_b_;
    SemaphoreHandle_t mutex_ = nullptr;
    esp_timer_handle_t stop_timer_ = nullptr;
    int delay_ms_ = 1;
    bool swap_channels_ = false;
    bool left_inverted_ = false;
    bool right_inverted_ = true;
    int left_power_ = 100;
    int right_power_ = 100;
    bool pwm_ready_ = false;
    bool InitPwmLocked();
    std::atomic<bool> running_{false};
    int active_left_ = 0;
    int active_right_ = 0;
    int64_t deadline_us_ = 0;
    esp_timer_handle_t emotion_timer_ = nullptr;
    bool emotion_enabled_ = false;
    bool speaking_ = false;
    std::atomic<bool> emotion_active_{false};
    bool emotion_preview_ = false;
    bool emotion_suppressed_ = false;
    int emotion_intensity_ = 60;
    int emotion_preset_ = -1;
    int emotion_phase_ = 0;
    int64_t emotion_deadline_ = 0;
    static void EmotionTimer(void* context);
    void CancelEmotionLocked();
    TaskHandle_t routine_task_ = nullptr;
    Routine routine_ = Routine::Lively;
    Routine pending_routine_ = Routine::Lively;
    bool routine_handoff_pending_ = false;
    std::atomic<bool> routine_cancel_{false};
    std::atomic<bool> routine_running_{false};
    std::atomic<LightCue> routine_light_{LightCue::Off};
    std::mutex exploration_observer_mutex_;
    ExplorationObserver exploration_observer_;
    SafetyObserver safety_observer_;
    std::atomic<bool> safety_alert_active_{false};
    std::atomic<SafetyBlockReason> safety_alert_reason_{SafetyBlockReason::None};
    std::atomic<bool> safety_alert_table_edge_{false};

    static void StopTimer(void* context);
    static void RoutineTask(void* context);
    void RunRoutine(Routine routine);
    bool MoveWheels(int left, int right, int steps, int delay_ms, int power_override = -1,
                    int right_power_override = -1);
    void StopMotion();
    void SetOutputsLocked(int left, int right, int power_override = -1,
                          int right_power_override = -1);
    bool MotionAllowed(int left, int right) const;
    void PublishExplorationCue(kynangso::ExplorationCue cue, int range_mm);
    void ReportSafetyBlock(SafetyBlockReason reason, int range_mm, bool table_edge);
    void ClearSafetyBlock();
    SafetyBlockReason GetMotionSafetyBlockReason(int left, int right) const;
    void RunExploration();
};

#endif  // KYNANGSO_ROBOT_DRIVE_H_
