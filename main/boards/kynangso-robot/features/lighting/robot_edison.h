#pragma once

#include <esp_timer.h>
#include <mutex>
#include <string_view>

struct AudioPlaybackFrame;

namespace kynangso {

class RobotEdison {
public:
    enum class Effect { Warm, Cool, Celebrate, Left, Right, Stop };

    RobotEdison() = default;
    ~RobotEdison();
    void Init();
    bool Enable(bool enabled);
    bool Play(Effect effect);
    struct Config {
        bool enabled = false;
        bool warm_enabled = true;
        bool cool_enabled = true;
    };
    Config GetConfig();
    void SetChannelEnabled(bool warm, bool enabled);
    bool SetMode(std::string_view mode);
    void OnMusicFrame(const AudioPlaybackFrame& frame);

private:
    static void Tick(void* context);
    void Render();
    void Output(int warm, int cool);

    std::mutex mutex_;
    esp_timer_handle_t timer_ = nullptr;
    Config config_;
    bool pwm_ready_ = false;
    enum class Mode { Auto, Police, Burst, Hazard, Music, Night, Beacon };
    Mode mode_ = Mode::Auto;
    int64_t mode_start_ = 0;
    int64_t mode_end_ = 0;
    int64_t music_frame_at_ = 0;
    int music_level_ = 0;
    Effect effect_ = Effect::Warm;
    int64_t effect_start_ = 0;
    int64_t effect_end_ = 0;
    int warm_ = -1;
    int cool_ = -1;
};

}  // namespace kynangso
