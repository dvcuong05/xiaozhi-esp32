#ifndef KYNANGSO_ROBOT_OLED_DISPLAY_CONTROLLER_H_
#define KYNANGSO_ROBOT_OLED_DISPLAY_CONTROLLER_H_

#include <cstddef>
#include <cstdint>
#include <ctime>

#include "display/oled/oled_clock_font.h"
#include "lvgl.h"

namespace kynangso {

enum class OledDisplayMode : int32_t {
    Clock = 0,
    Marquee = 1,
    Status = 2,
    Off = 3,
};

struct OledDisplaySettings {
    OledDisplayMode mode = OledDisplayMode::Clock;
    char text[241] = {};
    int32_t speed = 2;
    int32_t font_size = 0;
};

class OledDisplayController {
public:
    static constexpr size_t kMaxTextLength = sizeof(OledDisplaySettings::text) - 1;

    void Configure(uint8_t* framebuffer, size_t framebuffer_size, int width, int height,
                   int rotation);
    void Disable();

    bool RenderBluetooth(const char* text, int phase);
    bool RenderBoot(const char* title, const char* network_line);
    bool RenderInfo(const char* title, const char* value, const char* status, const char* detail,
                    int scroll_step = 2);
    bool RenderSafetyAlert(const char* reason, const char* detail, bool warning_visible);
    bool Render(const OledDisplaySettings& settings, const char* status_line_1,
                const char* status_line_2, time_t now, int wifi_rssi = 0);

    static bool IsValidMode(int32_t mode);
    static bool IsValidSpeed(int32_t speed);
    static bool IsValidFontSize(int32_t font_size);
    static void NormalizeText(const char* input, char* output, size_t output_size);

private:
    uint8_t* framebuffer_ = nullptr;
    size_t framebuffer_size_ = 0;
    int width_ = 0;
    int height_ = 0;
    int rotation_ = 0;
    int marquee_offset_ = 0;
    int info_scroll_offset_ = 0;
    int info_title_scroll_offset_ = 0;
    OledDisplayMode last_mode_ = OledDisplayMode::Clock;
    char last_text_[sizeof(OledDisplaySettings::text)] = {};
    char last_info_scroll_text_[224] = {};
    char last_info_title_scroll_text_[48] = {};

    void Clear();
    void SetPixel(int x, int y);
    void DrawWifiBars(int x, int y, int rssi);
    void DrawMark(oled_clock_font::Mark mark, int x, int y, int scale);
    void DrawGlyph(const oled_clock_font::Glyph& glyph, int x, int y, int scale);
    void DrawText(const char* text, int x, int y, int scale);
    void DrawTextWithSpacing(const char* text, int x, int y, int scale, int spacing);
    void DrawCenteredText(const char* text, int y, int scale);
    int TextWidth(const char* text, int scale) const;
    int TextWidthWithSpacing(const char* text, int scale, int spacing) const;
    int TextHeight(const char* text, int scale) const;
    int FontTextWidth(const char* text, const lv_font_t* font) const;
    void DrawFontText(const char* text, int x, int y, const lv_font_t* font);
    void DrawCenteredFontText(const char* text, int y, const lv_font_t* font);
    int ChooseScale(const char* text, int max_scale) const;
    void DrawBoot(const char* title, const char* network_line);
    void DrawClock(time_t now);
    void DrawStatus(const char* line_1, const char* line_2, time_t now, int wifi_rssi);
    void DrawMarquee(const OledDisplaySettings& settings);
};

}  // namespace kynangso

#endif  // KYNANGSO_ROBOT_OLED_DISPLAY_CONTROLLER_H_
