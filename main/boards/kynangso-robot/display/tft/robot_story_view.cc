#include "display/tft/robot_story_view.h"

#include <algorithm>

LV_FONT_DECLARE(robot_info_bold_20);
LV_FONT_DECLARE(robot_time_font_14);

namespace kynangso {
namespace {

void DrawStoryBackdrop(lv_event_t* event) {
    auto* root = static_cast<lv_obj_t*>(lv_event_get_user_data(event));
    auto* layer = lv_event_get_layer(event);
    lv_area_t bounds;
    lv_obj_get_coords(root, &bounds);

    const int width = lv_area_get_width(&bounds);
    const int height = lv_area_get_height(&bounds);
    const int cx = bounds.x1 + width * 4 / 5;
    const int cy = bounds.y1 + height / 3;
    lv_draw_rect_dsc_t ring;
    lv_draw_rect_dsc_init(&ring);
    ring.radius = LV_RADIUS_CIRCLE;
    ring.bg_opa = LV_OPA_TRANSP;
    ring.border_color = lv_color_hex(0x9577F5);
    ring.border_width = 1;
    ring.border_opa = LV_OPA_20;
    for (int radius : {width / 5, width / 4, width / 3}) {
        const lv_area_t area = {cx - radius, cy - radius, cx + radius, cy + radius};
        lv_draw_rect(layer, &ring, &area);
    }

    constexpr lv_point_t sparkles[] = {{16, 25}, {83, 21}, {89, 63}, {12, 79}, {70, 88}};
    for (const auto& point : sparkles) {
        const int x = bounds.x1 + width * point.x / 100;
        const int y = bounds.y1 + height * point.y / 100;
        lv_draw_line_dsc_t line;
        lv_draw_line_dsc_init(&line);
        line.color = lv_color_hex(0x7DE3D1);
        line.opa = LV_OPA_30;
        line.width = 1;
        line.p1 = {x - 2, y};
        line.p2 = {x + 2, y};
        lv_draw_line(layer, &line);
        line.p1 = {x, y - 2};
        line.p2 = {x, y + 2};
        lv_draw_line(layer, &line);
    }
}

lv_obj_t* CreateLabel(lv_obj_t* parent, int width, const lv_font_t* font, uint32_t color,
                      lv_text_align_t align) {
    auto* label = lv_label_create(parent);
    lv_obj_set_width(label, width);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, align, 0);
    lv_obj_set_style_text_line_space(label, 2, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    return label;
}

}  // namespace

RobotStoryView::RobotStoryView(int width, int height, const lv_font_t* font) {
    title_font_ = robot_info_bold_20;
    title_font_.fallback = font;
    text_font_ = robot_time_font_14;
    text_font_.fallback = font;

    root_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(root_);
    lv_obj_set_size(root_, width, height);
    lv_obj_center(root_);
    lv_obj_set_style_bg_color(root_, lv_color_hex(0x10152C), 0);
    lv_obj_set_style_bg_grad_color(root_, lv_color_hex(0x24163B), 0);
    lv_obj_set_style_bg_grad_dir(root_, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(root_, DrawStoryBackdrop, LV_EVENT_DRAW_MAIN, root_);

    auto* eyebrow = CreateLabel(root_, width - 28, &text_font_, 0x74E6D4, LV_TEXT_ALIGN_CENTER);
    lv_label_set_text(eyebrow, "CHUYỆN VUI · KY NANG SO");
    lv_obj_align(eyebrow, LV_ALIGN_TOP_MID, 0, 16);

    category_ = CreateLabel(root_, width - 32, &text_font_, 0xB8A9FF, LV_TEXT_ALIGN_CENTER);
    lv_obj_align(category_, LV_ALIGN_TOP_MID, 0, 42);

    title_ = CreateLabel(root_, width - 30, &title_font_, 0xF5F4FF, LV_TEXT_ALIGN_CENTER);
    lv_obj_set_height(title_, std::max(52, height / 3));
    lv_label_set_long_mode(title_, LV_LABEL_LONG_WRAP);
    lv_obj_align(title_, LV_ALIGN_CENTER, 0, -12);

    auto* divider = lv_obj_create(root_);
    lv_obj_remove_style_all(divider);
    lv_obj_set_size(divider, width * 2 / 3, 2);
    lv_obj_align(divider, LV_ALIGN_CENTER, 0, height / 5);
    lv_obj_set_style_bg_color(divider, lv_color_hex(0x8A77E8), 0);
    lv_obj_set_style_bg_opa(divider, LV_OPA_60, 0);

    status_ = CreateLabel(root_, width - 28, &title_font_, 0xFFD27A, LV_TEXT_ALIGN_CENTER);
    lv_obj_align(status_, LV_ALIGN_CENTER, 0, height * 3 / 10);

    auto* touch_hint = CreateLabel(root_, width - 28, &text_font_, 0xD4D9EB, LV_TEXT_ALIGN_CENTER);
    lv_label_set_text(touch_hint, "CHẠM ĐÔI ĐỂ NGẮT");
    lv_obj_align(touch_hint, LV_ALIGN_BOTTOM_MID, 0, -30);

    auto* next_hint = CreateLabel(root_, width - 28, &text_font_, 0x9CA9C8, LV_TEXT_ALIGN_CENTER);
    lv_label_set_text(next_hint, "Nói ‘kể tiếp’ để nghe mẩu mới");
    lv_obj_align(next_hint, LV_ALIGN_BOTTOM_MID, 0, -12);

    SetVisible(false);
}

RobotStoryView::~RobotStoryView() {
    if (root_ != nullptr)
        lv_obj_delete(root_);
}

void RobotStoryView::Show(const std::string& title, const std::string& category) {
    lv_label_set_text(category_, category.c_str());
    lv_label_set_text(title_, title.c_str());
    SetStatus("SẮP KỂ");
}

void RobotStoryView::SetStatus(const char* status) {
    lv_label_set_text(status_, status != nullptr ? status : "ĐANG KỂ");
}

void RobotStoryView::SetVisible(bool visible) {
    if (visible) {
        lv_obj_remove_flag(root_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(root_);
    } else {
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
    }
}

}  // namespace kynangso
