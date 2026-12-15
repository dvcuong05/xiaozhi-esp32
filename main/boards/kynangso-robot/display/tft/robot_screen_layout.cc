#include "display/tft/robot_screen_layout.h"

#include <algorithm>
#include <cstdio>
#include <string_view>

LV_FONT_DECLARE(robot_info_font_16);
LV_FONT_DECLARE(robot_time_font_14);
LV_FONT_DECLARE(robot_info_bold_20);

namespace kynangso {
namespace {

void StyleRegion(lv_obj_t* object) {
    lv_obj_set_style_bg_color(object, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(object, 0, 0);
    lv_obj_set_style_radius(object, 0, 0);
    lv_obj_set_style_pad_all(object, 0, 0);
    lv_obj_clear_flag(object, LV_OBJ_FLAG_SCROLLABLE);
}

// Bound storage without splitting a UTF-8 code point.
std::string ClipText(const char* text) {
    const std::string_view input(text);
    constexpr size_t kMaxBytes = 1024;
    size_t end = std::min(input.size(), kMaxBytes);
    while (end > 0 && end < input.size() &&
           (static_cast<unsigned char>(input[end]) & 0xc0) == 0x80) {
        --end;
    }
    return std::string(input.substr(0, end));
}

}  // namespace

RobotScreenLayout::RobotScreenLayout(lv_obj_t* parent, int width, int height, const lv_font_t* font)
    : width_(width), height_(height) {
    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, width_, height_);
    lv_obj_center(root_);
    StyleRegion(root_);
    face_region_ = lv_obj_create(root_);
    StyleRegion(face_region_);
    info_region_ = lv_obj_create(root_);
    StyleRegion(info_region_);
    info_label_ = lv_label_create(info_region_);
    lv_obj_set_style_text_color(info_label_, lv_color_hex(0xE2E8F0), 0);
    lv_obj_set_style_text_align(info_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(info_label_, 2, 0);
    // Wrap normal sentences; overflow scrolls vertically within the text slot.
    lv_label_set_long_mode(info_label_, LV_LABEL_LONG_WRAP);
    SetFont(font);
    RenderText();
    SetVisible(false);
}

RobotScreenLayout::~RobotScreenLayout() { lv_obj_delete(root_); }

void RobotScreenLayout::SetFont(const lv_font_t* font) {
    if (font == nullptr) {
        return;
    }
    lv_obj_set_style_text_font(info_label_, font, 0);
    const int info_height = std::min(height_ / 3, 3 * (static_cast<int>(font->line_height) + 2));
    face_height_ = height_ - info_height - 12;
    lv_obj_set_size(face_region_, width_, face_height_);
    lv_obj_set_pos(face_region_, 0, 0);
    lv_obj_set_pos(info_region_, 8, face_height_ + 4);
    lv_obj_set_size(info_region_, width_ - 16, info_height);
    lv_obj_set_size(info_label_, width_ - 16, LV_SIZE_CONTENT);
    RenderText();
}

void RobotScreenLayout::SetLearning(const LearningDisplay& state) {
    if (state.topic.empty()) {
        if (!learning_) return;
        lv_obj_delete(learning_);
        learning_ = nullptr;
        lv_obj_remove_flag(face_region_, LV_OBJ_FLAG_HIDDEN);
        ClearText();
        return;
    }
    if (!learning_) {
        ClearText();
        lv_obj_add_flag(face_region_, LV_OBJ_FLAG_HIDDEN);
        learning_ = lv_obj_create(root_);
        StyleRegion(learning_);
        lv_obj_set_size(learning_, width_, height_);
        lv_obj_set_style_bg_color(learning_, lv_color_hex(0x08152B), 0);
    }
    lv_obj_clean(learning_);
    const bool math = state.question.find_first_of("=+*/") != std::string::npos;
    const bool hint = !state.hint.empty();
    const uint32_t accent = hint ? 0xFFD072 : state.accent;
    auto box = [&](int x, int y, int w, int h, uint32_t color, int radius) {
        auto* obj = lv_obj_create(learning_);
        StyleRegion(obj);
        lv_obj_set_size(obj, w, h);
        lv_obj_set_pos(obj, x, y);
        lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
        lv_obj_set_style_radius(obj, radius, 0);
        return obj;
    };
    auto label = [&](int x, int y, int w, const char* text, const lv_font_t* font, uint32_t color) {
        auto* l = lv_label_create(learning_);
        lv_obj_set_width(l, w);
        lv_obj_set_pos(l, x, y);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
        lv_obj_set_style_text_font(l, font, 0);
        lv_label_set_long_mode(l, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_label_set_text(l, text);
        return l;
    };
    // Tiny robot badge and a ten-step progress rail.
    box(11, 9, 28, 20, accent, 7);
    box(15, 13, 20, 12, 0x08152B, 5);
    for (int x : {19, 28})
        box(x, 16, 3, 6, accent, 2);
    box(24, 4, 2, 6, accent, 1);
    label(44, 9, width_ - 52, state.progress.c_str(), &robot_info_font_16, 0xFFFFFF);
    const int step = (width_ - 16) / 10;
    for (int i = 0; i < 10; ++i)
        box(8 + i * step, 37, step - 3, 4, i < state.number ? accent : 0x30445D, 2);
    label(10, 48, width_ - 20, state.topic.c_str(), &robot_info_font_16, 0xA9CDFB);
    const int panelHeight = height_ - 130;
    auto* panel = box(7, 74, width_ - 14, panelHeight,
                      hint   ? 0x372943
                      : math ? 0x103454
                             : 0x232952,
                      15);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(accent), 0);
    // Draw simple fraction exercises without evaluating the expression.
    char n1[3]{}, d1[3]{}, op[2]{}, n2[3]{}, d2[3]{};
    int end = 0;
    if (!hint && math && width_ >= 220 &&
        std::sscanf(state.question.c_str(), " %2[0-9] / %2[0-9] %1[+*/-] %2[0-9] / %2[0-9] = ? %n",
                    n1, d1, op, n2, d2, &end) == 5 &&
        static_cast<size_t>(end) == state.question.size()) {
        const int mid = 74 + panelHeight / 2;
        auto fraction = [&](int x, const char* n, const char* d) {
            label(x, mid - 34, 40, n, &robot_info_bold_20, 0xFFFFFF);
            box(x + 2, mid, 36, 2, accent, 1);
            label(x, mid + 4, 40, d, &robot_info_bold_20, 0xFFFFFF);
        };
        const int left = (width_ - 182) / 2;
        fraction(left, n1, d1);
        label(left + 42, mid - 14, 30, op, &robot_info_bold_20, accent);
        fraction(left + 74, n2, d2);
        label(left + 116, mid - 14, 32, "=", &robot_info_bold_20, accent);
        box(left + 150, mid - 19, 32, 38, 0x264D67, 8);
        label(left + 150, mid - 14, 32, "?", &robot_info_bold_20, 0xFFDA78);
    } else {
        auto* body = lv_label_create(panel);
        const std::string content = hint                     ? state.question + "\n" + state.hint
                                    : state.question.empty() ? state.feedback
                                                             : state.question;
        lv_label_set_text(body, content.c_str());
        lv_obj_set_width(body, width_ - 32);
        lv_obj_set_style_text_color(body, lv_color_white(), 0);
        lv_obj_set_style_text_align(body, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(body, 4, 0);
        lv_obj_set_style_text_font(
            body, content.size() < 65 ? &robot_info_bold_20 : &robot_info_font_16, 0);
        lv_obj_update_layout(panel);
        const int overflow = lv_obj_get_height(body) - panelHeight + 16;
        if (overflow <= 0) {
            lv_obj_center(body);
        } else {
            lv_obj_set_pos(body, 8, 7);
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, body);
            lv_anim_set_exec_cb(
                &a, [](void* obj, int32_t y) { lv_obj_set_y(static_cast<lv_obj_t*>(obj), y); });
            lv_anim_set_values(&a, 7, 7 - overflow);
            lv_anim_set_duration(&a, std::max(2500, overflow * 65));
            lv_anim_set_delay(&a, 1400);
            lv_anim_set_playback_delay(&a, 1600);
            lv_anim_set_playback_duration(&a, 500);
            lv_anim_set_repeat_delay(&a, 1400);
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
            lv_anim_start(&a);
        }
    }
    label(8, height_ - 50, width_ - 16, state.feedback.c_str(), &robot_info_font_16, accent);
    label(8, height_ - 25, width_ - 16, "Chạm đôi để thoát", &robot_time_font_14, 0xB9C9E8);
}

void RobotScreenLayout::SetVisible(bool visible) {
    if (visible) {
        lv_obj_remove_flag(root_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(root_);
    } else {
        // A full-screen action cancels a transient hint; it must not reappear
        // when QR or media finishes before the application timer expires.
        if (startup_hint_) {
            ClearText();
        }
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
    }
}

void RobotScreenLayout::SetInfoRegionVisible(bool visible) {
    if (visible && !learning_)
        lv_obj_remove_flag(info_region_, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(info_region_, LV_OBJ_FLAG_HIDDEN);
}

void RobotScreenLayout::SetBackgroundColor(uint32_t color) {
    const lv_color_t background = lv_color_hex(color);
    lv_obj_t* regions[] = {root_, face_region_, info_region_};
    for (lv_obj_t* region : regions) {
        lv_obj_set_style_bg_color(region, background, 0);
        lv_obj_set_style_bg_opa(region, LV_OPA_COVER, 0);
    }

    const unsigned red = (color >> 16) & 0xFF;
    const unsigned green = (color >> 8) & 0xFF;
    const unsigned blue = color & 0xFF;
    const unsigned brightness = (299 * red + 587 * green + 114 * blue) / 1000;
    lv_obj_set_style_text_color(
        info_label_, brightness > 150 ? lv_color_hex(0x101827) : lv_color_hex(0xE2E8F0), 0);
}

void RobotScreenLayout::RenderText() {
    lv_anim_delete(info_label_, nullptr);
    lv_obj_set_y(info_label_, 0);
    lv_label_set_text(info_label_, hide_subtitle_ && !startup_hint_ ? "" : text_.c_str());
    lv_obj_update_layout(info_region_);
    const int overflow = lv_obj_get_height(info_label_) - lv_obj_get_height(info_region_);
    if (overflow > 0) {
        lv_anim_t animation;
        lv_anim_init(&animation);
        lv_anim_set_var(&animation, info_label_);
        lv_anim_set_exec_cb(&animation, [](void* object, int32_t y) {
            lv_obj_set_y(static_cast<lv_obj_t*>(object), y);
        });
        lv_anim_set_values(&animation, 0, -overflow);
        lv_anim_set_duration(&animation, std::max(2500, overflow * 60));
        lv_anim_set_delay(&animation, 1500);
        lv_anim_set_playback_duration(&animation, 600);
        lv_anim_set_playback_delay(&animation, 1500);
        lv_anim_set_repeat_delay(&animation, 1500);
        lv_anim_set_repeat_count(&animation, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&animation);
    }
}

void RobotScreenLayout::SetText(const char* role, const char* text) {
    if (learning_ || role == nullptr || text == nullptr) {
        return;
    }
    startup_hint_ = false;
    role_ = role;
    text_ = ClipText(text);
    RenderText();
}

void RobotScreenLayout::RemoveText(const char* role, const char* text) {
    if (role != nullptr && text != nullptr && role_ == role && text_ == ClipText(text)) {
        ClearText();
    }
}

void RobotScreenLayout::ClearText() {
    startup_hint_ = false;
    role_.clear();
    text_.clear();
    RenderText();
}

void RobotScreenLayout::ShowStartupHint(const char* text) {
    if (text == nullptr) {
        return;
    }
    SetText("assistant", text);
    startup_hint_ = true;
    RenderText();
}

void RobotScreenLayout::HideStartupHint(const char* text) {
    if (startup_hint_) {
        RemoveText("assistant", text);
    }
}

void RobotScreenLayout::DismissStartupHint() {
    if (startup_hint_) {
        ClearText();
    }
}

void RobotScreenLayout::SetHideSubtitle(bool hide) {
    hide_subtitle_ = hide;
    RenderText();
}

bool RobotScreenLayout::CanShowInfoShuttle() const {
    return !learning_ && !hide_subtitle_ && !startup_hint_ &&
           role_.empty();
}

}  // namespace kynangso
