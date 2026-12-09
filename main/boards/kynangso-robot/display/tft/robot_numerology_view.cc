#include "display/tft/robot_numerology_view.h"

#include <cstdio>

LV_FONT_DECLARE(robot_time_font_14);
LV_FONT_DECLARE(robot_info_bold_20);
LV_FONT_DECLARE(robot_info_bold_36);
LV_FONT_DECLARE(robot_info_bold_48);

namespace kynangso {
namespace {
lv_obj_t* CreateLabel(lv_obj_t* parent, int x, int y, int width, int height, const char* text,
                      uint32_t color, const lv_font_t* font, lv_text_align_t align) {
    auto* label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_size(label, width, height);
    lv_label_set_text(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, align, 0);
    return label;
}

void DisableInteraction(lv_obj_t* object) {
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_CLICKABLE);
}

void AddMedallion(lv_obj_t* parent, int x, int y, int diameter, uint32_t color) {
    auto* ring = lv_obj_create(parent);
    lv_obj_remove_style_all(ring);
    lv_obj_set_size(ring, diameter, diameter);
    lv_obj_set_pos(ring, x, y);
    lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(ring, lv_color_hex(color), 0);
    lv_obj_set_style_border_opa(ring, LV_OPA_40, 0);
    lv_obj_set_style_border_width(ring, 1, 0);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    DisableInteraction(ring);
}
}  // namespace

RobotNumerologyView::RobotNumerologyView(int width, int height, const lv_font_t* font) {
    root_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(root_);
    lv_obj_set_size(root_, width, height);
    lv_obj_center(root_);
    lv_obj_set_style_bg_color(root_, lv_color_hex(0x10172B), 0);
    lv_obj_set_style_bg_grad_color(root_, lv_color_hex(0x202644), 0);
    lv_obj_set_style_bg_grad_dir(root_, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    DisableInteraction(root_);

    // Static LVGL geometry only; no bitmap, animation or periodic task is used.
    AddMedallion(root_, width - 51, 16, 35, 0xF1C76B);
    AddMedallion(root_, width - 42, 25, 17, 0x6BE0D0);
    auto* glow = lv_obj_create(root_);
    lv_obj_remove_style_all(glow);
    lv_obj_set_size(glow, width / 2, height / 3);
    lv_obj_align(glow, LV_ALIGN_BOTTOM_LEFT, -width / 8, height / 12);
    lv_obj_set_style_bg_color(glow, lv_color_hex(0x6C5CE7), 0);
    lv_obj_set_style_bg_opa(glow, LV_OPA_10, 0);
    lv_obj_set_style_radius(glow, LV_RADIUS_CIRCLE, 0);
    DisableInteraction(glow);

    auto* card = lv_obj_create(root_);
    lv_obj_remove_style_all(card);
    lv_obj_set_size(card, width - 20, height - 24);
    lv_obj_center(card);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x151F35), 0);
    lv_obj_set_style_bg_grad_color(card, lv_color_hex(0x202B43), 0);
    lv_obj_set_style_bg_grad_dir(card, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_90, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(0xD6B76A), 0);
    lv_obj_set_style_border_opa(card, LV_OPA_40, 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_radius(card, 18, 0);
    DisableInteraction(card);

    const int card_width = width - 20;
    const int card_height = height - 24;
    const int inset = 10;
    CreateLabel(card, inset, 7, card_width - 2 * inset, 19, "THẦN SỐ HỌC VUI", 0xF1C76B,
                &robot_time_font_14, LV_TEXT_ALIGN_CENTER);
    life_path_ = CreateLabel(card, inset, 23, card_width - 2 * inset, 57, "7", 0xFFF1C7,
                             &robot_info_bold_48, LV_TEXT_ALIGN_CENTER);
    profile_ = CreateLabel(card, inset + 2, 78, card_width - 2 * inset - 4, 22, "", 0xA9E5DC,
                           &robot_time_font_14, LV_TEXT_ALIGN_CENTER);

    auto* divider = lv_obj_create(card);
    lv_obj_remove_style_all(divider);
    lv_obj_set_size(divider, card_width - 36, 1);
    lv_obj_align(divider, LV_ALIGN_TOP_MID, 0, 104);
    lv_obj_set_style_bg_color(divider, lv_color_hex(0xD6B76A), 0);
    lv_obj_set_style_bg_opa(divider, LV_OPA_70, 0);
    DisableInteraction(divider);

    personal_day_ = CreateLabel(card, inset, 108, card_width - 2 * inset, 18, "CHỦ ĐỀ HÔM NAY · 7",
                                0x78D9CC, &robot_time_font_14, LV_TEXT_ALIGN_CENTER);
    headline_ = CreateLabel(card, inset + 2, 126, card_width - 2 * inset - 4, 25, "", 0xF7E9C2,
                            &robot_info_bold_20, LV_TEXT_ALIGN_CENTER);
    suggestion_ = CreateLabel(card, inset + 8, 151, card_width - 2 * inset - 16, 39, "", 0xD4DEEF,
                              &text_font_, LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(suggestion_, LV_LABEL_LONG_WRAP);
    lucky_color_ = CreateLabel(card, inset + 4, card_height - 30, card_width - 2 * inset - 8, 16,
                               "", 0xF1C76B, &robot_time_font_14, LV_TEXT_ALIGN_CENTER);
    disclaimer_ = CreateLabel(card, inset + 4, card_height - 15, card_width - 2 * inset - 8, 12,
                              "XEM VUI · KHÔNG PHẢI DỰ ĐOÁN", 0xA6B4CD, &robot_time_font_14,
                              LV_TEXT_ALIGN_CENTER);
    SetFont(font);
    SetVisible(false);
}

RobotNumerologyView::~RobotNumerologyView() {
    if (root_ != nullptr)
        lv_obj_delete(root_);
}

void RobotNumerologyView::Show(const NumerologyReading& reading) {
    char personal_day[32];
    char color[48];
    std::snprintf(personal_day, sizeof(personal_day), "CHỦ ĐỀ HÔM NAY · %d", reading.personal_day);
    std::snprintf(color, sizeof(color), "MÀU GỢI Ý VUI · %s", reading.lucky_color.c_str());
    lv_label_set_text_fmt(life_path_, "%d", reading.life_path);
    lv_label_set_text(profile_, reading.profile.c_str());
    lv_label_set_text(personal_day_, personal_day);
    lv_label_set_text(headline_, reading.headline.c_str());
    lv_label_set_text(suggestion_, reading.suggestion.c_str());
    lv_label_set_text(lucky_color_, color);
    lv_label_set_text(disclaimer_, reading.disclaimer.c_str());
}

void RobotNumerologyView::SetVisible(bool visible) {
    if (root_ == nullptr)
        return;
    if (visible) {
        lv_obj_remove_flag(root_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(root_);
    } else {
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
    }
}

void RobotNumerologyView::SetFont(const lv_font_t* font) {
    text_font_ = robot_time_font_14;
    text_font_.fallback = font;
    if (profile_ != nullptr)
        lv_obj_set_style_text_font(profile_, &text_font_, 0);
    if (suggestion_ != nullptr)
        lv_obj_set_style_text_font(suggestion_, &text_font_, 0);
    if (lucky_color_ != nullptr)
        lv_obj_set_style_text_font(lucky_color_, &text_font_, 0);
    if (disclaimer_ != nullptr)
        lv_obj_set_style_text_font(disclaimer_, &text_font_, 0);
}
}  // namespace kynangso
