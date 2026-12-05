#ifndef KYNANGSO_ROBOT_LOTTERY_DRAW_VIEW_H_
#define KYNANGSO_ROBOT_LOTTERY_DRAW_VIEW_H_

#include <lvgl.h>

#include "features/lottery/lottery_draw.h"

#include <array>
#include <cstddef>
#include <functional>

namespace kynangso {

class RobotLotteryDrawView {
public:
    RobotLotteryDrawView(int width, int height, const lv_font_t* fallback_font,
                         std::function<void()> on_finished);
    ~RobotLotteryDrawView();

    RobotLotteryDrawView(const RobotLotteryDrawView&) = delete;
    RobotLotteryDrawView& operator=(const RobotLotteryDrawView&) = delete;

    bool Start(LotteryDraw draw);
    void SetVisible(bool visible);
    void SetFont(const lv_font_t* font);
    bool IsActive() const { return active_; }

private:
    static constexpr size_t kMaxSlots = 7;
    static constexpr uint32_t kFramePeriodMs = 80;
    static constexpr size_t kRollStartFrame = 8;
    static constexpr size_t kRollStepFrames = 4;
    static constexpr size_t kFinalHoldFrames = 28;

    int width_;
    int height_;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* card_ = nullptr;
    lv_obj_t* title_ = nullptr;
    lv_obj_t* subtitle_ = nullptr;
    lv_obj_t* status_ = nullptr;
    std::array<lv_obj_t*, 6> number_cells_{};
    std::array<lv_obj_t*, 6> number_labels_{};
    lv_obj_t* special_cell_ = nullptr;
    lv_obj_t* special_label_ = nullptr;
    lv_timer_t* timer_ = nullptr;
    LotteryDraw draw_{};
    std::array<std::array<char, 3>, kMaxSlots> number_text_{};
    std::function<void()> on_finished_;
    lv_font_t text_font_{};
    const lv_font_t* fallback_font_ = nullptr;
    size_t frame_ = 0;
    size_t slot_count_ = 0;
    uint8_t rolling_max_ = 99;
    bool active_ = false;

    lv_obj_t *table_ = nullptr, *body_ = nullptr;
    std::array<lv_obj_t*, 24> sparks_{};
    void Celebrate(int strength, unsigned tick);
    void Build();
    void SetNumber(size_t index, uint8_t value);
    void UpdateFrame();
    static void OnTimer(lv_timer_t* timer);
};

}  // namespace kynangso

#endif  // KYNANGSO_ROBOT_LOTTERY_DRAW_VIEW_H_
