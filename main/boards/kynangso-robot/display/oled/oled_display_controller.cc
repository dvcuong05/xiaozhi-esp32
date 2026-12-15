#include "display/oled/oled_display_controller.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "lvgl.h"

extern "C" {
extern const lv_font_t robot_oled_font_10;
extern const lv_font_t robot_time_font_14;
}

namespace kynangso {
namespace {

constexpr int kGlyphSpacing = 1;
constexpr const char* kMonthNames[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

uint32_t DecodeUtf8(const char* input, size_t remaining, size_t* consumed) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(input);
    if (remaining == 0) {
        *consumed = 0;
        return '?';
    }
    if (bytes[0] < 0x80) {
        *consumed = 1;
        return bytes[0];
    }
    if (remaining >= 2 && (bytes[0] & 0xe0) == 0xc0 && (bytes[1] & 0xc0) == 0x80) {
        *consumed = 2;
        return ((bytes[0] & 0x1f) << 6) | (bytes[1] & 0x3f);
    }
    if (remaining >= 3 && (bytes[0] & 0xf0) == 0xe0 && (bytes[1] & 0xc0) == 0x80 &&
        (bytes[2] & 0xc0) == 0x80) {
        *consumed = 3;
        return ((bytes[0] & 0x0f) << 12) | ((bytes[1] & 0x3f) << 6) | (bytes[2] & 0x3f);
    }
    if (remaining >= 4 && (bytes[0] & 0xf8) == 0xf0 && (bytes[1] & 0xc0) == 0x80 &&
        (bytes[2] & 0xc0) == 0x80 && (bytes[3] & 0xc0) == 0x80) {
        *consumed = 4;
        return ((bytes[0] & 0x07) << 18) | ((bytes[1] & 0x3f) << 12) | ((bytes[2] & 0x3f) << 6) |
               (bytes[3] & 0x3f);
    }
    *consumed = 1;
    return '?';
}

bool IsWhitespace(uint32_t codepoint) {
    return codepoint == ' ' || codepoint == '\t' || codepoint == '\r' || codepoint == '\n';
}

int MarqueeTextWidth(const char* text, const lv_font_t* font) {
    if (text == nullptr || font == nullptr) {
        return 0;
    }

    const int fallback_scale = font->line_height > 16 ? 2 : 1;
    int width = 0;
    const char* cursor = text;
    while (*cursor != '\0') {
        const size_t remaining = std::strlen(cursor);
        size_t consumed = 1;
        const uint32_t codepoint = DecodeUtf8(cursor, remaining, &consumed);
        lv_font_glyph_dsc_t glyph = {};
        if (lv_font_get_glyph_dsc(font, &glyph, codepoint, 0)) {
            width += glyph.adv_w;
        } else {
            const oled_clock_font::Glyph fallback = oled_clock_font::GetGlyph(codepoint);
            width += (fallback.width + kGlyphSpacing) * fallback_scale;
        }
        cursor += consumed;
    }
    return width;
}

}  // namespace

void OledDisplayController::Configure(uint8_t* framebuffer, size_t framebuffer_size, int width,
                                      int height, int rotation) {
    framebuffer_ = framebuffer;
    framebuffer_size_ = framebuffer_size;
    width_ = width;
    height_ = height;
    rotation_ = rotation == 180 ? 180 : 0;
    marquee_offset_ = 0;
    info_scroll_offset_ = 0;
    last_mode_ = OledDisplayMode::Clock;
    last_text_[0] = '\0';
    last_info_scroll_text_[0] = '\0';
}

void OledDisplayController::Disable() {
    framebuffer_ = nullptr;
    framebuffer_size_ = 0;
    width_ = 0;
    height_ = 0;
    marquee_offset_ = 0;
    info_scroll_offset_ = 0;
    last_text_[0] = '\0';
    last_info_scroll_text_[0] = '\0';
}

bool OledDisplayController::IsValidMode(int32_t mode) {
    return mode >= static_cast<int32_t>(OledDisplayMode::Clock) &&
           mode <= static_cast<int32_t>(OledDisplayMode::Off);
}

bool OledDisplayController::IsValidSpeed(int32_t speed) { return speed >= 1 && speed <= 5; }

bool OledDisplayController::IsValidFontSize(int32_t font_size) {
    return font_size >= 0 && font_size <= 2;
}

void OledDisplayController::NormalizeText(const char* input, char* output, size_t output_size) {
    if (output == nullptr || output_size == 0) {
        return;
    }
    output[0] = '\0';
    if (input == nullptr) {
        return;
    }

    size_t output_length = 0;
    while (*input != '\0' && output_length + 1 < output_size) {
        const size_t remaining = std::strlen(input);
        size_t consumed = 1;
        const uint32_t codepoint = DecodeUtf8(input, remaining, &consumed);
        if (consumed == 0) {
            break;
        }
        if (IsWhitespace(codepoint)) {
            output[output_length++] = ' ';
        } else if (codepoint == '?' && static_cast<uint8_t>(*input) >= 0x80) {
            output[output_length++] = '?';
        } else if (output_length + consumed < output_size) {
            std::memcpy(output + output_length, input, consumed);
            output_length += consumed;
        } else {
            break;
        }
        input += consumed;
    }
    output[output_length] = '\0';
}

void OledDisplayController::Clear() {
    if (framebuffer_ != nullptr) {
        std::memset(framebuffer_, 0, framebuffer_size_);
    }
}

void OledDisplayController::SetPixel(int x, int y) {
    if (framebuffer_ == nullptr || x < 0 || y < 0 || x >= width_ || y >= height_) {
        return;
    }
    if (rotation_ == 180) {
        x = width_ - 1 - x;
        y = height_ - 1 - y;
    }
    const size_t offset = static_cast<size_t>(x) + static_cast<size_t>(y / 8) * width_;
    if (offset < framebuffer_size_) {
        framebuffer_[offset] |= static_cast<uint8_t>(1U << (y % 8));
    }
}

void OledDisplayController::DrawWifiBars(int x, int y, int rssi) {
    int bars = 0;
    if (rssi != 0) {
        bars = rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : 1;
    }

    constexpr int kBarWidth = 3;
    constexpr int kBarGap = 2;
    constexpr int kBaseline = 13;
    constexpr int kBarHeights[] = {3, 6, 9, 12};
    for (int bar = 0; bar < 4; ++bar) {
        if (bar >= bars) {
            continue;
        }
        for (int row = kBaseline - kBarHeights[bar]; row < kBaseline; ++row) {
            for (int column = 0; column < kBarWidth; ++column) {
                SetPixel(x + bar * (kBarWidth + kBarGap) + column, y + row);
            }
        }
    }
}

void OledDisplayController::DrawMark(oled_clock_font::Mark mark, int x, int y, int scale) {
    if (mark == oled_clock_font::Mark::None) {
        return;
    }

    auto draw = [this, x, y, scale](int column, int row) {
        for (int y_scale = 0; y_scale < scale; ++y_scale) {
            for (int x_scale = 0; x_scale < scale; ++x_scale) {
                SetPixel(x + column * scale + x_scale, y + row * scale + y_scale);
            }
        }
    };

    switch (mark) {
        case oled_clock_font::Mark::Acute:
            draw(3, 0);
            draw(2, 1);
            break;
        case oled_clock_font::Mark::Grave:
            draw(1, 0);
            draw(2, 1);
            break;
        case oled_clock_font::Mark::Hook:
            draw(2, 0);
            draw(3, 1);
            break;
        case oled_clock_font::Mark::Tilde:
            draw(1, 0);
            draw(2, 0);
            draw(3, 1);
            draw(4, 1);
            break;
        case oled_clock_font::Mark::Dot:
            draw(2, 0);
            break;
        case oled_clock_font::Mark::Breve:
            draw(1, 1);
            draw(2, 0);
            draw(3, 1);
            break;
        case oled_clock_font::Mark::Circumflex:
            draw(1, 1);
            draw(2, 0);
            draw(3, 1);
            break;
        case oled_clock_font::Mark::Horn:
            draw(1, 0);
            draw(2, 1);
            draw(3, 1);
            break;
        case oled_clock_font::Mark::Stroke:
            draw(1, 3);
            draw(2, 3);
            draw(3, 3);
            break;
        case oled_clock_font::Mark::None:
            break;
    }
}

void OledDisplayController::DrawGlyph(const oled_clock_font::Glyph& glyph, int x, int y,
                                      int scale) {
    if (glyph.bitmap == nullptr || glyph.width == 0 || glyph.height == 0 || scale < 1) {
        return;
    }
    const int bitmap_height =
        glyph.width > oled_clock_font::kGlyphWidth ? glyph.height : oled_clock_font::kGlyphHeight;
    for (int row = 0; row < bitmap_height; ++row) {
        for (int column = 0; column < glyph.width; ++column) {
            if ((glyph.bitmap[row] & (1U << (glyph.width - 1 - column))) == 0) {
                continue;
            }
            for (int y_scale = 0; y_scale < scale; ++y_scale) {
                for (int x_scale = 0; x_scale < scale; ++x_scale) {
                    SetPixel(x + column * scale + x_scale,
                             y + (glyph.base_y + row) * scale + y_scale);
                }
            }
        }
    }

    if (glyph.shape != oled_clock_font::Mark::None) {
        DrawMark(glyph.shape, x, y, scale);
    }
    if (glyph.tone != oled_clock_font::Mark::None) {
        int tone_y = y;
        if (glyph.shape != oled_clock_font::Mark::None) {
            tone_y = y + (glyph.tone == oled_clock_font::Mark::Dot ? 10 : 2) * scale;
        } else if (glyph.tone == oled_clock_font::Mark::Dot) {
            tone_y = y + 8 * scale;
        }
        DrawMark(glyph.tone, x, tone_y, scale);
    }
}

void OledDisplayController::DrawText(const char* text, int x, int y, int scale) {
    DrawTextWithSpacing(text, x, y, scale, kGlyphSpacing);
}

void OledDisplayController::DrawTextWithSpacing(const char* text, int x, int y, int scale,
                                                int spacing) {
    if (text == nullptr || scale < 1) {
        return;
    }
    int cursor_x = x;
    const char* cursor = text;
    while (*cursor != '\0') {
        const size_t remaining = std::strlen(cursor);
        size_t consumed = 1;
        const uint32_t codepoint = DecodeUtf8(cursor, remaining, &consumed);
        const oled_clock_font::Glyph glyph = oled_clock_font::GetGlyph(codepoint);
        if (glyph.width > 0) {
            DrawGlyph(glyph, cursor_x, y, scale);
            cursor_x += glyph.width * scale + spacing * scale;
        }
        cursor += consumed;
    }
}

int OledDisplayController::TextWidth(const char* text, int scale) const {
    return TextWidthWithSpacing(text, scale, kGlyphSpacing);
}

int OledDisplayController::TextWidthWithSpacing(const char* text, int scale, int spacing) const {
    if (text == nullptr || *text == '\0' || scale < 1) {
        return 0;
    }
    int width = 0;
    int visible_glyphs = 0;
    const char* cursor = text;
    while (*cursor != '\0') {
        const size_t remaining = std::strlen(cursor);
        size_t consumed = 1;
        const uint32_t codepoint = DecodeUtf8(cursor, remaining, &consumed);
        const oled_clock_font::Glyph glyph = oled_clock_font::GetGlyph(codepoint);
        if (glyph.width > 0) {
            width += glyph.width * scale;
            ++visible_glyphs;
        }
        cursor += consumed;
    }
    if (visible_glyphs > 1) {
        width += (visible_glyphs - 1) * spacing * scale;
    }
    return width;
}

int OledDisplayController::TextHeight(const char* text, int scale) const {
    if (text == nullptr || *text == '\0' || scale < 1) {
        return 0;
    }
    int height = 0;
    const char* cursor = text;
    while (*cursor != '\0') {
        const size_t remaining = std::strlen(cursor);
        size_t consumed = 1;
        const uint32_t codepoint = DecodeUtf8(cursor, remaining, &consumed);
        const oled_clock_font::Glyph glyph = oled_clock_font::GetGlyph(codepoint);
        height = std::max(height, static_cast<int>(glyph.height) * scale);
        cursor += consumed;
    }
    return height;
}

int OledDisplayController::ChooseScale(const char* text, int max_scale) const {
    for (int scale = max_scale; scale >= 1; --scale) {
        if (TextWidth(text, scale) <= width_ && TextHeight(text, scale) <= height_) {
            return scale;
        }
    }
    return 1;
}

void OledDisplayController::DrawCenteredText(const char* text, int y, int scale) {
    DrawText(text, (width_ - TextWidth(text, scale)) / 2, y, scale);
}

int OledDisplayController::FontTextWidth(const char* text, const lv_font_t* font) const {
    return MarqueeTextWidth(text, font);
}

void OledDisplayController::DrawFontText(const char* text, int x, int y, const lv_font_t* font) {
    if (text == nullptr || font == nullptr)
        return;

    const int font_line_height = static_cast<int>(font->line_height);
    const int font_base_line = static_cast<int>(font->base_line);
    int cursor_x = x;
    const char* cursor = text;
    while (*cursor != '\0') {
        const size_t remaining = std::strlen(cursor);
        size_t consumed = 1;
        const uint32_t codepoint = DecodeUtf8(cursor, remaining, &consumed);
        lv_font_glyph_dsc_t glyph = {};
        if (lv_font_get_glyph_dsc(font, &glyph, codepoint, 0)) {
            if (glyph.box_w > 0 && glyph.box_h > 0 && glyph.format == LV_FONT_GLYPH_FORMAT_A1) {
                glyph.req_raw_bitmap = 1;
                const auto* bitmap = static_cast<const uint8_t*>(
                    glyph.resolved_font->get_glyph_bitmap(&glyph, nullptr));
                if (bitmap != nullptr) {
                    const int glyph_x = cursor_x + glyph.ofs_x;
                    const int glyph_y =
                        y + font_line_height - font_base_line - glyph.box_h - glyph.ofs_y;
                    for (int row = 0; row < glyph.box_h; ++row) {
                        for (int column = 0; column < glyph.box_w; ++column) {
                            const size_t pixel_index =
                                static_cast<size_t>(row) * glyph.box_w + column;
                            const size_t byte_offset =
                                glyph.stride > 0 ? static_cast<size_t>(row) * glyph.stride +
                                                       static_cast<size_t>(column / 8)
                                                 : pixel_index / 8;
                            const int bit_offset =
                                glyph.stride > 0 ? column % 8 : static_cast<int>(pixel_index % 8);
                            if ((bitmap[byte_offset] & (0x80U >> bit_offset)) != 0)
                                SetPixel(glyph_x + column, glyph_y + row);
                        }
                    }
                }
            }
            cursor_x += glyph.adv_w;
            lv_font_glyph_release_draw_data(&glyph);
        } else {
            const oled_clock_font::Glyph fallback = oled_clock_font::GetGlyph(codepoint);
            const int fallback_scale = font_line_height > 16 ? 2 : 1;
            const int glyph_height = fallback.width > oled_clock_font::kGlyphWidth
                                         ? fallback.height
                                         : oled_clock_font::kGlyphHeight;
            const int fallback_y =
                y + std::max(0, (font_line_height - glyph_height * fallback_scale) / 2);
            DrawGlyph(fallback, cursor_x, fallback_y, fallback_scale);
            cursor_x += (fallback.width + kGlyphSpacing) * fallback_scale;
        }
        cursor += consumed;
    }
}

void OledDisplayController::DrawCenteredFontText(const char* text, int y, const lv_font_t* font) {
    DrawFontText(text, (width_ - FontTextWidth(text, font)) / 2, y, font);
}

void OledDisplayController::DrawClock(time_t now) {
    char clock_text[] = "--:--:--";
    tm local_time = {};
    if (now >= 1577836800 && localtime_r(&now, &local_time) != nullptr) {
        std::snprintf(clock_text, sizeof(clock_text), "%02d:%02d:%02d", local_time.tm_hour,
                      local_time.tm_min, local_time.tm_sec);
    }
    const int scale = ChooseScale(clock_text, 8);
    const int text_height = TextHeight(clock_text, scale);
    DrawCenteredText(clock_text, (height_ - text_height) / 2, scale);
}

void OledDisplayController::DrawBoot(const char* title, const char* network_line) {
    char title_text[64] = {};
    char network_text[96] = {};
    NormalizeText(title, title_text, sizeof(title_text));
    NormalizeText(network_line, network_text, sizeof(network_text));

    // The 128x32 OLED has enough room for two compact, centered lines. Keep
    // this independent of the user-selected OLED mode so the network address
    // remains visible throughout the boot sequence.
    const int title_scale = ChooseScale(title_text, 1);
    const int network_scale = ChooseScale(network_text, 1);
    const int line_height = oled_clock_font::kGlyphHeight * std::max(title_scale, network_scale);
    const int line_gap = 4;
    const int first_y = std::max(0, (height_ - line_height * 2 - line_gap) / 2);
    DrawCenteredText(title_text, first_y, title_scale);
    DrawCenteredText(network_text, first_y + line_height + line_gap, network_scale);
}

void OledDisplayController::DrawStatus(const char* line_1, const char* line_2, time_t now,
                                       int wifi_rssi) {
    (void)line_1;
    char status_text[16] = {};
    NormalizeText(line_2, status_text, sizeof(status_text));
    char clock_text[32] = "--:--:--";
    char date_text[32] = "---???";
    tm local_time = {};
    if (now >= 1577836800 && localtime_r(&now, &local_time) != nullptr) {
        std::snprintf(clock_text, sizeof(clock_text), "%02d:%02d:%02d", local_time.tm_hour,
                      local_time.tm_min, local_time.tm_sec);
        const int month = std::clamp(local_time.tm_mon, 0, 11);
        std::snprintf(date_text, sizeof(date_text), "%02d-%s", local_time.tm_mday,
                      kMonthNames[month]);
    }

    // Give the two-line clock/date block enough room for 2x glyphs while
    // keeping the full SPEAKING/LISTENING labels in the compact right column.
    constexpr int kRightStatusWidth = 45;
    const int divider_x = std::min(width_ - 1, std::max(0, width_ - kRightStatusWidth - 1));
    for (int y = 2; y < height_ - 2; y += 2) {
        SetPixel(divider_x, y);
    }

    const int left_width = std::max(1, divider_x - 2);
    constexpr int kClockScale = 2;
    constexpr int kDateScale = 1;
    constexpr int kCompactSpacing = 0;
    const int clock_x = std::max(
        0, (left_width - TextWidthWithSpacing(clock_text, kClockScale, kCompactSpacing)) / 2);
    const int date_x = std::max(
        0, (left_width - TextWidthWithSpacing(date_text, kDateScale, kCompactSpacing)) / 2);
    const int clock_height = oled_clock_font::kGlyphHeight * kClockScale;
    const int date_height = oled_clock_font::kGlyphHeight * kDateScale;
    // Leave one complete glyph row between the large clock and the smaller date.
    const int line_gap = oled_clock_font::kGlyphHeight;
    const int block_height = clock_height + line_gap + date_height;
    const int first_y = std::max(0, (height_ - block_height) / 2);
    const int date_y = first_y + clock_height + line_gap;
    DrawTextWithSpacing(clock_text, clock_x, first_y, kClockScale, kCompactSpacing);
    DrawTextWithSpacing(date_text, date_x, date_y, kDateScale, kCompactSpacing);

    const int right_x = divider_x + 1;
    const int right_width = std::max(1, width_ - right_x);
    constexpr int kWifiIconWidth = 4 * 3 + 3 * 2;
    const int wifi_x = right_x + std::max(0, (right_width - kWifiIconWidth) / 2);
    DrawWifiBars(wifi_x, 1, wifi_rssi);

    const int status_width = TextWidthWithSpacing(status_text, 1, kCompactSpacing);
    const int status_x = right_x + std::max(0, (right_width - status_width) / 2);
    const int status_y = std::max(0, height_ - oled_clock_font::kGlyphHeight - 1);
    DrawTextWithSpacing(status_text, status_x, status_y, 1, kCompactSpacing);
}

void OledDisplayController::DrawMarquee(const OledDisplaySettings& settings) {
    char normalized[sizeof(settings.text)] = {};
    NormalizeText(settings.text, normalized, sizeof(normalized));
    if (normalized[0] == '\0') {
        DrawClock(time(nullptr));
        return;
    }

    const lv_font_t* font = &robot_time_font_14;
    if (settings.font_size == 1 ||
        (settings.font_size == 0 && MarqueeTextWidth(normalized, font) > width_)) {
        font = &robot_oled_font_10;
    }

    const int line_height = static_cast<int>(font->line_height);
    const int text_width = FontTextWidth(normalized, font);
    const int text_y = std::max(0, (height_ - line_height) / 2);

    if (text_width <= width_) {
        DrawFontText(normalized, (width_ - text_width) / 2, text_y, font);
        return;
    }

    const int gap = width_ / 3;
    const int x = width_ - marquee_offset_;
    DrawFontText(normalized, x, text_y, font);
    marquee_offset_ += std::clamp<int>(settings.speed, 1, 5);
    if (marquee_offset_ > width_ + text_width + gap) {
        marquee_offset_ = 0;
    }
}

bool OledDisplayController::Render(const OledDisplaySettings& settings, const char* status_line_1,
                                   const char* status_line_2, time_t now, int wifi_rssi) {
    if (framebuffer_ == nullptr || framebuffer_size_ == 0 || width_ <= 0 || height_ <= 0) {
        return false;
    }
    OledDisplaySettings normalized_settings = settings;
    NormalizeText(settings.text, normalized_settings.text, sizeof(normalized_settings.text));
    if (last_mode_ != normalized_settings.mode ||
        std::strcmp(last_text_, normalized_settings.text) != 0) {
        marquee_offset_ = normalized_settings.mode == OledDisplayMode::Marquee ? width_ : 0;
    }
    last_mode_ = normalized_settings.mode;
    std::snprintf(last_text_, sizeof(last_text_), "%s", normalized_settings.text);

    Clear();
    switch (normalized_settings.mode) {
        case OledDisplayMode::Clock:
            DrawClock(now);
            break;
        case OledDisplayMode::Marquee:
            DrawMarquee(normalized_settings);
            break;
        case OledDisplayMode::Status:
            DrawStatus(status_line_1, status_line_2, now, wifi_rssi);
            break;
        case OledDisplayMode::Off:
            break;
    }
    return true;
}

bool OledDisplayController::RenderBoot(const char* title, const char* network_line) {
    if (framebuffer_ == nullptr || framebuffer_size_ == 0 || width_ <= 0 || height_ <= 0) {
        return false;
    }

    Clear();
    DrawBoot(title, network_line);
    return true;
}

bool OledDisplayController::RenderInfo(const char* title, const char* value, const char* status,
                                       const char* detail, int scroll_step) {
    if (framebuffer_ == nullptr || framebuffer_size_ == 0 || width_ <= 0 || height_ <= 0) {
        return false;
    }

    char normalized_title[48] = {};
    char normalized_value[160] = {};
    char normalized_status[48] = {};
    char normalized_detail[48] = {};
    NormalizeText(title, normalized_title, sizeof(normalized_title));
    NormalizeText(value, normalized_value, sizeof(normalized_value));
    NormalizeText(status, normalized_status, sizeof(normalized_status));
    NormalizeText(detail, normalized_detail, sizeof(normalized_detail));

    Clear();
    const lv_font_t* font = &robot_oled_font_10;
    constexpr int kFontLineHeight = 15;
    const int title_width = FontTextWidth(normalized_title, font);
    if (std::strcmp(last_info_title_scroll_text_, normalized_title) != 0) {
        std::snprintf(last_info_title_scroll_text_, sizeof(last_info_title_scroll_text_), "%s",
                      normalized_title);
        info_title_scroll_offset_ = width_;
    }
    if (title_width <= width_) {
        DrawCenteredFontText(normalized_title, 0, font);
    } else {
        const int cycle = title_width + width_;
        const int x = width_ - info_title_scroll_offset_ % std::max(cycle, 1);
        DrawFontText(normalized_title, x, 0, font);
        info_title_scroll_offset_ += std::clamp(scroll_step, 1, 12);
    }

    if (height_ < 45) {
        char summary[224] = {};
        std::snprintf(summary, sizeof(summary), "%s%s%s", normalized_value,
                      normalized_status[0] ? " | " : "", normalized_status);
        if (std::strcmp(last_info_scroll_text_, summary) != 0) {
            std::snprintf(last_info_scroll_text_, sizeof(last_info_scroll_text_), "%s", summary);
            info_scroll_offset_ = width_;
        }
        const int summary_width = FontTextWidth(summary, font);
        const int cycle = summary_width + width_;
        const int x = summary_width <= width_ ? (width_ - summary_width) / 2
                                              : width_ - info_scroll_offset_ % std::max(cycle, 1);
        DrawFontText(summary, x, height_ - kFontLineHeight, font);
        info_scroll_offset_ += std::clamp(scroll_step, 1, 12);
    } else {
        if (std::strcmp(last_info_scroll_text_, normalized_value) != 0) {
            std::snprintf(last_info_scroll_text_, sizeof(last_info_scroll_text_), "%s",
                          normalized_value);
            info_scroll_offset_ = width_;
        }
        const int value_width = FontTextWidth(normalized_value, font);
        if (value_width <= width_) {
            DrawCenteredFontText(normalized_value, 16, font);
        } else {
            const int cycle = value_width + width_;
            const int x = width_ - info_scroll_offset_ % std::max(cycle, 1);
            DrawFontText(normalized_value, x, 16, font);
            info_scroll_offset_ += std::clamp(scroll_step, 1, 12);
        }
        for (int x = 2; x < width_ - 2; x += 2)
            SetPixel(x, kFontLineHeight);
        DrawCenteredFontText(normalized_status, 32, font);
        if (height_ >= 60 && normalized_detail[0] != '\0')
            DrawCenteredFontText(normalized_detail, 48, font);
    }
    return true;
}

bool OledDisplayController::RenderSafetyAlert(const char* reason, const char* detail,
                                              bool warning_visible) {
    if (framebuffer_ == nullptr || framebuffer_size_ == 0 || width_ <= 0 || height_ <= 0)
        return false;

    char normalized_reason[48] = {};
    char normalized_detail[48] = {};
    NormalizeText(reason, normalized_reason, sizeof(normalized_reason));
    NormalizeText(detail, normalized_detail, sizeof(normalized_detail));
    Clear();

    const auto line = [this](int x0, int y0, int x1, int y1) {
        const int dx = std::abs(x1 - x0);
        const int dy = std::abs(y1 - y0);
        const int steps = std::max(dx, dy);
        for (int i = 0; i <= steps; ++i) {
            SetPixel(x0 + (x1 - x0) * i / std::max(steps, 1),
                     y0 + (y1 - y0) * i / std::max(steps, 1));
        }
    };

    // Outline a compact warning triangle. Blink only its exclamation mark so
    // the reason remains readable while the alert is active.
    constexpr int icon_x = 4;
    constexpr int icon_y = 2;
    line(icon_x + 8, icon_y, icon_x, icon_y + 15);
    line(icon_x, icon_y + 15, icon_x + 16, icon_y + 15);
    line(icon_x + 16, icon_y + 15, icon_x + 8, icon_y);
    if (warning_visible) {
        line(icon_x + 8, icon_y + 4, icon_x + 8, icon_y + 10);
        SetPixel(icon_x + 8, icon_y + 13);
    }

    const int text_x = icon_x + 21;
    DrawFontText("CẢNH BÁO AN TOÀN", text_x, 2, &robot_oled_font_10);
    for (int x = 2; x < width_ - 2; x += 2)
        SetPixel(x, 18);

    if (height_ < 45) {
        DrawCenteredFontText(normalized_reason, 18, &robot_oled_font_10);
    } else {
        DrawCenteredFontText(normalized_reason, 22, &robot_oled_font_10);
        if (normalized_detail[0] != '\0')
            DrawCenteredFontText(normalized_detail, height_ - 15, &robot_oled_font_10);
    }
    return true;
}

bool OledDisplayController::RenderBluetooth(const char* text, int phase) {
    if (!framebuffer_ || width_ <= 0 || height_ <= 0)
        return false;
    Clear();
    // Draw icons as pixels so no extra font or bitmap asset is required.
    const auto line = [this](int x0, int y0, int x1, int y1) {
        const int dx = std::abs(x1 - x0), dy = std::abs(y1 - y0);
        const int steps = std::max(dx, dy);
        for (int i = 0; i <= steps; ++i)
            SetPixel(x0 + (x1 - x0) * i / std::max(steps, 1),
                     y0 + (y1 - y0) * i / std::max(steps, 1));
    };
    line(2, 2, 12, 12);
    line(12, 12, 7, 16);
    line(7, 16, 7, 0);
    line(7, 0, 12, 4);
    line(12, 4, 2, 14);
    DrawFontText("Bluetooth", 19, 1, &robot_oled_font_10);
    if (phase == 2) {
        line(width_ - 13, 7, width_ - 9, 11);
        line(width_ - 9, 11, width_ - 2, 3);
    } else if (phase == 3) {
        line(width_ - 12, 3, width_ - 3, 12);
        line(width_ - 3, 3, width_ - 12, 12);
    } else if (phase == 1) {
        line(width_ - 13, 4, width_ - 8, 4);
        line(width_ - 13, 4, width_ - 13, 9);
        line(width_ - 13, 9, width_ - 6, 9);
        line(width_ - 8, 6, width_ - 2, 6);
        line(width_ - 2, 6, width_ - 2, 12);
        line(width_ - 7, 12, width_ - 2, 12);
    } else {
        line(width_ - 13, 3, width_ - 6, 3);
        line(width_ - 6, 3, width_ - 6, 10);
        line(width_ - 6, 10, width_ - 13, 10);
        line(width_ - 13, 10, width_ - 13, 3);
        line(width_ - 6, 10, width_ - 2, 14);
        SetPixel(width_ - 10, 5 + marquee_offset_ / 3 % 4);
    }
    if (std::strcmp(last_text_, text) != 0) {
        std::snprintf(last_text_, sizeof(last_text_), "%s", text);
        marquee_offset_ = 0;
    }
    const int text_width = FontTextWidth(text, &robot_oled_font_10);
    const int cycle = text_width + width_;
    const int x = text_width <= width_ ? (width_ - text_width) / 2
                                       : width_ - marquee_offset_ % std::max(cycle, 1);
    const int text_line_height = static_cast<int>(robot_oled_font_10.line_height);
    DrawFontText(text, x, std::max(0, height_ - text_line_height), &robot_oled_font_10);
    marquee_offset_ += 2;
    return true;
}

}  // namespace kynangso
