#pragma once

#include <esp_timer.h>
#include <mutex>

namespace kynangso {

class RobotEdison {
public:
    enum class Effect { Warm, Cool, Celebrate, Left, Right, Stop };

    RobotEdison() = default;
    ~RobotEdison();
    void Init();
    bool Enable(bool enabled);
    bool Play(Effect effect);
    bool Enabled();

private:
    static void Tick(void* context);
    void Render();
    void Output(int warm, int cool);

    std::mutex mutex_;
    esp_timer_handle_t timer_ = nullptr;
    bool enabled_ = false;
    bool pwm_ready_ = false;
    Effect effect_ = Effect::Warm;
    int64_t effect_start_ = 0;
    int64_t effect_end_ = 0;
    int warm_ = -1;
    int cool_ = -1;
};

}  // namespace kynangso
