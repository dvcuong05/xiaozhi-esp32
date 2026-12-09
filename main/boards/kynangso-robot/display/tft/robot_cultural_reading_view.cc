#include "display/tft/robot_cultural_reading_view.h"

#include <algorithm>

LV_FONT_DECLARE(robot_time_font_14);
LV_FONT_DECLARE(robot_info_bold_48);

namespace kynangso {
namespace {

constexpr int kFrameInset = 3;

void DrawLine(lv_layer_t* layer, lv_point_t from, lv_point_t to, uint32_t color, lv_opa_t opacity) {
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.p1 = {from.x, from.y};
    line.p2 = {to.x, to.y};
    line.color = lv_color_hex(color);
    line.opa = opacity;
    line.width = 1;
    lv_draw_line(layer, &line);
}

void DrawBackground(lv_event_t* event) {
    auto* root = static_cast<lv_obj_t*>(lv_event_get_user_data(event));
    auto* layer = lv_event_get_layer(event);
    lv_area_t bounds;
    lv_obj_get_coords(root, &bounds);

    // Mirror the stepped key motif at each corner of the thin gold frame.
    constexpr lv_point_t corner[] = {{0, 19}, {0, 7},  {7, 7},  {7, 0}, {0, 0},
                                     {0, 4},  {12, 4}, {12, 0}, {19, 0}};
    for (int sx : {1, -1}) {
        for (int sy : {1, -1}) {
            const int x = sx > 0 ? bounds.x1 + kFrameInset : bounds.x2 - kFrameInset;
            const int y = sy > 0 ? bounds.y1 + kFrameInset : bounds.y2 - kFrameInset;
            for (unsigned i = 1; i < sizeof(corner) / sizeof(corner[0]); ++i) {
                DrawLine(layer, {x + sx * corner[i - 1].x, y + sy * corner[i - 1].y},
                         {x + sx * corner[i].x, y + sy * corner[i].y}, 0xE5B276, LV_OPA_90);
            }
        }
    }

    const int cx = (bounds.x1 + bounds.x2) / 2;
    const int cy = bounds.y1 + lv_area_get_height(&bounds) * 2 / 5;
    const int radius = std::min(lv_area_get_width(&bounds), lv_area_get_height(&bounds)) * 3 / 8;
    lv_draw_rect_dsc_t ring;
    lv_draw_rect_dsc_init(&ring);
    ring.radius = LV_RADIUS_CIRCLE;
    ring.bg_opa = LV_OPA_TRANSP;
    ring.border_color = lv_color_hex(0xBC85F1);
    ring.border_width = 1;
    ring.border_opa = LV_OPA_20;
    for (int r : {radius, radius * 9 / 10, radius / 2}) {
        const lv_area_t area = {cx - r, cy - r, cx + r, cy + r};
        lv_draw_rect(layer, &ring, &area);
    }
    constexpr lv_point_t rays[] = {{100, 0}, {87, 50}, {50, 87}, {0, 100}, {-50, 87}, {-87, 50}};
    for (const auto& ray : rays) {
        const int x = ray.x * radius / 100;
        const int y = ray.y * radius / 100;
        DrawLine(layer, {cx - x, cy - y}, {cx + x, cy + y}, 0xB97BE8, LV_OPA_10);
    }

    // Small fixed stars, positioned as percentages to fit different TFT sizes.
    constexpr lv_point_t stars[] = {{12, 28}, {85, 24}, {19, 53}, {91, 61},
                                    {8, 75},  {80, 84}, {29, 90}, {69, 19}};
    for (const auto& star : stars) {
        const int x = bounds.x1 + lv_area_get_width(&bounds) * star.x / 100;
        const int y = bounds.y1 + lv_area_get_height(&bounds) * star.y / 100;
        DrawLine(layer, {x - 2, y}, {x + 2, y}, 0xF2B7E7, LV_OPA_30);
        DrawLine(layer, {x, y - 2}, {x, y + 2}, 0xF2B7E7, LV_OPA_30);
    }
}

lv_obj_t* CreateLabel(lv_obj_t* parent, const char* text, uint32_t color, const lv_font_t* font) {
    auto* label = lv_label_create(parent);
    lv_obj_set_width(label, lv_pct(100));
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(label, font, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_label_set_text(label, text);
    return label;
}

void ScrollDetails(void* object, int32_t y) {
    lv_obj_scroll_to_y(static_cast<lv_obj_t*>(object), y, LV_ANIM_OFF);
}

}  // namespace

RobotCulturalReadingView::RobotCulturalReadingView(int width, int height, const lv_font_t* font) {
    root_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(root_);
    // Keep the backdrop opaque all the way to the panel edges.
    lv_obj_set_size(root_, width, height);
    lv_obj_center(root_);
    lv_obj_set_style_bg_color(root_, lv_color_hex(0x090C26), 0);
    lv_obj_set_style_bg_grad_color(root_, lv_color_hex(0x311336), 0);
    lv_obj_set_style_bg_grad_dir(root_, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(root_, DrawBackground, LV_EVENT_DRAW_MAIN, root_);

    auto* frame = lv_obj_create(root_);
    lv_obj_remove_style_all(frame);
    lv_obj_set_size(frame, width - 2 * kFrameInset, height - 2 * kFrameInset);
    lv_obj_center(frame);
    lv_obj_set_style_border_color(frame, lv_color_hex(0xCE9A69), 0);
    lv_obj_set_style_border_width(frame, 1, 0);
    lv_obj_set_style_border_opa(frame, LV_OPA_40, 0);
    lv_obj_remove_flag(frame, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(frame, LV_OBJ_FLAG_CLICKABLE);

    title_ = CreateLabel(root_, "", 0xF3D387, &robot_time_font_14);
    lv_obj_align(title_, LV_ALIGN_TOP_MID, 0, 8);
    for (auto*& shadow : number_shadows_) {
        shadow = CreateLabel(root_, "", 0xDE4D96, &robot_info_bold_48);
    }
    lv_obj_align(number_shadows_[0], LV_ALIGN_TOP_MID, 2, 29);
    lv_obj_align(number_shadows_[1], LV_ALIGN_TOP_MID, 2, 31);
    lv_obj_align(number_shadows_[2], LV_ALIGN_TOP_MID, 4, 31);
    primary_number_ = CreateLabel(root_, "", 0xFFCB4B, &robot_info_bold_48);
    lv_obj_align(primary_number_, LV_ALIGN_TOP_MID, 0, 27);

    constexpr int details_top = 94;
    details_ = lv_obj_create(root_);
    lv_obj_remove_style_all(details_);
    lv_obj_set_pos(details_, 9, details_top);
    lv_obj_set_size(details_, width - 18, height - details_top - 8);
    lv_obj_set_style_pad_row(details_, 2, 0);
    lv_obj_set_flex_flow(details_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(details_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(details_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_remove_flag(details_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(details_, LV_OBJ_FLAG_SCROLL_CHAIN_VER);

    profile_ = CreateLabel(details_, "", 0xE3B5FF, &text_font_);
    section_title_ = CreateLabel(details_, "", 0xF2C675, &text_font_);
    headline_ = CreateLabel(details_, "", 0xFFF1E1, &text_font_);
    suggestion_ = CreateLabel(details_, "", 0xF0E4F8, &text_font_);
    accent_ = CreateLabel(details_, "", 0xF3D387, &text_font_);
    disclaimer_ = CreateLabel(details_, "", 0xD4BFD9, &text_font_);
    SetFont(font);
    SetVisible(false);
}

RobotCulturalReadingView::~RobotCulturalReadingView() {
    if (root_ != nullptr)
        lv_obj_delete(root_);
}

void RobotCulturalReadingView::Show(const CulturalReading& reading) {
    lv_anim_delete(details_, ScrollDetails);
    lv_obj_scroll_to_y(details_, 0, LV_ANIM_OFF);
    for (auto* shadow : number_shadows_) {
        lv_label_set_text_fmt(shadow, "%d", reading.primary_number);
    }
    lv_label_set_text_fmt(primary_number_, "%d", reading.primary_number);
    lv_label_set_text(title_, reading.title.c_str());
    lv_label_set_text(profile_, reading.profile.c_str());
    lv_label_set_text(section_title_, reading.section_title.c_str());
    lv_label_set_text(headline_, reading.headline.c_str());
    lv_label_set_text(suggestion_, reading.suggestion.c_str());
    lv_label_set_text(accent_, reading.accent.c_str());
    lv_label_set_text(disclaimer_, reading.disclaimer.c_str());
    needs_scroll_layout_ = true;
}

void RobotCulturalReadingView::SetVisible(bool visible) {
    if (!visible) {
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
        if (lv_anim_delete(details_, ScrollDetails))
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
    lv_obj_update_layout(details_);
    const int32_t start = lv_obj_get_scroll_y(details_);
    const int32_t remaining = lv_obj_get_scroll_bottom(details_);
    if (remaining <= 0)
        return;

    lv_anim_t scroll;
    lv_anim_init(&scroll);
    lv_anim_set_var(&scroll, details_);
    lv_anim_set_exec_cb(&scroll, ScrollDetails);
    lv_anim_set_values(&scroll, start, start + remaining);
    const auto duration = static_cast<uint32_t>(std::clamp<int32_t>(remaining * 60, 2000, 15000));
    lv_anim_set_delay(&scroll, 1500);
    lv_anim_set_duration(&scroll, duration);
    lv_anim_set_reverse_duration(&scroll, duration);
    lv_anim_set_reverse_delay(&scroll, 0);
    lv_anim_set_repeat_delay(&scroll, 0);
    lv_anim_set_repeat_count(&scroll, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&scroll);
}

void RobotCulturalReadingView::SetFont(const lv_font_t* font) {
    text_font_ = robot_time_font_14;
    text_font_.fallback = font;
    for (auto* label : {profile_, section_title_, headline_, suggestion_, accent_, disclaimer_}) {
        lv_obj_set_style_text_font(label, &text_font_, 0);
        lv_obj_refresh_self_size(label);
    }
    lv_anim_delete(details_, ScrollDetails);
    needs_scroll_layout_ = true;
}

}  // namespace kynangso
