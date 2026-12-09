#include "display/tft/robot_random_list_view.h"

#include <esp_random.h>

#include <algorithm>
#include <array>
#include <utility>

LV_FONT_DECLARE(robot_time_font_14);
LV_FONT_DECLARE(robot_info_bold_20);

namespace kynangso {
namespace {

constexpr std::array<uint32_t, RobotRandomListView::kMaxItems> kLabelColors = {
    0x36D6C3, 0x60A5FA, 0xFBBF24, 0xF472B6, 0xA78BFA, 0x34D399, 0xFB7185, 0x22D3EE,
    0xC084FC, 0xA3E635, 0xFDBA74, 0x818CF8, 0x4ADE80, 0x38BDF8, 0xE879F9, 0xF97316};

uint32_t RandomBelow(uint32_t upper_bound) {
    const uint32_t threshold = static_cast<uint32_t>(-upper_bound) % upper_bound;
    uint32_t value = 0;
    do {
        value = esp_random();
    } while (value < threshold);
    return value % upper_bound;
}

}  // namespace

RobotRandomListView::RobotRandomListView(int width, int height, const lv_font_t* font)
    : width_(width), height_(height) {
    root_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(root_);
    lv_obj_set_size(root_, width_, height_);
    lv_obj_center(root_);
    lv_obj_set_style_bg_color(root_, lv_color_hex(0x08111F), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_CLICKABLE);

    title_ = lv_label_create(root_);
    lv_obj_set_pos(title_, 10, 7);
    lv_obj_set_size(title_, width_ - 20, 24);
    lv_label_set_long_mode(title_, LV_LABEL_LONG_DOT);
    lv_label_set_text(title_, "THỨ TỰ NGẪU NHIÊN");
    lv_obj_set_style_text_font(title_, &robot_info_bold_20, 0);
    lv_obj_set_style_text_color(title_, lv_color_hex(0xF4F7FF), 0);

    count_ = lv_label_create(root_);
    lv_obj_set_pos(count_, 11, 32);
    lv_obj_set_size(count_, width_ - 22, 18);
    lv_obj_set_style_text_font(count_, &robot_time_font_14, 0);
    lv_obj_set_style_text_color(count_, lv_color_hex(0x36D6C3), 0);

    auto* divider = lv_obj_create(root_);
    lv_obj_remove_style_all(divider);
    lv_obj_set_pos(divider, 10, 53);
    lv_obj_set_size(divider, width_ - 20, 1);
    lv_obj_set_style_bg_color(divider, lv_color_hex(0x263B57), 0);
    lv_obj_set_style_bg_opa(divider, LV_OPA_COVER, 0);
    lv_obj_remove_flag(divider, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(divider, LV_OBJ_FLAG_CLICKABLE);

    list_ = lv_obj_create(root_);
    lv_obj_remove_style_all(list_);
    lv_obj_set_pos(list_, 8, 60);
    lv_obj_set_size(list_, width_ - 16, std::max(0, height_ - 68));
    lv_obj_set_style_pad_all(list_, 2, 0);
    lv_obj_set_style_pad_row(list_, 5, 0);
    lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_remove_flag(list_, LV_OBJ_FLAG_SCROLL_CHAIN_VER);

    rows_.reserve(kMaxItems);
    numbers_.reserve(kMaxItems);
    labels_.reserve(kMaxItems);
    for (size_t index = 0; index < kMaxItems; ++index) {
        auto* row = lv_obj_create(list_);
        lv_obj_remove_style_all(row);
        lv_obj_set_width(row, width_ - 24);
        lv_obj_set_height(row, LV_SIZE_CONTENT);
        lv_obj_set_style_min_height(row, 38, 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(0x111D30), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x263B57), 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_radius(row, 8, 0);
        lv_obj_set_style_pad_hor(row, 6, 0);
        lv_obj_set_style_pad_ver(row, 5, 0);
        lv_obj_set_style_pad_column(row, 8, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        auto* number = lv_label_create(row);
        lv_obj_set_size(number, 34, 24);
        lv_obj_set_style_radius(number, 7, 0);
        lv_obj_set_style_bg_opa(number, LV_OPA_COVER, 0);
        lv_obj_set_style_text_font(number, &robot_info_bold_20, 0);
        lv_obj_set_style_text_color(number, lv_color_white(), 0);
        lv_obj_set_style_text_align(number, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_pad_ver(number, 1, 0);

        auto* label = lv_label_create(row);
        lv_obj_set_width(label, std::max(80, width_ - 100));
        lv_obj_set_flex_grow(label, 1);
        lv_obj_set_height(label, LV_SIZE_CONTENT);
        lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(label, &text_font_, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(0xEAF2FF), 0);
        lv_obj_set_style_text_line_space(label, 1, 0);

        rows_.push_back(row);
        numbers_.push_back(number);
        labels_.push_back(label);
        lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
    }

    SetFont(font);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

RobotRandomListView::~RobotRandomListView() {
    if (root_ != nullptr)
        lv_obj_delete(root_);
}

bool RobotRandomListView::Show(const std::vector<std::string>& items) {
    if (root_ == nullptr || items.size() < 2 || items.size() > kMaxItems)
        return false;

    auto colors = kLabelColors;
    for (size_t index = colors.size() - 1; index > 0; --index) {
        const size_t other = RandomBelow(static_cast<uint32_t>(index + 1));
        std::swap(colors[index], colors[other]);
    }

    lv_anim_delete(list_, ScrollList);
    lv_obj_scroll_to_y(list_, 0, LV_ANIM_OFF);
    for (auto* row : rows_)
        lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);

    lv_label_set_text_fmt(count_, "%u MỤC ĐÃ XÁO TRỘN",
                          static_cast<unsigned>(items.size()));
    for (size_t index = 0; index < items.size(); ++index) {
        const lv_color_t color = lv_color_hex(colors[index]);
        lv_obj_set_style_bg_color(numbers_[index], color, 0);
        lv_label_set_text_fmt(numbers_[index], "%u", static_cast<unsigned>(index + 1));
        lv_label_set_text(labels_[index], items[index].c_str());
        lv_obj_set_style_text_color(labels_[index], color, 0);
        lv_obj_clear_flag(rows_[index], LV_OBJ_FLAG_HIDDEN);
    }
    needs_scroll_layout_ = true;
    return true;
}

void RobotRandomListView::SetVisible(bool visible) {
    if (!visible) {
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
        if (lv_anim_delete(list_, ScrollList))
            needs_scroll_layout_ = true;
        return;
    }

    if (lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_remove_flag(root_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(root_);
    }
    if (!needs_scroll_layout_)
        return;

    needs_scroll_layout_ = false;
    lv_obj_update_layout(list_);
    const int32_t remaining = lv_obj_get_scroll_bottom(list_);
    if (remaining <= 0)
        return;

    lv_anim_t scroll;
    lv_anim_init(&scroll);
    lv_anim_set_var(&scroll, list_);
    lv_anim_set_exec_cb(&scroll, ScrollList);
    lv_anim_set_values(&scroll, 0, remaining);
    const auto duration =
        static_cast<uint32_t>(std::clamp<int32_t>(remaining * 45, 2500, 12000));
    lv_anim_set_delay(&scroll, 1200);
    lv_anim_set_duration(&scroll, duration);
    lv_anim_set_reverse_duration(&scroll, duration);
    lv_anim_set_reverse_delay(&scroll, 900);
    lv_anim_set_repeat_delay(&scroll, 900);
    lv_anim_set_repeat_count(&scroll, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&scroll);
}

void RobotRandomListView::SetFont(const lv_font_t* font) {
    text_font_ = robot_time_font_14;
    text_font_.fallback = font;
    for (auto* label : labels_) {
        lv_obj_set_style_text_font(label, &text_font_, 0);
        lv_obj_refresh_self_size(label);
    }
    if (list_ != nullptr) {
        lv_anim_delete(list_, ScrollList);
        needs_scroll_layout_ = true;
    }
}

void RobotRandomListView::ScrollList(void* list, int32_t position) {
    lv_obj_scroll_to_y(static_cast<lv_obj_t*>(list), position, LV_ANIM_OFF);
}

}  // namespace kynangso
