#include "features/motion/robot_drive.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <utility>

#include <driver/ledc.h>
#include <esp_log.h>
#include <esp_random.h>

namespace {
constexpr char kTag[] = "RobotDrive";
// The TFT backlight owns low-speed timer 0/channel 0.
constexpr ledc_mode_t kMotorMode = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t kMotorTimer = LEDC_TIMER_2;
constexpr ledc_channel_t kMotorChannels[] = {LEDC_CHANNEL_4, LEDC_CHANNEL_5, LEDC_CHANNEL_6,
                                             LEDC_CHANNEL_7};
constexpr uint32_t kMotorMaxDuty = (1U << 8) - 1;
constexpr int kExploreMotorPowerPercent = 85;
constexpr int kExploreKickPowerPercent = 90;
constexpr int kExploreInnerWheelPowerPercent = 55;
constexpr int kExploreMotorLeaseMs = 260;
constexpr int kExploreControlIntervalMs = 100;
constexpr int kExploreCruiseMinMs = 300;
constexpr int kExploreCruiseRangeMs = 501;
constexpr int kExploreSweepMinMs = 250;
constexpr int kExploreSweepRangeMs = 301;
constexpr int kExploreBounceReverseMinMs = 120;
constexpr int kExploreBounceReverseRangeMs = 181;
constexpr int kExploreBounceForwardMinMs = 100;
constexpr int kExploreBounceForwardRangeMs = 151;
constexpr int kExploreWiggleMinMs = 250;
constexpr int kExploreWiggleRangeMs = 251;
constexpr int kExplorePauseMinMs = 80;
constexpr int kExplorePauseRangeMs = 171;
constexpr int kExploreSurprisePauseMs = 180;
constexpr int kExploreObstacleRetreatMinMm = 60;
constexpr int kExploreObstacleRetreatMaxMm = 150;
constexpr int kExploreBackoffExtensionMs = 150;
constexpr int kExploreTurnMs = 700;
constexpr int kExploreObstacleEscapeArcMinMs = 300;
constexpr int kExploreObstacleEscapeArcRangeMs = 201;
constexpr int kExploreMaxObstacleEscapeArcs = 4;
constexpr int kExploreTurnPowerPercent = 85;
constexpr int kExploreMaxEdgeRecoveries = 8;
constexpr int kExploreEdgeTurnEscalationDegrees = 20;
constexpr int kExploreEdgeTurnMaxDegrees = 300;
constexpr int kExploreEdgeProgressResetMs = 2500;
constexpr int kExploreMaxObstacleRecoveries = 10;
constexpr int kExploreSensorStartupWaitMs = 2500;
constexpr int kExploreSensorPollMs = 50;
constexpr int kExploreSensorRecoveryWaitMs = 3000;
constexpr int kExploreSensorRecoveryIntervalMs = 120;

int DurationForDistanceMm(int distance_mm, int speed_mm_s) {
    return (distance_mm * 1000 + speed_mm_s - 1) / speed_mm_s;
}

int DurationForPivotDegrees(int angle_degrees, int wheel_track_mm, int speed_mm_s) {
    constexpr double kPi = 3.14159265358979323846;
    const double duration_ms =
        static_cast<double>(angle_degrees) * kPi * wheel_track_mm * 1000.0 / (360.0 * speed_mm_s);
    return static_cast<int>(std::ceil(duration_ms));
}

void MapJoystickAxesToWheels(int x, int y, int& left, int& right, int& turn) {
    turn = 0;
    if (std::abs(x) <= 15 && std::abs(y) <= 15) {
        left = right = 0;
        return;
    }
    const int direction = y > 0 ? 1 : -1;
    if (std::abs(y) <= 15) {
        turn = x > 0 ? 1 : -1;
        left = turn;
        right = -turn;
        return;
    }
    if (std::abs(x) <= 15 || std::abs(x) * 3 < std::abs(y)) {
        left = right = direction;
        return;
    }
    turn = x > 0 ? 1 : -1;
    if (x * y > 0) {
        left = direction;
        right = 0;
    } else {
        left = 0;
        right = direction;
    }
}

}  // namespace

RobotDrive::RobotDrive(gpio_num_t left_a, gpio_num_t left_b, gpio_num_t right_a, gpio_num_t right_b)
    : left_a_(left_a), left_b_(left_b), right_a_(right_a), right_b_(right_b) {
    gpio_config_t pins = {};
    pins.pin_bit_mask =
        (1ULL << left_a_) | (1ULL << left_b_) | (1ULL << right_a_) | (1ULL << right_b_);
    pins.mode = GPIO_MODE_OUTPUT;
    if (gpio_config(&pins) != ESP_OK) {
        ESP_LOGE(kTag, "Cannot configure motor GPIOs");
        return;
    }
    gpio_set_level(left_a_, 0);
    gpio_set_level(left_b_, 0);
    gpio_set_level(right_a_, 0);
    gpio_set_level(right_b_, 0);
    mutex_ = xSemaphoreCreateMutex();
    if (mutex_ == nullptr) {
        ESP_LOGE(kTag, "Cannot create motor mutex");
        return;
    }
    const esp_timer_create_args_t timer_args = {
        .callback = StopTimer,
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "robot_drive_stop",
    };
    if (esp_timer_create(&timer_args, &stop_timer_) != ESP_OK) {
        ESP_LOGE(kTag, "Cannot create motor stop timer");
    }
    const esp_timer_create_args_t emotion_args = {
        .callback = EmotionTimer,
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "robot_emotion",
    };
    if (esp_timer_create(&emotion_args, &emotion_timer_) != ESP_OK) {
        ESP_LOGE(kTag, "Cannot create emotion timer");
    }
}

RobotDrive::~RobotDrive() {
    Stop();
    if (pwm_ready_) {
        for (const auto channel : kMotorChannels)
            ledc_stop(kMotorMode, channel, 0);
    }
    if (emotion_timer_ != nullptr)
        esp_timer_delete(emotion_timer_);
    for (int wait_ms = 0; routine_running_.load() && wait_ms < 500; wait_ms += 10) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    if (routine_task_ != nullptr) {
        vTaskDelete(routine_task_);
        routine_task_ = nullptr;
    }
    if (stop_timer_ != nullptr) {
        esp_timer_delete(stop_timer_);
    }
    if (mutex_ != nullptr) {
        vSemaphoreDelete(mutex_);
    }
}

bool RobotDrive::InitPwmLocked() {
    ledc_timer_config_t timer{};
    timer.speed_mode = kMotorMode;
    timer.duty_resolution = LEDC_TIMER_8_BIT;
    timer.timer_num = kMotorTimer;
    timer.freq_hz = 16000;
    timer.clk_cfg = LEDC_AUTO_CLK;
    if (ledc_timer_config(&timer) != ESP_OK)
        return false;
    const gpio_num_t pins[] = {left_a_, left_b_, right_a_, right_b_};
    uint64_t pin_mask = 0;
    for (const auto pin : pins)
        pin_mask |= 1ULL << pin;
    const auto restore_gpio_outputs = [&]() {
        gpio_config_t outputs{};
        outputs.pin_bit_mask = pin_mask;
        outputs.mode = GPIO_MODE_OUTPUT;
        if (gpio_config(&outputs) != ESP_OK)
            ESP_LOGE(kTag, "Cannot restore motor GPIO outputs after PWM setup failure");
        for (const auto pin : pins)
            gpio_set_level(pin, 0);
    };
    // These pins were initialized as GPIO outputs for the non-PWM drive path.
    // Release that reservation before LEDC claims the same GPIO matrix outputs.
    for (const auto pin : pins) {
        if (gpio_reset_pin(pin) != ESP_OK) {
            restore_gpio_outputs();
            return false;
        }
    }
    for (size_t i = 0; i < std::size(pins); ++i) {
        ledc_channel_config_t output{};
        output.gpio_num = pins[i];
        output.speed_mode = kMotorMode;
        output.channel = kMotorChannels[i];
        output.timer_sel = kMotorTimer;
        if (ledc_channel_config(&output) != ESP_OK) {
            for (size_t j = 0; j <= i; ++j) {
                ledc_channel_config_t cleanup{};
                cleanup.speed_mode = kMotorMode;
                cleanup.channel = kMotorChannels[j];
                cleanup.deconfigure = true;
                ledc_channel_config(&cleanup);
            }
            restore_gpio_outputs();
            return false;
        }
    }
    pwm_ready_ = true;
    return true;
}

void RobotDrive::SetOutputsLocked(int left, int right, int power_override,
                                  int right_power_override) {
    if (inhibited_.load())
        left = right = 0;
    if (left_inverted_)
        left = -left;
    if (right_inverted_)
        right = -right;
    if (swap_channels_)
        std::swap(left, right);
    if (pwm_ready_) {
        const int configured_left_power = swap_channels_ ? right_power_ : left_power_;
        const int configured_right_power = swap_channels_ ? left_power_ : right_power_;
        const uint32_t requested_left_scale = power_override >= 0 ? power_override : 100;
        const uint32_t requested_right_scale =
            right_power_override >= 0 ? right_power_override : requested_left_scale;
        const uint32_t left_scale = swap_channels_ ? requested_right_scale : requested_left_scale;
        const uint32_t right_scale = swap_channels_ ? requested_left_scale : requested_right_scale;
        const uint32_t left_power = left_scale * configured_left_power / 100;
        const uint32_t right_power = right_scale * configured_right_power / 100;
        // ESP32-S3 cannot safely use the 2^resolution duty value at 100%.
        const uint32_t left_duty = left_power * kMotorMaxDuty / 100;
        const uint32_t right_duty = right_power * kMotorMaxDuty / 100;
        const uint32_t duty[] = {left > 0 ? left_duty : 0, left < 0 ? left_duty : 0,
                                 right > 0 ? right_duty : 0, right < 0 ? right_duty : 0};
        // The drive mutex serializes these channels. Clearing inactive outputs
        // first also avoids enabling both inputs during a direction change.
        for (size_t i = 0; i < std::size(duty); ++i)
            if (duty[i] == 0)
                ledc_stop(kMotorMode, kMotorChannels[i], 0);
        for (size_t i = 0; i < std::size(duty); ++i) {
            if (duty[i] != 0) {
                ledc_set_duty(kMotorMode, kMotorChannels[i], duty[i]);
                ledc_update_duty(kMotorMode, kMotorChannels[i]);
            }
        }
        return;
    }
    gpio_set_level(left_a_, left > 0);
    gpio_set_level(left_b_, left < 0);
    gpio_set_level(right_a_, right > 0);
    gpio_set_level(right_b_, right < 0);
}

bool RobotDrive::Move(Direction direction, int steps, int delay_ms) {
    int left = 0;
    int right = 0;
    switch (direction) {
        case Direction::Forward:
            left = 1;
            right = 1;
            break;
        case Direction::Backward:
            left = -1;
            right = -1;
            break;
        case Direction::Left:
            left = -1;
            right = 1;
            break;
        case Direction::Right:
            left = 1;
            right = -1;
            break;
    }
    return MoveWheels(left, right, steps, delay_ms);
}

bool RobotDrive::MoveSlow(Direction direction, int duration_ms, int power_percent) {
    if (duration_ms < 60 || duration_ms > 500 || power_percent < 15 || power_percent > 50)
        return false;
    int left = 0;
    int right = 0;
    switch (direction) {
        case Direction::Forward:
            left = right = 1;
            break;
        case Direction::Backward:
            left = right = -1;
            break;
        case Direction::Left:
            left = -1;
            right = 1;
            break;
        case Direction::Right:
            left = 1;
            right = -1;
            break;
    }
    return MoveWheels(left, right, duration_ms, 1, power_percent);
}

bool RobotDrive::DriveJoystick(int x, int y, int& turn) {
    // The current H-bridge interface uses fixed power. With a diagonal input
    // the inner wheel stops while the outer wheel keeps moving.
    int left = 0;
    int right = 0;
    MapJoystickAxesToWheels(x, y, left, right, turn);
    if (left == 0 && right == 0) {
        Stop();
        return true;
    }
    return MoveWheels(left, right, kJoystickLeaseMs, 1);
}

RobotDrive::SafetyBlockReason RobotDrive::GetJoystickSafetyBlockReason(int x, int y) const {
    int left = 0;
    int right = 0;
    int turn = 0;
    MapJoystickAxesToWheels(x, y, left, right, turn);
    return GetMotionSafetyBlockReason(left, right);
}

RobotDrive::SafetyBlockReason RobotDrive::GetMotionSafetyBlockReason(int left, int right) const {
    if (MotionAllowed(left, right))
        return SafetyBlockReason::None;
    if (safety_calibrating_.load() || !safety_sensor_ready_.load() || !HasFreshReading() ||
        (safety_desk_mode_.load() && !safety_calibrated_.load()))
        return SafetyBlockReason::SensorUnavailable;
    return SafetyBlockReason::Hazard;
}

bool RobotDrive::MoveWheels(int left, int right, int steps, int delay_ms, int power_override,
                            int right_power_override) {
    if (inhibited_.load())
        return false;
    auto block_reason = GetMotionSafetyBlockReason(left, right);
    if (block_reason != SafetyBlockReason::None) {
        ReportSafetyBlock(block_reason, safety_range_mm_.load(), safety_table_edge_.load());
        return false;
    }
    if (steps <= 0 || steps > kMaxSteps || delay_ms < 0 || delay_ms > kMaxDelayMs ||
        mutex_ == nullptr || stop_timer_ == nullptr) {
        return false;
    }
    xSemaphoreTake(mutex_, portMAX_DELAY);
    const bool blocked_by_safety = !inhibited_.load() && !MotionAllowed(left, right);
    if (inhibited_.load() || blocked_by_safety) {
        xSemaphoreGive(mutex_);
        if (blocked_by_safety) {
            block_reason = GetMotionSafetyBlockReason(left, right);
            ReportSafetyBlock(block_reason, safety_range_mm_.load(), safety_table_edge_.load());
        }
        return false;
    }
    if ((power_override >= 0 && (power_override < 15 || power_override > 100)) ||
        (right_power_override >= 0 && (right_power_override < 15 || right_power_override > 100))) {
        xSemaphoreGive(mutex_);
        return false;
    }
    if (power_override >= 0 && !pwm_ready_ && !InitPwmLocked()) {
        xSemaphoreGive(mutex_);
        ESP_LOGE(kTag, "Cannot initialize PWM for low-speed exploration");
        return false;
    }
    int effective_delay = delay_ms == 0 ? delay_ms_ : delay_ms;
    int64_t duration_ms = static_cast<int64_t>(steps) * effective_delay;
    if (duration_ms > kMaxRunTimeMs) {
        xSemaphoreGive(mutex_);
        return false;
    }
    const bool from_routine = routine_task_ == xTaskGetCurrentTaskHandle();
    if (from_routine && routine_cancel_.load()) {
        xSemaphoreGive(mutex_);
        return false;
    }
    if (!from_routine) {
        CancelEmotionLocked();
        emotion_suppressed_ = true;
        routine_cancel_.store(true);
        routine_handoff_pending_ = false;
    }
    esp_timer_stop(stop_timer_);  // A new command replaces the previous timeout.
    // The old stepper API used steps * delay_ms; retain that duration contract.
    int64_t duration_us = duration_ms * 1000;
    deadline_us_ = esp_timer_get_time() + duration_us;
    esp_err_t result = esp_timer_start_once(stop_timer_, NextStopCheckUs(duration_us));
    if (result == ESP_OK) {
        SetOutputsLocked(left, right, power_override, right_power_override);
        active_left_ = left;
        active_right_ = right;
        running_ = true;
    } else {
        SetOutputsLocked(0, 0);
        active_left_ = active_right_ = 0;
        running_ = false;
        ESP_LOGE(kTag, "Cannot start motor timeout: %s", esp_err_to_name(result));
    }
    xSemaphoreGive(mutex_);
    return result == ESP_OK;
}

bool RobotDrive::Step(int steps, int delay_ms) {
    if (steps == 0) {
        Stop();
        return true;
    }
    if (steps < -kMaxSteps || steps > kMaxSteps)
        return false;
    return Move(steps > 0 ? Direction::Forward : Direction::Backward, std::abs(steps), delay_ms);
}

bool RobotDrive::StartRoutine(Routine routine) {
    if (inhibited_.load())
        return false;
    if (routine == Routine::Explore && !CanStartExploration())
        return false;
    if (mutex_ == nullptr || stop_timer_ == nullptr) {
        return false;
    }
    xSemaphoreTake(mutex_, portMAX_DELAY);
    if (routine_running_.load()) {
        pending_routine_ = routine;
        routine_handoff_pending_ = true;
        routine_cancel_.store(true);
        CancelEmotionLocked();
        emotion_suppressed_ = true;
        if (stop_timer_ != nullptr)
            esp_timer_stop(stop_timer_);
        SetOutputsLocked(0, 0);
        active_left_ = active_right_ = 0;
        running_ = false;
        deadline_us_ = 0;
        xSemaphoreGive(mutex_);
        ESP_LOGI(kTag, "Queued routine handoff to mode %d", static_cast<int>(routine));
        return true;
    }
    routine_ = routine;
    routine_handoff_pending_ = false;
    routine_light_.store(LightCue::Pause);
    CancelEmotionLocked();
    emotion_suppressed_ = true;
    routine_cancel_.store(false);
    routine_running_.store(true);
    if (xTaskCreate(RoutineTask, "robot_routine", 3072, this, 4, &routine_task_) != pdPASS) {
        routine_running_.store(false);
        routine_task_ = nullptr;
        xSemaphoreGive(mutex_);
        return false;
    }
    xSemaphoreGive(mutex_);
    return true;
}

void RobotDrive::RoutineTask(void* context) {
    auto* drive = static_cast<RobotDrive*>(context);
    Routine routine = drive->routine_;
    for (;;) {
        drive->RunRoutine(routine);
        drive->StopMotion();

        xSemaphoreTake(drive->mutex_, portMAX_DELAY);
        if (drive->routine_handoff_pending_ && drive->routine_cancel_.load()) {
            routine = drive->pending_routine_;
            drive->routine_ = routine;
            drive->routine_handoff_pending_ = false;
            drive->routine_cancel_.store(false);
            drive->routine_light_.store(LightCue::Pause);
            xSemaphoreGive(drive->mutex_);
            continue;
        }

        // Publish the final face state before marking the worker idle. A caller
        // that replaces this routine first will set cancellation and skip this
        // callback, so an old stop event cannot hide a newly started exploration.
        if (routine == Routine::Explore && !drive->routine_cancel_.load())
            drive->PublishExplorationCue(kynangso::ExplorationCue::Stopped,
                                         drive->safety_range_mm_.load());
        drive->routine_handoff_pending_ = false;
        drive->routine_task_ = nullptr;
        drive->routine_running_.store(false);
        drive->routine_light_.store(LightCue::Off);
        xSemaphoreGive(drive->mutex_);
        break;
    }
    vTaskDelete(nullptr);
}

void RobotDrive::RunRoutine(Routine routine) {
    if (routine == Routine::Explore) {
        RunExploration();
        return;
    }
    struct Segment {
        Direction direction;
        int duration_ms;
        int pause_ms;
    };

    const Segment lively[] = {
        {Direction::Forward, 1200, 180}, {Direction::Backward, 1200, 180},
        {Direction::Left, 550, 180},     {Direction::Right, 550, 180},
        {Direction::Left, 400, 180},     {Direction::Right, 400, 300},
    };
    const Segment dance[] = {
        {Direction::Forward, 650, 80}, {Direction::Backward, 650, 80},  {Direction::Left, 300, 80},
        {Direction::Right, 300, 80},   {Direction::Left, 450, 80},      {Direction::Right, 450, 80},
        {Direction::Forward, 450, 80}, {Direction::Backward, 450, 250},
    };
    const Segment* segments = routine == Routine::Dance ? dance : lively;
    const size_t segment_count = routine == Routine::Dance ? sizeof(dance) / sizeof(dance[0])
                                                           : sizeof(lively) / sizeof(lively[0]);
    const bool repeat_forever = routine == Routine::Lively;
    const int cycles = 2;

    for (int cycle = 0; (repeat_forever || cycle < cycles) && !routine_cancel_.load(); ++cycle) {
        for (size_t index = 0; index < segment_count && !routine_cancel_.load(); ++index) {
            const auto& segment = segments[index];
            if (!Move(segment.direction, segment.duration_ms, 1)) {
                routine_cancel_.store(true);
                break;
            }
            const auto cue = segment.direction == Direction::Left    ? LightCue::Left
                             : segment.direction == Direction::Right ? LightCue::Right
                             : routine == Routine::Dance
                                 ? (index % 2 == 0 ? LightCue::DanceWarm : LightCue::DanceCool)
                             : segment.direction == Direction::Forward ? LightCue::Forward
                                                                       : LightCue::Backward;
            routine_light_.store(cue);
            int elapsed_ms = 0;
            while (elapsed_ms < segment.duration_ms && !routine_cancel_.load()) {
                const int wait_ms = std::min(20, segment.duration_ms - elapsed_ms);
                vTaskDelay(pdMS_TO_TICKS(wait_ms));
                elapsed_ms += wait_ms;
            }
            routine_light_.store(LightCue::Pause);
            StopMotion();
            if (segment.pause_ms > 0 && !routine_cancel_.load()) {
                vTaskDelay(pdMS_TO_TICKS(segment.pause_ms));
            }
        }
    }
}

void RobotDrive::RunExploration() {
    enum class Phase : uint8_t {
        Cruise,
        Sweep,
        Reverse,
        EscapeArc,
        Turn,
        BounceReverse,
        BounceForward,
        Wiggle,
        Pause,
        Surprise,
    };
    auto random_duration = [](int minimum_ms, int range_ms) {
        return minimum_ms + static_cast<int>(esp_random() % range_ms);
    };
    Phase phase = Phase::Cruise;
    int phase_remaining_ms = random_duration(kExploreCruiseMinMs, kExploreCruiseRangeMs);
    int turn_direction = 0;
    int edge_recovery_streak = 0;
    int obstacle_recovery_streak = 0;
    int obstacle_escape_arcs = 0;
    int sensor_unavailable_ms = 0;
    int reverse_elapsed_ms = 0;
    int edge_clearance_elapsed_ms = 0;
    int reverse_initial_duration_ms = 0;
    int reverse_max_ms = 0;
    int edge_retreat_min_duration_ms = 0;
    int edge_clearance_required_ms = 0;
    int safe_cruise_elapsed_ms = 0;
    int safe_obstacle_elapsed_ms = 0;
    int active_turn_duration_ms = kExploreTurnMs;
    bool active_turn_left = true;
    bool backing_away_from_edge = false;
    bool motor_started = false;
    kynangso::ExplorationCue last_cue = kynangso::ExplorationCue::Stopped;
    int last_published_range_mm = -1;
    auto publish_cue = [this, &last_cue, &last_published_range_mm](kynangso::ExplorationCue cue,
                                                                   int range_mm) {
        if (cue != last_cue ||
            (cue == kynangso::ExplorationCue::Curious &&
             (last_published_range_mm < 0 || std::abs(range_mm - last_published_range_mm) >= 75))) {
            last_cue = cue;
            last_published_range_mm = range_mm;
            PublishExplorationCue(cue, range_mm);
        }
    };
    auto begin_obstacle_escape_arc = [&]() {
        if (obstacle_escape_arcs >= kExploreMaxObstacleEscapeArcs)
            return false;
        ++obstacle_escape_arcs;
        active_turn_left = (esp_random() & 1U) == 0;
        phase = Phase::EscapeArc;
        phase_remaining_ms = kExploreObstacleEscapeArcMinMs +
                             static_cast<int>(esp_random() % kExploreObstacleEscapeArcRangeMs);
        ESP_LOGI(kTag, "Obstacle remains after retreat; trying reverse escape arc %d/%d (%s)",
                 obstacle_escape_arcs, kExploreMaxObstacleEscapeArcs,
                 active_turn_left ? "left" : "right");
        return true;
    };
    auto wait_at_desk_edge = [this, &publish_cue]() {
        StopMotion();
        routine_light_.store(LightCue::Pause);
        publish_cue(kynangso::ExplorationCue::Edge, safety_range_mm_.load());
        ESP_LOGI(
            kTag,
            "Exploration paused at desk edge; waiting for manual reorientation or mode change");

        int sensor_unavailable_ms = 0;
        while (!routine_cancel_.load()) {
            const SafetySnapshot safety = GetDistanceSafety();
            if (!safety.enabled || safety.calibrating || !safety.desk_mode || !safety.calibrated) {
                ESP_LOGW(kTag, "Exploration ended because desk safety configuration changed");
                return;
            }
            if (!safety.sensor_ready || !safety.reading_valid) {
                if (sensor_unavailable_ms >= kExploreSensorRecoveryWaitMs) {
                    ESP_LOGW(kTag,
                             "Exploration ended after the desk sensor stopped reporting while "
                             "paused at an edge");
                    return;
                }
                vTaskDelay(pdMS_TO_TICKS(kExploreSensorRecoveryIntervalMs));
                sensor_unavailable_ms += kExploreSensorRecoveryIntervalMs;
                continue;
            }
            sensor_unavailable_ms = 0;
            vTaskDelay(pdMS_TO_TICKS(kExploreControlIntervalMs));
        }
    };
    publish_cue(kynangso::ExplorationCue::Scanning, safety_range_mm_.load());

    // Enabling protection clears the previous sample and wakes the sensor task.
    // Wait asynchronously here so the request handler stays responsive and no
    // motor can move until a fresh safe sample (or a confirmed desk edge) exists.
    bool initial_reading_ready = false;
    for (int elapsed_ms = 0; elapsed_ms < kExploreSensorStartupWaitMs && !routine_cancel_.load();
         elapsed_ms += kExploreSensorPollMs) {
        const SafetySnapshot safety = GetDistanceSafety();
        if (!safety.enabled || safety.calibrating || !safety.sensor_ready ||
            (safety.desk_mode && !safety.calibrated))
            break;
        if (safety.reading_valid) {
            initial_reading_ready = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(kExploreSensorPollMs));
    }
    if (!initial_reading_ready && !routine_cancel_.load()) {
        ESP_LOGW(kTag, "Exploration stopped while waiting for a fresh VL53L0X sample");
        return;
    }

    while (!routine_cancel_.load()) {
        const SafetySnapshot safety = GetDistanceSafety();
        if (!safety.enabled || safety.calibrating || (safety.desk_mode && !safety.calibrated)) {
            ESP_LOGW(kTag, "Exploration stopped because distance safety is not configured");
            break;
        }
        if (!safety.sensor_ready || !safety.reading_valid) {
            StopMotion();
            motor_started = false;
            if (backing_away_from_edge)
                edge_clearance_elapsed_ms = 0;
            publish_cue(kynangso::ExplorationCue::Scanning, safety.range_mm);
            if (sensor_unavailable_ms >= kExploreSensorRecoveryWaitMs) {
                ESP_LOGW(kTag,
                         "Exploration stopped after %d ms without a valid distance sample; motors "
                         "remained stopped",
                         sensor_unavailable_ms);
                break;
            }
            vTaskDelay(pdMS_TO_TICKS(kExploreSensorRecoveryIntervalMs));
            sensor_unavailable_ms += kExploreSensorRecoveryIntervalMs;
            continue;
        }
        sensor_unavailable_ms = 0;

        const bool hazard = safety.table_edge || safety.obstacle;
        if (hazard) {
            safe_cruise_elapsed_ms = 0;
            safe_obstacle_elapsed_ms = 0;
        }

        // Reverse first when an obstacle or edge is detected. For a desk edge, do
        // not turn until a fresh sample confirms the sensor is back over the table;
        // a pivot at the edge can swing the outer wheel off the surface.
        if (hazard && phase != Phase::Reverse && phase != Phase::EscapeArc &&
            phase != Phase::Surprise) {
            motor_started = false;
            if (safety.table_edge) {
                if (++edge_recovery_streak > kExploreMaxEdgeRecoveries) {
                    ESP_LOGW(kTag,
                             "Exploration stopped after %d edge recoveries without a safe cruise",
                             kExploreMaxEdgeRecoveries);
                    break;
                }
                const int escalation = std::min(edge_recovery_streak - 1, 3);
                const int turn_angle = std::min(
                    safety.edge_turn_angle_degrees + escalation * kExploreEdgeTurnEscalationDegrees,
                    kExploreEdgeTurnMaxDegrees);
                active_turn_duration_ms = DurationForPivotDegrees(turn_angle, safety.wheel_track_mm,
                                                                  safety.explore_speed_mm_s);
                publish_cue(kynangso::ExplorationCue::Edge, safety.range_mm);
            } else {
                if (++obstacle_recovery_streak > kExploreMaxObstacleRecoveries) {
                    ESP_LOGW(kTag,
                             "Exploration stopped after %d obstacle recoveries without a safe run "
                             "at %d mm",
                             kExploreMaxObstacleRecoveries, safety.range_mm);
                    break;
                }
                edge_recovery_streak = 0;
                obstacle_escape_arcs = 0;
                const int turn_angle = std::min(
                    safety.edge_turn_angle_degrees + std::min(obstacle_recovery_streak - 1, 3) *
                                                         kExploreEdgeTurnEscalationDegrees,
                    kExploreEdgeTurnMaxDegrees);
                active_turn_duration_ms = DurationForPivotDegrees(turn_angle, safety.wheel_track_mm,
                                                                  safety.explore_speed_mm_s);
                publish_cue(kynangso::ExplorationCue::Surprised, safety.range_mm);
            }
            backing_away_from_edge = safety.table_edge;
            reverse_elapsed_ms = 0;
            edge_clearance_elapsed_ms = 0;
            if (backing_away_from_edge) {
                edge_retreat_min_duration_ms =
                    DurationForDistanceMm(safety.edge_retreat_min_mm, safety.explore_speed_mm_s);
                reverse_max_ms =
                    DurationForDistanceMm(safety.edge_retreat_max_mm, safety.explore_speed_mm_s);
                edge_clearance_required_ms = safety.edge_clearance_ms;
                reverse_initial_duration_ms = edge_retreat_min_duration_ms;
                phase = Phase::Reverse;
                phase_remaining_ms = edge_retreat_min_duration_ms;
            } else {
                reverse_initial_duration_ms =
                    DurationForDistanceMm(kExploreObstacleRetreatMinMm, safety.explore_speed_mm_s);
                reverse_max_ms =
                    DurationForDistanceMm(kExploreObstacleRetreatMaxMm, safety.explore_speed_mm_s);
                phase = Phase::Surprise;
                phase_remaining_ms = kExploreSurprisePauseMs;
            }
            if (backing_away_from_edge) {
                active_turn_left = turn_direction == 0;
                turn_direction ^= 1;
            } else {
                active_turn_left = (esp_random() & 1U) == 0;
            }
        } else if (phase == Phase::Surprise && phase_remaining_ms <= 0) {
            phase = Phase::Reverse;
            phase_remaining_ms = reverse_initial_duration_ms;
            motor_started = false;
        } else if (phase == Phase::Reverse && phase_remaining_ms <= 0) {
            if (hazard) {
                if (reverse_elapsed_ms >= reverse_max_ms) {
                    if (backing_away_from_edge) {
                        ESP_LOGW(kTag,
                                 "Exploration path stayed unsafe after %d ms of reverse; pausing "
                                 "in place",
                                 reverse_elapsed_ms);
                        wait_at_desk_edge();
                        break;
                    }
                    if (!begin_obstacle_escape_arc()) {
                        ESP_LOGW(kTag,
                                 "Exploration stopped after %d reverse escape arcs without "
                                 "clearing the obstacle",
                                 kExploreMaxObstacleEscapeArcs);
                        break;
                    }
                    continue;
                }
                phase_remaining_ms =
                    std::min(kExploreBackoffExtensionMs, reverse_max_ms - reverse_elapsed_ms);
            } else {
                if (backing_away_from_edge &&
                    edge_clearance_elapsed_ms < edge_clearance_required_ms) {
                    if (reverse_elapsed_ms >= reverse_max_ms) {
                        ESP_LOGW(kTag,
                                 "Exploration could not confirm a stable tabletop after retreat; "
                                 "pausing for manual reorientation");
                        wait_at_desk_edge();
                        break;
                    }
                    phase_remaining_ms =
                        std::min(kExploreBackoffExtensionMs,
                                 std::min(edge_clearance_required_ms - edge_clearance_elapsed_ms,
                                          reverse_max_ms - reverse_elapsed_ms));
                } else {
                    if (backing_away_from_edge) {
                        ESP_LOGI(kTag,
                                 "Exploration cleared the desk edge and finished its retreat; "
                                 "turning to continue");
                    } else if (safety.desk_mode) {
                        wait_at_desk_edge();
                        break;
                    }
                    phase = Phase::Turn;
                    phase_remaining_ms = active_turn_duration_ms;
                }
            }
        } else if (phase == Phase::EscapeArc && (!hazard || phase_remaining_ms <= 0)) {
            if (!hazard) {
                phase = Phase::Turn;
                phase_remaining_ms = active_turn_duration_ms;
            } else if (!begin_obstacle_escape_arc()) {
                ESP_LOGW(kTag,
                         "Exploration stopped after %d reverse escape arcs without clearing "
                         "the obstacle",
                         kExploreMaxObstacleEscapeArcs);
                break;
            }
        } else if (phase == Phase::Turn && phase_remaining_ms <= 0) {
            phase = Phase::Cruise;
            phase_remaining_ms = random_duration(kExploreCruiseMinMs, kExploreCruiseRangeMs);
        } else if (!hazard && phase == Phase::Cruise && phase_remaining_ms <= 0) {
            if (safety.desk_mode) {
                // Keep desk-mode motion straight because one downward sensor cannot
                // certify the side or rear path during a turn or reverse.
                phase = Phase::Pause;
                phase_remaining_ms = random_duration(kExplorePauseMinMs, kExplorePauseRangeMs);
            } else {
                const uint32_t choice = esp_random() % 100;
                if (choice < 45) {
                    phase = Phase::Sweep;
                    phase_remaining_ms = random_duration(kExploreSweepMinMs, kExploreSweepRangeMs);
                    active_turn_left = (esp_random() & 1U) == 0;
                } else if (choice < 70) {
                    phase = Phase::BounceReverse;
                    phase_remaining_ms =
                        random_duration(kExploreBounceReverseMinMs, kExploreBounceReverseRangeMs);
                } else if (choice < 85) {
                    phase = Phase::Wiggle;
                    phase_remaining_ms =
                        random_duration(kExploreWiggleMinMs, kExploreWiggleRangeMs);
                    active_turn_left = (esp_random() & 1U) == 0;
                } else {
                    phase = Phase::Pause;
                    phase_remaining_ms = random_duration(kExplorePauseMinMs, kExplorePauseRangeMs);
                }
            }
        } else if (!hazard && phase == Phase::Sweep && phase_remaining_ms <= 0) {
            phase = Phase::Cruise;
            phase_remaining_ms = random_duration(kExploreCruiseMinMs, kExploreCruiseRangeMs);
        } else if (!hazard && phase == Phase::BounceReverse && phase_remaining_ms <= 0) {
            phase = Phase::BounceForward;
            phase_remaining_ms =
                random_duration(kExploreBounceForwardMinMs, kExploreBounceForwardRangeMs);
        } else if (!hazard && (phase == Phase::BounceForward || phase == Phase::Wiggle) &&
                   phase_remaining_ms <= 0) {
            phase = Phase::Pause;
            phase_remaining_ms = random_duration(kExplorePauseMinMs, kExplorePauseRangeMs);
        } else if (!hazard && phase == Phase::Pause && phase_remaining_ms <= 0) {
            phase = Phase::Cruise;
            phase_remaining_ms = random_duration(kExploreCruiseMinMs, kExploreCruiseRangeMs);
        }

        int left = 1;
        int right = 1;
        int left_power = kExploreMotorPowerPercent;
        int right_power = left_power;
        kynangso::ExplorationCue cue = kynangso::ExplorationCue::Scanning;
        LightCue light = LightCue::Forward;
        if (phase == Phase::Surprise) {
            left = right = 0;
            cue = kynangso::ExplorationCue::Surprised;
            light = LightCue::Pause;
        } else if (phase == Phase::Pause) {
            left = right = 0;
            cue = safety.desk_mode ? kynangso::ExplorationCue::Curious
                                   : kynangso::ExplorationCue::Playful;
            light = LightCue::Pause;
        } else if (phase == Phase::Reverse || phase == Phase::BounceReverse) {
            left = right = -1;
            cue = phase == Phase::Reverse ? kynangso::ExplorationCue::Reversing
                                          : kynangso::ExplorationCue::Playful;
            light = LightCue::Backward;
        } else if (phase == Phase::BounceForward) {
            cue = kynangso::ExplorationCue::Playful;
        } else if (phase == Phase::EscapeArc) {
            left = active_turn_left ? -1 : 0;
            right = active_turn_left ? 0 : -1;
            cue = active_turn_left ? kynangso::ExplorationCue::TurningLeft
                                   : kynangso::ExplorationCue::TurningRight;
            light = active_turn_left ? LightCue::Left : LightCue::Right;
        } else if (phase == Phase::Wiggle) {
            left = active_turn_left ? -1 : 1;
            right = active_turn_left ? 1 : -1;
            left_power = right_power = kExploreTurnPowerPercent;
            cue = kynangso::ExplorationCue::Playful;
            light = active_turn_left ? LightCue::Left : LightCue::Right;
        } else if (phase == Phase::Turn) {
            // Counter-rotate only after a fresh sample clears the active hazard.
            // This is tighter and more decisive than a broad reverse arc.
            left = active_turn_left ? -1 : 1;
            right = active_turn_left ? 1 : -1;
            left_power = right_power = kExploreTurnPowerPercent;
            cue = active_turn_left ? kynangso::ExplorationCue::TurningLeft
                                   : kynangso::ExplorationCue::TurningRight;
            light = active_turn_left ? LightCue::Left : LightCue::Right;
        } else if (phase == Phase::Sweep) {
            left_power =
                active_turn_left ? kExploreInnerWheelPowerPercent : kExploreMotorPowerPercent;
            right_power =
                active_turn_left ? kExploreMotorPowerPercent : kExploreInnerWheelPowerPercent;
            cue = active_turn_left ? kynangso::ExplorationCue::TurningLeft
                                   : kynangso::ExplorationCue::TurningRight;
            light = active_turn_left ? LightCue::Left : LightCue::Right;
        } else {
            cue = !safety.desk_mode && safety.range_mm <= 500 ? kynangso::ExplorationCue::Curious
                                                              : kynangso::ExplorationCue::Scanning;
        }

        routine_light_.store(light);
        publish_cue(cue, safety.range_mm);
        const int start_power = kExploreKickPowerPercent;
        const bool stationary = left == 0 && right == 0;
        const int command_left_power = stationary ? -1 : (motor_started ? left_power : start_power);
        const int command_right_power =
            stationary ? -1 : (motor_started ? right_power : start_power);
        if (!MoveWheels(left, right, kExploreMotorLeaseMs, 1, command_left_power,
                        command_right_power)) {
            if (routine_cancel_.load())
                break;
            const SafetySnapshot latest = GetDistanceSafety();
            const bool safety_blocked =
                latest.enabled &&
                (latest.calibrating || !latest.sensor_ready || !latest.reading_valid ||
                 latest.obstacle || (latest.desk_mode && latest.table_edge));
            if (safety_blocked && (!latest.sensor_ready || !latest.reading_valid)) {
                StopMotion();
                motor_started = false;
                phase = Phase::Cruise;
                phase_remaining_ms = random_duration(kExploreCruiseMinMs, kExploreCruiseRangeMs);
                vTaskDelay(pdMS_TO_TICKS(kExploreSensorRecoveryIntervalMs));
                continue;
            }
            if (safety_blocked && phase != Phase::Reverse && phase != Phase::EscapeArc) {
                motor_started = false;
                phase = Phase::Cruise;
                phase_remaining_ms = 0;
                publish_cue(latest.table_edge ? kynangso::ExplorationCue::Edge
                                              : kynangso::ExplorationCue::Obstacle,
                            latest.range_mm);
                vTaskDelay(pdMS_TO_TICKS(kExploreControlIntervalMs));
                continue;
            }
            ESP_LOGE(kTag, "Exploration motor pulse was rejected; stopping routine");
            break;
        }
        motor_started = !stationary;
        const int tick_ms = std::min(kExploreControlIntervalMs, phase_remaining_ms);
        vTaskDelay(pdMS_TO_TICKS(tick_ms));
        phase_remaining_ms -= tick_ms;
        if (phase == Phase::Wiggle && phase_remaining_ms > 0)
            active_turn_left = !active_turn_left;
        if (phase == Phase::Reverse) {
            const int previous_reverse_elapsed_ms = reverse_elapsed_ms;
            reverse_elapsed_ms += tick_ms;
            if (backing_away_from_edge) {
                if (hazard) {
                    edge_clearance_elapsed_ms = 0;
                } else if (reverse_elapsed_ms > edge_retreat_min_duration_ms) {
                    const int clearance_tick_ms =
                        reverse_elapsed_ms -
                        std::max(previous_reverse_elapsed_ms, edge_retreat_min_duration_ms);
                    edge_clearance_elapsed_ms += clearance_tick_ms;
                }
            }
        }
        if (safety.desk_mode) {
            if ((phase == Phase::Cruise || phase == Phase::Pause) && !hazard) {
                safe_cruise_elapsed_ms += tick_ms;
                if (safe_cruise_elapsed_ms >= kExploreEdgeProgressResetMs) {
                    edge_recovery_streak = 0;
                    safe_cruise_elapsed_ms = 0;
                }
            } else {
                safe_cruise_elapsed_ms = 0;
            }
        } else if (!hazard && phase != Phase::Reverse && phase != Phase::EscapeArc &&
                   phase != Phase::Surprise) {
            safe_obstacle_elapsed_ms += tick_ms;
            if (safe_obstacle_elapsed_ms >= kExploreEdgeProgressResetMs) {
                obstacle_recovery_streak = 0;
                safe_obstacle_elapsed_ms = 0;
            }
        } else {
            safe_obstacle_elapsed_ms = 0;
        }
    }
}

void RobotDrive::SetExplorationObserver(ExplorationObserver observer) {
    std::lock_guard<std::mutex> lock(exploration_observer_mutex_);
    exploration_observer_ = std::move(observer);
}

void RobotDrive::SetSafetyObserver(SafetyObserver observer) {
    SafetyObserver callback;
    bool alert_active = false;
    SafetyBlockReason reason = SafetyBlockReason::None;
    bool table_edge = false;
    {
        std::lock_guard<std::mutex> lock(exploration_observer_mutex_);
        safety_observer_ = std::move(observer);
        callback = safety_observer_;
        alert_active = safety_alert_active_.load();
        reason = safety_alert_reason_.load();
        table_edge = safety_alert_table_edge_.load();
    }
    if (callback && alert_active)
        callback(true, reason, safety_range_mm_.load(), table_edge);
}

void RobotDrive::ReportSafetyBlock(SafetyBlockReason reason, int range_mm, bool table_edge) {
    if (reason == SafetyBlockReason::None)
        return;
    SafetyObserver observer;
    {
        std::lock_guard<std::mutex> lock(exploration_observer_mutex_);
        const bool was_active = safety_alert_active_.load();
        const SafetyBlockReason previous_reason = safety_alert_reason_.load();
        const bool previous_edge = safety_alert_table_edge_.load();
        if (was_active && previous_reason == reason && previous_edge == table_edge)
            return;
        safety_alert_reason_.store(reason);
        safety_alert_table_edge_.store(table_edge);
        safety_alert_active_.store(true);
        observer = safety_observer_;
    }
    if (observer)
        observer(true, reason, range_mm, table_edge);
}

void RobotDrive::ClearSafetyBlock() {
    SafetyObserver observer;
    SafetyBlockReason reason = SafetyBlockReason::None;
    bool table_edge = false;
    {
        std::lock_guard<std::mutex> lock(exploration_observer_mutex_);
        if (!safety_alert_active_.load())
            return;
        reason = safety_alert_reason_.load();
        table_edge = safety_alert_table_edge_.load();
        safety_alert_active_.store(false);
        safety_alert_reason_.store(SafetyBlockReason::None);
        safety_alert_table_edge_.store(false);
        observer = safety_observer_;
    }
    if (observer)
        observer(false, reason, safety_range_mm_.load(), table_edge);
}

void RobotDrive::PublishExplorationCue(kynangso::ExplorationCue cue, int range_mm) {
    ExplorationObserver observer;
    {
        std::lock_guard<std::mutex> lock(exploration_observer_mutex_);
        observer = exploration_observer_;
    }
    if (observer)
        observer(cue, range_mm);
}

void RobotDrive::Stop() {
    routine_cancel_.store(true);
    StopMotion();
    ClearSafetyBlock();
}

void RobotDrive::CancelRoutineForManualControl() {
    if (mutex_ == nullptr)
        return;
    xSemaphoreTake(mutex_, portMAX_DELAY);
    if (!routine_running_.load() || routine_cancel_.load()) {
        xSemaphoreGive(mutex_);
        return;
    }
    routine_cancel_.store(true);
    routine_handoff_pending_ = false;
    if (stop_timer_ != nullptr)
        esp_timer_stop(stop_timer_);
    SetOutputsLocked(0, 0);
    active_left_ = active_right_ = 0;
    running_ = false;
    deadline_us_ = 0;
    xSemaphoreGive(mutex_);
}

void RobotDrive::StopMotion() {
    if (mutex_ == nullptr)
        return;
    xSemaphoreTake(mutex_, portMAX_DELAY);
    // Serialize external cancellation with StartRoutine() under the same mutex.
    const bool from_routine = routine_task_ == xTaskGetCurrentTaskHandle();
    if (!from_routine) {
        routine_cancel_.store(true);
        routine_handoff_pending_ = false;
    } else if (routine_cancel_.load()) {
        // A cancelled routine cannot stop the manual command that superseded it.
        xSemaphoreGive(mutex_);
        return;
    }
    if (!from_routine) {
        CancelEmotionLocked();
        emotion_suppressed_ = true;
    }
    if (stop_timer_ != nullptr)
        esp_timer_stop(stop_timer_);
    SetOutputsLocked(0, 0);
    active_left_ = active_right_ = 0;
    running_ = false;
    deadline_us_ = 0;
    xSemaphoreGive(mutex_);
}

bool RobotDrive::HasFreshReading() const {
    if (!safety_reading_valid_.load())
        return false;
    const uint32_t sample_ms = safety_sample_ms_.load();
    return !safety_enabled_.load() ||
           static_cast<uint32_t>(esp_timer_get_time() / 1000) - sample_ms < kSafetyFreshnessMs;
}

// Check the sample deadline even when a blocking driver call stalls the sensor task.
int64_t RobotDrive::NextStopCheckUs(int64_t remaining_us) const {
    if (!safety_enabled_.load())
        return remaining_us;
    const uint32_t sample_ms = safety_sample_ms_.load();
    const uint32_t age = static_cast<uint32_t>(esp_timer_get_time() / 1000) - sample_ms;
    if (age >= kSafetyFreshnessMs)
        return std::min<int64_t>(remaining_us, 50000);
    return std::min<int64_t>(remaining_us, (kSafetyFreshnessMs - age) * 1000);
}

void RobotDrive::StopTimer(void* context) {
    auto* drive = static_cast<RobotDrive*>(context);
    xSemaphoreTake(drive->mutex_, portMAX_DELAY);
    // ESP-IDF reports the executing callback itself as active. A newer move
    // may already have armed this timer, so reschedule from the current
    // deadline while holding the motor lock.
    if (drive->running_) {
        esp_timer_stop(drive->stop_timer_);
        const int64_t remaining = drive->deadline_us_ - esp_timer_get_time();
        if (remaining <= 0 || !drive->MotionAllowed(drive->active_left_, drive->active_right_) ||
            esp_timer_start_once(drive->stop_timer_, drive->NextStopCheckUs(remaining)) != ESP_OK) {
            drive->SetOutputsLocked(0, 0);
            drive->active_left_ = drive->active_right_ = 0;
            drive->running_ = false;
            drive->deadline_us_ = 0;
        }
    }
    xSemaphoreGive(drive->mutex_);
}

bool RobotDrive::MotionAllowed(int left, int right) const {
    if (left == 0 && right == 0)
        return true;
    if (safety_calibrating_.load())
        return false;
    if (!safety_enabled_.load())
        return true;
    const bool desk_mode = safety_desk_mode_.load();
    const bool sensor_unavailable = !safety_sensor_ready_.load() || !HasFreshReading();
    // A downward sensor cannot certify a reverse or turning path while its
    // measurement is missing. In desk mode, fail closed for every direction.
    if (desk_mode && (sensor_unavailable || !safety_calibrated_.load()))
        return false;

    // At a confirmed desk edge, allow only both wheels reversing straight.
    // A one-wheel reverse or counter-rotation can swing the outer wheel off the
    // tabletop while the sensor remains pointed at the safe area.
    if (desk_mode && safety_table_edge_.load())
        return left < 0 && right < 0;

    // When the sensor is unavailable or reports a hazard, allow reverse-only
    // movement as an escape path in forward-facing obstacle mode.
    if (left <= 0 && right <= 0)
        return true;
    if (sensor_unavailable || safety_obstacle_.load())
        return false;
    return true;
}

void RobotDrive::SetDistanceSafety(const SafetySnapshot& status) {
    if (mutex_ != nullptr)
        xSemaphoreTake(mutex_, portMAX_DELAY);
    safety_enabled_.store(status.enabled);
    safety_sample_ms_.store(status.sample_ms);
    safety_sensor_ready_.store(status.sensor_ready);
    safety_reading_valid_.store(status.reading_valid);
    safety_obstacle_.store(status.obstacle);
    safety_table_edge_.store(status.table_edge);
    safety_desk_mode_.store(status.desk_mode);
    safety_calibrated_.store(status.calibrated);
    safety_calibrating_.store(status.calibrating);
    safety_range_mm_.store(status.range_mm);
    safety_explore_speed_mm_s_.store(status.explore_speed_mm_s);
    safety_edge_retreat_min_mm_.store(status.edge_retreat_min_mm);
    safety_edge_retreat_max_mm_.store(status.edge_retreat_max_mm);
    safety_edge_clearance_ms_.store(status.edge_clearance_ms);
    safety_wheel_track_mm_.store(status.wheel_track_mm);
    safety_edge_turn_angle_degrees_.store(status.edge_turn_angle_degrees);

    bool stopped_by_safety = false;
    if (mutex_ != nullptr) {
        if ((running_ || emotion_active_) && !MotionAllowed(active_left_, active_right_)) {
            stopped_by_safety = true;
            if (stop_timer_ != nullptr)
                esp_timer_stop(stop_timer_);
            if (emotion_active_)
                CancelEmotionLocked();
            else {
                SetOutputsLocked(0, 0);
                active_left_ = active_right_ = 0;
                running_ = false;
                deadline_us_ = 0;
            }
        }
        xSemaphoreGive(mutex_);
    }

    if (stopped_by_safety) {
        const auto reason = status.calibrating || !status.sensor_ready || !status.reading_valid ||
                                    (status.desk_mode && !status.calibrated)
                                ? SafetyBlockReason::SensorUnavailable
                                : SafetyBlockReason::Hazard;
        ReportSafetyBlock(reason, status.range_mm, status.table_edge);
    }

    const bool safe =
        !status.enabled ||
        (status.sensor_ready && status.reading_valid && !status.calibrating &&
         (!status.desk_mode || (status.calibrated && !status.table_edge)) && !status.obstacle);
    if (safe)
        ClearSafetyBlock();
}

RobotDrive::SafetySnapshot RobotDrive::GetDistanceSafety() const {
    SafetySnapshot status;
    status.enabled = safety_enabled_.load();
    status.sensor_ready = safety_sensor_ready_.load();
    status.reading_valid = HasFreshReading();
    status.obstacle = safety_obstacle_.load();
    status.table_edge = safety_table_edge_.load();
    status.desk_mode = safety_desk_mode_.load();
    status.calibrated = safety_calibrated_.load();
    status.calibrating = safety_calibrating_.load();
    status.range_mm = safety_range_mm_.load();
    status.explore_speed_mm_s = safety_explore_speed_mm_s_.load();
    status.edge_retreat_min_mm = safety_edge_retreat_min_mm_.load();
    status.edge_retreat_max_mm = safety_edge_retreat_max_mm_.load();
    status.edge_clearance_ms = safety_edge_clearance_ms_.load();
    status.wheel_track_mm = safety_wheel_track_mm_.load();
    status.edge_turn_angle_degrees = safety_edge_turn_angle_degrees_.load();
    return status;
}

bool RobotDrive::CanStartExploration() const {
    const auto status = GetDistanceSafety();
    return status.enabled && status.sensor_ready && (!status.desk_mode || status.calibrated) &&
           !status.calibrating;
}

void RobotDrive::SetSpeed(int delay_ms) {
    if (delay_ms < kMinDelayMs || delay_ms > kMaxDelayMs || mutex_ == nullptr)
        return;
    xSemaphoreTake(mutex_, portMAX_DELAY);
    delay_ms_ = delay_ms;
    xSemaphoreGive(mutex_);
}

bool RobotDrive::SetCalibration(bool left_inverted, bool right_inverted, int left_power,
                                int right_power, bool swap_channels) {
    if (!mutex_ || left_power < 0 || left_power > 100 || right_power < 0 || right_power > 100)
        return false;
    xSemaphoreTake(mutex_, portMAX_DELAY);
    CancelEmotionLocked();
    routine_cancel_.store(true);
    routine_handoff_pending_ = false;
    // Stop before changing polarity to avoid reversing under power.
    if (stop_timer_ != nullptr)
        esp_timer_stop(stop_timer_);
    SetOutputsLocked(0, 0);
    running_ = false;
    deadline_us_ = 0;
    if (!pwm_ready_ && (left_power != 100 || right_power != 100) && !InitPwmLocked()) {
        xSemaphoreGive(mutex_);
        ESP_LOGE(kTag, "Cannot initialize motor PWM");
        return false;
    }
    left_power_ = left_power;
    right_power_ = right_power;
    swap_channels_ = swap_channels;
    left_inverted_ = left_inverted;
    right_inverted_ = right_inverted;
    xSemaphoreGive(mutex_);
    return true;
}

void RobotDrive::CancelEmotionLocked() {
    if (emotion_timer_ != nullptr)
        esp_timer_stop(emotion_timer_);
    if (emotion_active_)
        SetOutputsLocked(0, 0);
    active_left_ = active_right_ = 0;
    emotion_active_ = false;
}

void RobotDrive::ConfigureEmotionMotion(bool enabled, int intensity) {
    if (mutex_ == nullptr)
        return;
    xSemaphoreTake(mutex_, portMAX_DELAY);
    CancelEmotionLocked();
    emotion_enabled_ = enabled;
    emotion_intensity_ = std::clamp(intensity, 20, 100);
    xSemaphoreGive(mutex_);
}

void RobotDrive::SetSpeaking(bool speaking) {
    if (mutex_ == nullptr)
        return;
    xSemaphoreTake(mutex_, portMAX_DELAY);
    const bool started = speaking && !speaking_;
    if (started) {
        emotion_preset_ = -1;
        emotion_suppressed_ = false;
    }
    speaking_ = speaking;
    if (!speaking && !emotion_preview_)
        CancelEmotionLocked();
    xSemaphoreGive(mutex_);
    if (started)
        PlayEmotion(0);
}

bool RobotDrive::PlayEmotion(int preset, bool preview) {
    if (inhibited_.load())
        return false;
    if (preset < 0 || preset > 7 || mutex_ == nullptr || emotion_timer_ == nullptr)
        return false;
    // The display/audio path must never wait for a motor command.
    if (xSemaphoreTake(mutex_, 0) != pdTRUE)
        return false;
    if (running_ || routine_running_.load() || emotion_active_ ||
        (!preview &&
         (!emotion_enabled_ || !speaking_ || emotion_suppressed_ || preset == emotion_preset_))) {
        xSemaphoreGive(mutex_);
        return false;
    }
    emotion_preset_ = preset;
    emotion_phase_ = 0;
    emotion_preview_ = preview;
    emotion_deadline_ = esp_timer_get_time();
    const bool started = esp_timer_start_periodic(emotion_timer_, 20000) == ESP_OK;
    emotion_active_ = started;
    xSemaphoreGive(mutex_);
    return started;
}

void RobotDrive::EmotionTimer(void* context) {
    auto* drive = static_cast<RobotDrive*>(context);
    if (xSemaphoreTake(drive->mutex_, 0) != pdTRUE)
        return;
    bool blocked_by_safety = false;
    // Four bounded pulses, each followed by a stopped interval. This board has
    // digital H-bridge outputs: intensity changes pulse duration, not PWM speed.
    static constexpr int8_t patterns[8][4][2] = {
        {{-1, 1}, {1, -1}, {-1, 1}, {1, -1}},  // sway
        {{1, -1}, {1, -1}, {1, -1}, {1, -1}},  // spin
        {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}},  // back and sway
        {{-1, -1}, {0, 0}, {1, 1}, {0, 0}},    // startled
        {{-1, -1}, {0, 0}, {-1, 1}, {0, 0}},   // sad
        {{-1, 1}, {0, 0}, {1, -1}, {0, 0}},    // thinking
        {{1, 1}, {0, 0}, {-1, -1}, {0, 0}},    // sleepy
        {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}},  // confident
    };
    const int64_t now = esp_timer_get_time();
    if (drive->emotion_active_ &&
        !drive->MotionAllowed(drive->active_left_, drive->active_right_)) {
        drive->CancelEmotionLocked();
        blocked_by_safety = true;
    } else if (drive->emotion_active_ && now >= drive->emotion_deadline_) {
        if (drive->emotion_phase_ >= 8) {
            drive->CancelEmotionLocked();
        } else {
            const int phase = drive->emotion_phase_++;
            const auto& pulse = patterns[drive->emotion_preset_][phase / 2];
            const bool moving = phase % 2 == 0;
            const int left = moving ? pulse[0] : 0;
            const int right = moving ? pulse[1] : 0;
            if (moving && !drive->MotionAllowed(left, right)) {
                drive->CancelEmotionLocked();
                blocked_by_safety = true;
            } else {
                drive->SetOutputsLocked(left, right);
                drive->active_left_ = left;
                drive->active_right_ = right;
            }
            drive->emotion_deadline_ =
                now + (moving ? 80 + drive->emotion_intensity_ * 2 : 100) * 1000;
        }
    }
    xSemaphoreGive(drive->mutex_);
    if (blocked_by_safety) {
        drive->ReportSafetyBlock(drive->GetMotionSafetyBlockReason(1, 1),
                                 drive->safety_range_mm_.load(), drive->safety_table_edge_.load());
    }
}
