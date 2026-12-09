#pragma once

#include <lvgl.h>

#include "features/numerology/numerology_reading.h"

namespace kynangso {
class RobotNumerologyView {
public:
    RobotNumerologyView(int width, int height, const lv_font_t* font);
    ~RobotNumerologyView();

    void Show(const NumerologyReading& reading);
    void SetVisible(bool visible);
    void SetFont(const lv_font_t* font);

private:
    lv_font_t text_font_{};
    lv_obj_t* root_ = nullptr;
    lv_obj_t* details_ = nullptr;
    lv_obj_t* number_shadows_[3]{};
    lv_obj_t* life_path_ = nullptr;
    lv_obj_t* profile_ = nullptr;
    lv_obj_t* personal_day_ = nullptr;
    lv_obj_t* headline_ = nullptr;
    lv_obj_t* suggestion_ = nullptr;
    lv_obj_t* lucky_color_ = nullptr;
    lv_obj_t* disclaimer_ = nullptr;
    bool needs_scroll_layout_ = false;
};
}  // namespace kynangso
