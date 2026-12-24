#pragma once

#include <lvgl.h>

#include <string>

namespace kynangso {
class RobotStoryView {
public:
    RobotStoryView(int width, int height, const lv_font_t* font);
    ~RobotStoryView();

    void Show(const std::string& title, const std::string& category);
    void SetStatus(const char* status);
    void SetVisible(bool visible);

private:
    lv_obj_t* root_ = nullptr;
    lv_obj_t* category_ = nullptr;
    lv_obj_t* title_ = nullptr;
    lv_obj_t* status_ = nullptr;
    lv_font_t title_font_{};
    lv_font_t text_font_{};
};
}  // namespace kynangso
