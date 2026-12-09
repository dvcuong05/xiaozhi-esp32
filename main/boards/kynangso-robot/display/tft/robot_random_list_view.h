#ifndef KYNANGSO_ROBOT_RANDOM_LIST_VIEW_H_
#define KYNANGSO_ROBOT_RANDOM_LIST_VIEW_H_

#include <lvgl.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kynangso {

class RobotRandomListView {
public:
    static constexpr size_t kMaxItems = 16;

    RobotRandomListView(int width, int height, const lv_font_t* font);
    ~RobotRandomListView();

    bool Show(const std::vector<std::string>& items);
    void SetVisible(bool visible);
    void SetFont(const lv_font_t* font);

private:
    int width_;
    int height_;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* title_ = nullptr;
    lv_obj_t* count_ = nullptr;
    lv_obj_t* list_ = nullptr;
    std::vector<lv_obj_t*> rows_;
    std::vector<lv_obj_t*> numbers_;
    std::vector<lv_obj_t*> labels_;
    lv_font_t text_font_{};
    bool needs_scroll_layout_ = false;

    static void ScrollList(void* list, int32_t position);
};

}  // namespace kynangso

#endif  // KYNANGSO_ROBOT_RANDOM_LIST_VIEW_H_
