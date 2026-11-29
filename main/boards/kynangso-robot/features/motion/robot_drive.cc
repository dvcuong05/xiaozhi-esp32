#include "features/motion/robot_drive.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>

#include <driver/ledc.h>
#include <esp_log.h>
#include <esp_rom_gpio.h>
#include <soc/gpio_sig_map.h>

namespace {
constexpr char kTag[] = "RobotDrive";
// The TFT backlight owns low-speed timer 0/channel 0.
constexpr ledc_mode_t kMotorMode = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t kMotorTimer = LEDC_TIMER_2;
constexpr ledc_channel_t kMotorChannels[] = {
    LEDC_CHANNEL_4, LEDC_CHANNEL_5, LEDC_CHANNEL_6, LEDC_CHANNEL_7};

}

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
    for (size_t i = 0; i < std::size(pins); ++i) {
        ledc_channel_config_t output{};
        output.gpio_num = pins[i];
        output.speed_mode = kMotorMode;
        output.channel = kMotorChannels[i];
        output.timer_sel = kMotorTimer;
        if (ledc_channel_config(&output) != ESP_OK) {
            for (size_t j = 0; j <= i; ++j) {
                ledc_stop(kMotorMode, kMotorChannels[j], 0);
                gpio_set_level(pins[j], 0);
                esp_rom_gpio_connect_out_signal(pins[j], SIG_GPIO_OUT_IDX, false, false);
            }
            return false;
        }
    }
    pwm_ready_ = true;
    return true;
}

void RobotDrive::SetOutputsLocked(int left, int right) {
    if (inhibited_.load())
        left = right = 0;
    if (left_inverted_)
        left = -left;
    if (right_inverted_)
        right = -right;
    if (swap_channels_)
        std::swap(left, right);
    if (pwm_ready_) {
        const uint32_t left_duty = (swap_channels_ ? right_power_ : left_power_) * 256 / 100;
        const uint32_t right_duty = (swap_channels_ ? left_power_ : right_power_) * 256 / 100;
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

bool RobotDrive::DriveJoystick(int x, int y, int& turn) {
    // The current H-bridge interface uses fixed power. With a diagonal input
    // the inner wheel stops while the outer wheel keeps moving.
    turn = 0;
    if (std::abs(x) <= 15 && std::abs(y) <= 15) {
        Stop();
        return true;
    }
    const int direction = y > 0 ? 1 : -1;
    if (std::abs(y) <= 15) {
        turn = x > 0 ? 1 : -1;
        return MoveWheels(turn, -turn, kJoystickLeaseMs, 1);
    }
    if (std::abs(x) <= 15 || std::abs(x) * 3 < std::abs(y))
        return MoveWheels(direction, direction, kJoystickLeaseMs, 1);
    turn = x > 0 ? 1 : -1;
    return x * y > 0 ? MoveWheels(direction, 0, kJoystickLeaseMs, 1)
                     : MoveWheels(0, direction, kJoystickLeaseMs, 1);
}

bool RobotDrive::MoveWheels(int left, int right, int steps, int delay_ms) {
    if (inhibited_.load())
        return false;
    if (steps <= 0 || steps > kMaxSteps || delay_ms < 0 || delay_ms > kMaxDelayMs ||
        mutex_ == nullptr || stop_timer_ == nullptr) {
        return false;
    }
    xSemaphoreTake(mutex_, portMAX_DELAY);
    if (inhibited_.load()) {
        xSemaphoreGive(mutex_);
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
    }
    esp_timer_stop(stop_timer_);  // A new command replaces the previous timeout.
    // The old stepper API used steps * delay_ms; retain that duration contract.
    int64_t duration_us = duration_ms * 1000;
    esp_err_t result = esp_timer_start_once(stop_timer_, duration_us);
    if (result == ESP_OK) {
        deadline_us_ = esp_timer_get_time() + duration_us;
        SetOutputsLocked(left, right);
        running_ = true;
    } else {
        SetOutputsLocked(0, 0);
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
    if (mutex_ == nullptr || stop_timer_ == nullptr) {
        return false;
    }
    xSemaphoreTake(mutex_, portMAX_DELAY);
    if (routine_running_.load()) {
        xSemaphoreGive(mutex_);
        return false;
    }
    routine_ = routine;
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
    drive->RunRoutine(drive->routine_);
    drive->StopMotion();
    xSemaphoreTake(drive->mutex_, portMAX_DELAY);
    drive->routine_task_ = nullptr;
    drive->routine_running_.store(false);
    xSemaphoreGive(drive->mutex_);
    vTaskDelete(nullptr);
}

void RobotDrive::RunRoutine(Routine routine) {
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
            const auto cue = segment.direction == Direction::Left ? LightCue::Left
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

void RobotDrive::Stop() {
    routine_cancel_.store(true);
    StopMotion();
}

void RobotDrive::StopMotion() {
    if (mutex_ == nullptr)
        return;
    xSemaphoreTake(mutex_, portMAX_DELAY);
    // Serialize external cancellation with StartRoutine() under the same mutex.
    const bool from_routine = routine_task_ == xTaskGetCurrentTaskHandle();
    if (!from_routine) {
        routine_cancel_.store(true);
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
    running_ = false;
    deadline_us_ = 0;
    xSemaphoreGive(mutex_);
}

void RobotDrive::StopTimer(void* context) {
    auto* drive = static_cast<RobotDrive*>(context);
    xSemaphoreTake(drive->mutex_, portMAX_DELAY);
    // A callback queued for an old command must not stop a newer move.
    if (drive->running_ && esp_timer_get_time() >= drive->deadline_us_) {
        drive->SetOutputsLocked(0, 0);
        drive->running_ = false;
        drive->deadline_us_ = 0;
    }
    xSemaphoreGive(drive->mutex_);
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
    if (drive->emotion_active_ && now >= drive->emotion_deadline_) {
        if (drive->emotion_phase_ >= 8) {
            drive->CancelEmotionLocked();
        } else {
            const int phase = drive->emotion_phase_++;
            const auto& pulse = patterns[drive->emotion_preset_][phase / 2];
            const bool moving = phase % 2 == 0;
            drive->SetOutputsLocked(moving ? pulse[0] : 0, moving ? pulse[1] : 0);
            drive->emotion_deadline_ =
                now + (moving ? 80 + drive->emotion_intensity_ * 2 : 100) * 1000;
        }
    }
    xSemaphoreGive(drive->mutex_);
}
