#pragma once

#include <lvgl.h>

#include "features/cultural_reading/cultural_reading.h"

namespace kynangso {
class RobotCulturalReadingView {
public:
    RobotCulturalReadingView(int width, int height, const lv_font_t* font);
    ~RobotCulturalReadingView();

    void Show(const CulturalReading& reading);
    void SetVisible(bool visible);
    void SetFont(const lv_font_t* font);

private:
    lv_font_t text_font_{};
    lv_obj_t* root_ = nullptr;
    lv_obj_t* details_ = nullptr;
    lv_obj_t* title_ = nullptr;
    lv_obj_t* number_shadows_[3]{};
    lv_obj_t* primary_number_ = nullptr;
    lv_obj_t* profile_ = nullptr;
    lv_obj_t* section_title_ = nullptr;
    lv_obj_t* headline_ = nullptr;
    lv_obj_t* suggestion_ = nullptr;
    lv_obj_t* accent_ = nullptr;
    lv_obj_t* disclaimer_ = nullptr;
    bool needs_scroll_layout_ = false;
};
}  // namespace kynangso
