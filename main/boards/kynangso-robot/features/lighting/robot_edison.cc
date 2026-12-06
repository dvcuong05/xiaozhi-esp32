#include "features/lighting/robot_edison.h"

#include "application.h"
#include "config.h"
#include "display/tft/robot_spectrum.h"
#include "features/motion/robot_drive.h"
#include "settings.h"

#include <driver/ledc.h>

namespace kynangso {
namespace {
constexpr auto kMode = LEDC_LOW_SPEED_MODE;
constexpr auto kTimer = LEDC_TIMER_1;
constexpr ledc_channel_t kChannels[] = {LEDC_CHANNEL_1, LEDC_CHANNEL_2};
constexpr gpio_num_t kPins[] = {EDISON_WARM_GPIO, EDISON_COOL_GPIO};
constexpr int64_t kTickUs = 50000;
constexpr int64_t kEffectUs = 650000;

int Breathe(int64_t ms, int period, int peak) {
    const int phase = ms % period;
    const int ramp = phase < period / 2 ? phase : period - phase;
    return ramp * peak / (period / 2);
}
}  // namespace

RobotEdison::~RobotEdison() {
    if (timer_) {
        esp_timer_stop(timer_);
        esp_timer_delete(timer_);
    }
    if (pwm_ready_)
        Output(0, 0);
}

void RobotEdison::Init(const RobotDrive& drive, std::function<bool()> exploring) {
    drive_ = &drive;
    exploring_ = std::move(exploring);
    for (auto pin : kPins) {
        gpio_set_level(pin, 0);
        gpio_set_direction(pin, GPIO_MODE_OUTPUT);
        gpio_set_level(pin, 0);
    }
    Settings settings("edison");
    config_.warm_enabled = settings.GetBool("warm_enabled", true);
    config_.cool_enabled = settings.GetBool("cool_enabled", true);
    const int saved_mode = settings.GetInt("mode", static_cast<int>(Mode::Auto));
    if (saved_mode >= static_cast<int>(Mode::Auto) && saved_mode <= static_cast<int>(Mode::Duet))
        mode_ = static_cast<Mode>(saved_mode);
    if (settings.GetBool("enabled"))
        Enable(true);
}

bool RobotEdison::Enable(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (config_.enabled == enabled)
        return true;
    if (enabled) {
        if (!pwm_ready_) {
            ledc_timer_config_t timer{};
            timer.speed_mode = kMode;
            timer.timer_num = kTimer;
            timer.duty_resolution = LEDC_TIMER_8_BIT;
            timer.freq_hz = 1000;
            timer.clk_cfg = LEDC_AUTO_CLK;
            if (ledc_timer_config(&timer) != ESP_OK)
                return false;
            for (int i = 0; i < 2; ++i) {
                ledc_channel_config_t channel{};
                channel.gpio_num = kPins[i];
                channel.speed_mode = kMode;
                channel.channel = kChannels[i];
                channel.timer_sel = kTimer;
                if (ledc_channel_config(&channel) != ESP_OK)
                    return false;
            }
            pwm_ready_ = true;
        }
        if (!timer_) {
            esp_timer_create_args_t args{};
            args.callback = Tick;
            args.arg = this;
            args.name = "edison";
            args.skip_unhandled_events = true;
            if (esp_timer_create(&args, &timer_) != ESP_OK)
                return false;
        }
        if (esp_timer_start_periodic(timer_, kTickUs) != ESP_OK)
            return false;
    } else {
        esp_timer_stop(timer_);
        safety_warning_until_ = 0;
        Output(0, 0);
    }
    effect_end_ = 0;
    turn_deadline_ = 0;
    mode_start_ = esp_timer_get_time();
    music_frame_at_ = 0;
    music_level_ = 0;
    config_.enabled = enabled;
    Settings settings("edison", true);
    settings.SetBool("enabled", enabled);
    return true;
}

RobotEdison::Config RobotEdison::GetConfig() {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
}

void RobotEdison::SetChannelEnabled(bool warm, bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    bool& channel = warm ? config_.warm_enabled : config_.cool_enabled;
    if (channel == enabled)
        return;
    channel = enabled;
    if (pwm_ready_ && !enabled)
        Output(warm_ > 0 ? warm_ : 0, cool_ > 0 ? cool_ : 0);
    Settings settings("edison", true);
    settings.SetBool(warm ? "warm_enabled" : "cool_enabled", enabled);
}

bool RobotEdison::SetMode(std::string_view mode) {
    if (mode == "on" || mode == "off")
        return Enable(mode == "on");
    if (mode == "warm_on" || mode == "warm_off" || mode == "cool_on" || mode == "cool_off") {
        SetChannelEnabled(mode.starts_with("warm"), mode.ends_with("_on"));
        return true;
    }
    if (mode == "warm") return Play(Effect::Warm);
    if (mode == "cool") return Play(Effect::Cool);
    if (mode == "celebrate") return Play(Effect::Celebrate);
    if (mode == "find") return Play(Effect::Find);
    Mode next;
    if (mode == "auto") next = Mode::Auto;
    else if (mode == "police") next = Mode::Police;
    else if (mode == "burst") next = Mode::Burst;
    else if (mode == "hazard") next = Mode::Hazard;
    else if (mode == "music") next = Mode::Music;
    else if (mode == "night") next = Mode::Night;
    else if (mode == "beacon") next = Mode::Beacon;
    else if (mode == "strobe") next = Mode::Strobe;
    else if (mode == "double") next = Mode::Double;
    else if (mode == "triple") next = Mode::Triple;
    else if (mode == "sweep") next = Mode::Sweep;
    else if (mode == "duet") next = Mode::Duet;
    else return false;
    std::lock_guard<std::mutex> lock(mutex_);
    if (!config_.enabled)
        return false;
    if (mode_ != next) {
        Settings settings("edison", true);
        settings.SetInt("mode", static_cast<int>(next));
        mode_ = next;
    }
    effect_end_ = 0;
    mode_start_ = esp_timer_get_time();
    music_frame_at_ = 0;
    music_level_ = 0;
    return true;
}

void RobotEdison::OnMusicFrame(const AudioPlaybackFrame& frame, int bass, int treble) {
    std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);
    if (!lock || !config_.enabled)
        return;
    if (mode_ == Mode::Music) {
        music_level_ = RobotSpectrum::SpeechLevel(frame);
    } else if (mode_ == Mode::Duet && bass >= 0 && treble >= 0) {
        bass_ = bass;
        treble_ = treble;
    } else {
        return;
    }
    music_frame_at_ = esp_timer_get_time();
}

void RobotEdison::SetFocusPhase(FocusPhase phase) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (focus_phase_ != phase) {
        focus_phase_ = phase;
        focus_changed_at_ = esp_timer_get_time();
    }
}

void RobotEdison::SetTurnSignal(int turn, int lease_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!config_.enabled || turn == 0) {
        turn_deadline_ = 0;
        return;
    }
    const auto now = esp_timer_get_time();
    if (turn_ != turn || now >= turn_deadline_)
        turn_started_at_ = now;
    turn_ = turn;
    turn_deadline_ = now + static_cast<int64_t>(lease_ms) * 1000;
}

bool RobotEdison::Play(Effect effect) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!config_.enabled)
        return false;
    if (effect != Effect::Stop && effect != Effect::Find &&
        (mode_ != Mode::Auto || focus_phase_ != FocusPhase::None ||
         (effect_ == Effect::Find && esp_timer_get_time() < effect_end_)))
        return false;
    const int64_t now = esp_timer_get_time();
    if (now >= effect_end_ || effect_ != effect)
        effect_start_ = now;
    effect_ = effect;
    effect_end_ = now + (effect == Effect::Find ? 15000000 : kEffectUs);
    return true;
}

bool RobotEdison::PlaySafetyWarning() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!config_.enabled || (!config_.warm_enabled && !config_.cool_enabled))
        return false;
    safety_warning_start_ = esp_timer_get_time();
    safety_warning_until_ = safety_warning_start_ + 3000000;
    return true;
}

void RobotEdison::Tick(void* context) {
    auto* led = static_cast<RobotEdison*>(context);
    if (led->mutex_.try_lock()) {
        if (led->config_.enabled)
            led->Render();
        led->mutex_.unlock();
    }
}

void RobotEdison::Render() {
    const int64_t now = esp_timer_get_time();
    if (now < safety_warning_until_) {
        const int64_t elapsed_ms = (now - safety_warning_start_) / 1000;
        const int duty = elapsed_ms % 700 < 250 ? 125 : 0;
        return config_.warm_enabled ? Output(duty, 0) : Output(0, duty);
    }
    if (now < turn_deadline_ && !(now < effect_end_ && effect_ == Effect::Stop)) {
        const int duty = ((now - turn_started_at_) / 250000) % 2 == 0 ? 110 : 0;
        // Pins are named by where the lamps sit when viewed from the front.
        return Output(turn_ > 0 ? duty : 0, turn_ < 0 ? duty : 0);
    }
    if (now < effect_end_) {
        const bool pulse = ((now - effect_start_) / 140000) % 2 == 0;
        switch (effect_) {
            case Effect::Warm: return Output(pulse ? 108 : 0, 0);
            case Effect::Cool: return Output(0, pulse ? 108 : 0);
            case Effect::Celebrate: return Output(pulse ? 104 : 0, pulse ? 0 : 104);
            case Effect::Stop: return Output(pulse ? 104 : 0, pulse ? 104 : 0);
            case Effect::Find: {
                const bool warm = ((now - effect_start_) / 450000) % 2 == 0;
                return Output(warm ? 105 : 0, warm ? 0 : 105);
            }
        }
    }
    if (focus_phase_ != FocusPhase::None) {
        if (now - focus_changed_at_ < 350000)
            return Output(90, 90);
        if (focus_phase_ == FocusPhase::Focus)
            return Output(0, 20);
        if (focus_phase_ == FocusPhase::Break)
            return Output(20, 0);
    }
    if (drive_) {
        using Cue = RobotDrive::LightCue;
        switch (drive_->GetRoutineLightCue()) {
            case Cue::Left: return Output(0, 95);
            case Cue::Right: return Output(95, 0);
            case Cue::Forward: return Output(35, 70);
            case Cue::Backward: return Output(70, 35);
            case Cue::DanceWarm: return Output(110, 12);
            case Cue::DanceCool: return Output(12, 110);
            case Cue::Pause: return Output(0, 0);
            case Cue::Off: break;
        }
    }
    if (exploring_ && exploring_() && Application::GetInstance().GetDeviceState() == kDeviceStateIdle) {
        const int phase = (now / 1000) % 2400;
        return phase < 1200 ? Output(Breathe(phase, 1200, 40), 0)
                            : Output(0, Breathe(phase - 1200, 1200, 40));
    }
    const int64_t elapsed = (now - mode_start_) / 1000;
    switch (mode_) {
        case Mode::Police: {
            const bool warm = (elapsed / 250) % 2 == 0;
            return Output(warm ? 110 : 0, warm ? 0 : 110);
        }
        case Mode::Burst: {
            // Three 100 ms flashes, followed by a longer dark interval.
            const auto phase = elapsed % 1100;
            const int duty = phase < 500 && phase % 200 < 100 ? 105 : 0;
            return Output(duty, duty);
        }
        case Mode::Strobe: {
            const int duty = elapsed % 200 < 100 ? 105 : 0;
            return Output(duty, duty);
        }
        case Mode::Double:
        case Mode::Triple: {
            const int side_ms = mode_ == Mode::Double ? 400 : 600;
            const auto phase = elapsed % (2 * side_ms + 300);
            const bool flash = phase < 2 * side_ms && phase % 200 < 100;
            return Output(flash && phase < side_ms ? 105 : 0,
                          flash && phase >= side_ms ? 105 : 0);
        }
        case Mode::Sweep: {
            const auto phase = elapsed % 1000;
            return Output(phase < 400 ? 105 : 0, phase >= 250 && phase < 650 ? 105 : 0);
        }
        case Mode::Hazard: return Output(elapsed % 700 < 250 ? 125 : 0, 0);
        case Mode::Beacon: return Output(0, elapsed % 1200 < 180 ? 105 : 0);
        case Mode::Music: {
            const int level = now - music_frame_at_ < 200000 ? music_level_ : 0;
            return Output(level / 3, level / 2);
        }
        case Mode::Duet:
            return now - music_frame_at_ < 200000 ? Output(bass_ / 2, treble_ / 2)
                                                  : Output(0, 0);
        case Mode::Night: return Output(8, 0);
        case Mode::Auto: break;
    }
    const int64_t ms = now / 1000;
    switch (Application::GetInstance().GetDeviceState()) {
        case kDeviceStateStarting:
        case kDeviceStateWifiConfiguring:
        case kDeviceStateConnecting: return Output(Breathe(ms, 1200, 90), 0);
        case kDeviceStateListening: return Output(0, Breathe(ms, 1400, 105));
        case kDeviceStateSpeaking: return Output(Breathe(ms, 800, 100), 12);
        case kDeviceStateFatalError: return Output((ms / 300) % 2 ? 115 : 0, 0);
        case kDeviceStateIdle: return Output(Breathe(ms, 3000, 25), 0);
        default: return Output(0, 0);
    }
}

void RobotEdison::Output(int warm, int cool) {
    // The Edison mutex serializes writes. Set duty directly because the
    // combined ESP-IDF API requires the hardware fade service.
    const auto update = [](ledc_channel_t channel, int duty, int& applied) {
        if (applied != duty && ledc_set_duty(kMode, channel, duty) == ESP_OK &&
            ledc_update_duty(kMode, channel) == ESP_OK) {
            applied = duty;
        }
    };
    update(kChannels[0], config_.warm_enabled ? warm : 0, warm_);
    update(kChannels[1], config_.cool_enabled ? cool : 0, cool_);
}
}  // namespace kynangso
