#include "display/tft/kynangso_robot_display.h"
#include "application.h"

#include "assets/lang_config.h"
#include "features/payment/payment_qr_bitmap.h"
#include "lvgl_theme.h"

#include <esp_log.h>
#include <esp_random.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <initializer_list>

LV_FONT_DECLARE(robot_time_font_14);

namespace {
constexpr uint32_t kStoryContinuationTimeoutMs = 90000;
constexpr uint32_t kMarketBulletinMinimumTileMs = 7000;
constexpr uint32_t kVietlottMinimumDisplayMs = 7000;

bool ContainsAny(const char* text, std::initializer_list<const char*> terms) {
    if (text == nullptr)
        return false;
    for (const char* term : terms) {
        if (term != nullptr && std::strstr(text, term) != nullptr)
            return true;
    }
    return false;
}

bool MarketCategoryMentioned(const std::string& category, const char* text) {
    if (category == "agriculture")
        return ContainsAny(
            text, {"nông sản", "Nông sản", "NÔNG SẢN", "nong san", "Nong san", "cà phê", "Cà phê",
                   "ca phe", "hồ tiêu", "Hồ tiêu", "lúa gạo", "coffee", "pepper"});
    if (category == "gold")
        return ContainsAny(text, {"vàng", "Vàng", "VÀNG", "vang", "gold", "Gold", "GOLD", "SJC",
                                  "sjc", "nhẫn", "Nhẫn", "miếng", "Miếng"});
    if (category == "fuel")
        return ContainsAny(text, {"xăng dầu", "Xăng dầu", "XĂNG DẦU", "xang dau", "xăng", "Xăng",
                                  "xang", "dầu diesel", "diesel", "Diesel", "RON 95", "RON95", "E5",
                                  "fuel", "Fuel", "petrol", "Petrol"});
    if (category == "fx")
        return ContainsAny(
            text, {"tỷ giá", "Tỷ giá", "TỶ GIÁ", "ty gia", "ngoại tệ", "Ngoại tệ", "ngoai te",
                   "USD", "EUR", "JPY", "GBP", "usd", "eur", "jpy", "gbp", "forex", "Forex",
                   "exchange"});
    return false;
}
}  // namespace

void KyNangSoRobotDisplay::ShowOtaProgress(const char* status, int progress) {
    DisplayLockGuard lock(this);
    if (!lock)
        return;
    if (progress < 0 || !status) {
        if (ota_overlay_)
            lv_obj_add_flag(ota_overlay_, LV_OBJ_FLAG_HIDDEN);
        if (random_list_active_)
            ApplyUiMode();
        return;
    }
    if (!ota_overlay_) {
        ota_overlay_ = lv_obj_create(lv_display_get_layer_top(display_));
        lv_obj_set_size(ota_overlay_, LV_PCT(100), LV_PCT(100));
        lv_obj_set_style_bg_color(ota_overlay_, lv_color_hex(0x101827), 0);
        lv_obj_set_style_bg_opa(ota_overlay_, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(ota_overlay_, 0, 0);
        lv_obj_set_style_radius(ota_overlay_, 0, 0);
        lv_obj_remove_flag(ota_overlay_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_text_font(ota_overlay_, &robot_time_font_14, 0);
        lv_obj_set_style_text_color(ota_overlay_, lv_color_white(), 0);
        auto* title = lv_label_create(ota_overlay_);
        lv_label_set_text(title, "CẬP NHẬT FIRMWARE");
        lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 36);
        ota_label_ = lv_label_create(ota_overlay_);
        lv_obj_set_width(ota_label_, LV_PCT(100));
        lv_obj_set_style_text_align(ota_label_, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(ota_label_, LV_ALIGN_CENTER, 0, -4);
        ota_progress_ = lv_bar_create(ota_overlay_);
        lv_obj_set_size(ota_progress_, LV_PCT(88), 12);
        lv_obj_align(ota_progress_, LV_ALIGN_BOTTOM_MID, 0, -40);
        lv_obj_set_style_bg_color(ota_progress_, lv_color_hex(0x0abde3), LV_PART_INDICATOR);
    }
    lv_obj_remove_flag(ota_overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(ota_overlay_);
    lv_label_set_text_fmt(ota_label_, "%s\n%d%%", status, std::clamp(progress, 0, 100));
    lv_bar_set_value(ota_progress_, std::clamp(progress, 0, 100), LV_ANIM_OFF);
    if (random_list_active_)
        ApplyUiMode();
}

KyNangSoRobotDisplay::KyNangSoRobotDisplay(esp_lcd_panel_io_handle_t panel_io,
                                           esp_lcd_panel_handle_t panel, int width, int height,
                                           int offset_x, int offset_y, bool mirror_x, bool mirror_y,
                                           bool swap_xy)
    : SpiLcdDisplay(panel_io, panel, width, height, offset_x, offset_y, mirror_x, mirror_y,
                    swap_xy) {
    bluetooth_touch_enabled_ = kynangso::RobotSettings().LoadExtensions().touch;
}

KyNangSoRobotDisplay::~KyNangSoRobotDisplay() {
    if (bluetooth_overlay_)
        lv_obj_delete(bluetooth_overlay_);
    if (traffic_camera_selection_overlay_)
        lv_obj_delete(traffic_camera_selection_overlay_);
    if (live_tv_overlay_)
        lv_obj_delete(live_tv_overlay_);
    if (ota_overlay_)
        lv_obj_delete(ota_overlay_);
    if (display_ != nullptr)
        lv_display_remove_event_cb_with_user_data(display_, LiveTvRefreshReady, this);
    name_wheel_view_.reset();
    time_view_.reset();
    info_shuttle_view_.reset();
    if (face_preview_timer_ != nullptr)
        lv_timer_delete(face_preview_timer_);
    if (daily_briefing_timer_ != nullptr)
        lv_timer_delete(daily_briefing_timer_);
    if (info_shuttle_timer_ != nullptr) {
        lv_timer_delete(info_shuttle_timer_);
        info_shuttle_timer_ = nullptr;
    }
    if (info_shuttle_notification_timer_ != nullptr) {
        lv_timer_delete(info_shuttle_notification_timer_);
        info_shuttle_notification_timer_ = nullptr;
    }
    if (payment_qr_timer_ != nullptr) {
        lv_timer_delete(payment_qr_timer_);
        payment_qr_timer_ = nullptr;
    }
    if (lunar_calendar_timer_ != nullptr) {
        lv_timer_delete(lunar_calendar_timer_);
        lunar_calendar_timer_ = nullptr;
    }
    if (cultural_reading_timer_ != nullptr) {
        lv_timer_delete(cultural_reading_timer_);
        cultural_reading_timer_ = nullptr;
    }
    if (story_timer_ != nullptr) {
        lv_timer_delete(story_timer_);
        story_timer_ = nullptr;
    }
    if (random_list_timer_ != nullptr) {
        lv_timer_delete(random_list_timer_);
        random_list_timer_ = nullptr;
    }
    random_list_view_.reset();
    if (market_bulletin_timer_ != nullptr) {
        lv_timer_delete(market_bulletin_timer_);
        market_bulletin_timer_ = nullptr;
    }
    if (lottery_draw_timer_ != nullptr) {
        lv_timer_delete(lottery_draw_timer_);
        lottery_draw_timer_ = nullptr;
    }
    market_bulletin_view_.reset();
    lottery_draw_view_.reset();
    lunar_calendar_view_.reset();
    cultural_reading_view_.reset();
    story_view_.reset();
    if (sd_image_timer_ != nullptr) {
        lv_timer_delete(sd_image_timer_);
        sd_image_timer_ = nullptr;
    }
    sd_image_.reset();
    if (sd_image_overlay_ != nullptr) {
        lv_obj_delete(sd_image_overlay_);
        sd_image_overlay_ = nullptr;
        sd_image_view_ = nullptr;
    }
    if (boot_console_timer_ != nullptr) {
        lv_timer_delete(boot_console_timer_);
        boot_console_timer_ = nullptr;
    }
    if (payment_qr_overlay_ != nullptr) {
        lv_obj_delete(payment_qr_overlay_);
        payment_qr_overlay_ = nullptr;
    }
    if (audio_visualizer_ != nullptr) {
        lv_obj_delete(audio_visualizer_);
        audio_visualizer_ = nullptr;
    }
    robot_eyes_.reset();
    screen_layout_.reset();
    if (boot_console_ != nullptr) {
        lv_obj_delete(boot_console_);
        boot_console_ = nullptr;
        boot_console_label_ = nullptr;
    }
}

void KyNangSoRobotDisplay::SetupUI() {
    DisplayLockGuard lock(this);
    if (!lock || robot_eyes_ != nullptr) {
        return;
    }

    SpiLcdDisplay::SetupUI();
    if (!setup_ui_called_) {
        return;
    }

    screen_layout_ = std::make_unique<kynangso::RobotScreenLayout>(
        lv_screen_active(), width_, height_,
        static_cast<LvglTheme*>(current_theme_)->text_font()->font());
    screen_layout_->SetBackgroundColor(face_theme_.background);
    screen_layout_->SetHideSubtitle(hide_subtitle_);
    robot_eyes_ = std::make_unique<RobotEyesView>(screen_layout_->FaceRegion(), width_,
                                                  screen_layout_->FaceHeight());
    robot_eyes_->SetTheme(face_theme_);
    robot_eyes_->SetVisible(face_config_.eyes);
    robot_eyes_->SetAnimation(face_config_.animation);
    robot_eyes_->SetEmotion(kynangso::kFaceEmotions[face_config_.idle_emotion]);
    current_face_expression_ = kynangso::kFaceEmotions[face_config_.idle_emotion];
    spectrum_ = std::make_unique<kynangso::RobotSpectrum>();
    HideLegacyEmoji();

    // Keep the QR above robot eyes, notifications, and chat UI refreshes.
    payment_qr_overlay_ = lv_obj_create(lv_layer_top());
    lv_obj_set_size(payment_qr_overlay_, width_, height_);
    lv_obj_center(payment_qr_overlay_);
    lv_obj_set_style_bg_color(payment_qr_overlay_, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(payment_qr_overlay_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(payment_qr_overlay_, 0, 0);
    lv_obj_set_style_radius(payment_qr_overlay_, 0, 0);
    lv_obj_set_style_pad_all(payment_qr_overlay_, 0, 0);
    lv_obj_clear_flag(payment_qr_overlay_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(payment_qr_overlay_, DrawPaymentQr, LV_EVENT_DRAW_MAIN, this);
    lv_obj_add_flag(payment_qr_overlay_, LV_OBJ_FLAG_HIDDEN);
    payment_qr_caption_ = lv_label_create(payment_qr_overlay_);
    lv_obj_set_width(payment_qr_caption_, width_ - 16);
    lv_obj_set_height(payment_qr_caption_, 24);
    lv_obj_align(payment_qr_caption_, LV_ALIGN_BOTTOM_MID, 0, -3);
    lv_obj_set_style_text_align(payment_qr_caption_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(payment_qr_caption_, lv_color_black(), 0);
    lv_obj_set_style_text_font(payment_qr_caption_,
                               static_cast<LvglTheme*>(current_theme_)->text_font()->font(), 0);
    lv_label_set_long_mode(payment_qr_caption_, LV_LABEL_LONG_DOT);
    lv_label_set_text(payment_qr_caption_, "");

    audio_visualizer_ = lv_obj_create(lv_layer_top());
    lv_obj_set_size(audio_visualizer_, width_, height_);
    lv_obj_center(audio_visualizer_);
    lv_obj_set_style_bg_color(audio_visualizer_, lv_color_hex(0x07111F), 0);
    lv_obj_set_style_bg_opa(audio_visualizer_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(audio_visualizer_, 0, 0);
    lv_obj_set_style_radius(audio_visualizer_, 0, 0);
    lv_obj_set_style_pad_all(audio_visualizer_, 0, 0);
    lv_obj_clear_flag(audio_visualizer_, LV_OBJ_FLAG_SCROLLABLE);

    constexpr int kBarGap = 4;
    // Keep the spectrum in the gap below playback time and just above the lyrics.
    const int bar_bottom = height_ / 2 + 8;
    constexpr uint32_t kBarColors[] = {
        0x7C3AED, 0x6366F1, 0x3B82F6, 0x06B6D4, 0x14B8A6, 0x22C55E,
        0x84CC16, 0xEAB308, 0xF59E0B, 0xF97316, 0xEF4444, 0xEC4899,
    };
    const int bar_count = static_cast<int>(audio_visualizer_bars_.size());
    const int bar_width = std::max(4, (width_ - kBarGap * (bar_count + 1)) / bar_count);
    for (size_t index = 0; index < audio_visualizer_bars_.size(); ++index) {
        auto* bar = lv_obj_create(audio_visualizer_);
        audio_visualizer_bars_[index] = bar;
        lv_obj_set_size(bar, bar_width, 4);
        lv_obj_set_style_bg_color(bar, lv_color_hex(kBarColors[index]), 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(bar, 0, 0);
        lv_obj_set_style_radius(bar, 3, 0);
        lv_obj_align(bar, LV_ALIGN_BOTTOM_LEFT, kBarGap + index * (bar_width + kBarGap),
                     -bar_bottom);
    }

    music_title_ = lv_label_create(audio_visualizer_);
    music_artist_ = lv_label_create(audio_visualizer_);
    music_progress_bar_ = lv_bar_create(audio_visualizer_);
    music_progress_time_ = lv_label_create(audio_visualizer_);
    music_previous_lyric_ = lv_label_create(audio_visualizer_);
    music_lyric_ = lv_label_create(audio_visualizer_);
    lv_obj_set_size(music_progress_bar_, std::max(1, width_ - 48), 6);
    lv_obj_set_pos(music_progress_bar_, 24, 60);
    lv_bar_set_range(music_progress_bar_, 0, 1000);
    lv_obj_set_style_bg_color(music_progress_bar_, lv_color_hex(0x243247), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(music_progress_bar_, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(music_progress_bar_, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(music_progress_bar_, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(music_progress_bar_, lv_color_hex(0x34D399), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(music_progress_bar_, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(music_progress_bar_, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    auto* theme = static_cast<LvglTheme*>(current_theme_);
    const auto* text_font = theme->text_font()->font();
    for (auto* label : {music_title_, music_artist_, music_progress_time_, music_previous_lyric_,
                        music_lyric_, payment_qr_caption_}) {
        lv_obj_set_width(label, width_ - 20);
        lv_obj_set_style_text_font(label, text_font, 0);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(label, 2, 0);
    }
    lv_obj_set_pos(music_title_, 10, 8);
    lv_obj_set_height(music_title_, 26);
    lv_label_set_long_mode(music_title_, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_color(music_title_, lv_color_hex(0xC4B5FD), 0);
    lv_obj_set_pos(music_artist_, 10, 34);
    lv_obj_set_height(music_artist_, 20);
    lv_label_set_long_mode(music_artist_, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_color(music_artist_, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_pos(music_progress_time_, 10, 70);
    lv_obj_set_height(music_progress_time_, 20);
    lv_obj_set_style_text_color(music_progress_time_, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_pos(music_previous_lyric_, 10, height_ / 2 + 14);
    lv_obj_set_height(music_previous_lyric_, 32);
    lv_label_set_long_mode(music_previous_lyric_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_color(music_previous_lyric_, lv_color_hex(0x71849E), 0);
    lv_obj_set_pos(music_lyric_, 10, height_ / 2 + 52);
    lv_obj_set_height(music_lyric_, height_ / 2 - 58);
    lv_label_set_long_mode(music_lyric_, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(music_lyric_, lv_color_hex(0xEAF2FF), 0);
    RenderMusicInfo();

    lv_obj_add_flag(audio_visualizer_, LV_OBJ_FLAG_HIDDEN);

    sd_image_overlay_ = lv_obj_create(lv_layer_top());
    lv_obj_set_size(sd_image_overlay_, width_, height_);
    lv_obj_center(sd_image_overlay_);
    lv_obj_set_style_bg_color(sd_image_overlay_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(sd_image_overlay_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(sd_image_overlay_, 0, 0);
    lv_obj_set_style_radius(sd_image_overlay_, 0, 0);
    lv_obj_set_style_pad_all(sd_image_overlay_, 0, 0);
    lv_obj_clear_flag(sd_image_overlay_, LV_OBJ_FLAG_SCROLLABLE);
    sd_image_view_ = lv_image_create(sd_image_overlay_);
    lv_obj_center(sd_image_view_);
    lv_obj_add_flag(sd_image_overlay_, LV_OBJ_FLAG_HIDDEN);

    live_tv_overlay_ = lv_obj_create(lv_layer_top());
    lv_obj_set_size(live_tv_overlay_, width_, height_);
    lv_obj_center(live_tv_overlay_);
    lv_obj_set_style_bg_color(live_tv_overlay_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(live_tv_overlay_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(live_tv_overlay_, 0, 0);
    lv_obj_set_style_radius(live_tv_overlay_, 0, 0);
    lv_obj_set_style_pad_all(live_tv_overlay_, 0, 0);
    lv_obj_clear_flag(live_tv_overlay_, LV_OBJ_FLAG_SCROLLABLE);
    live_tv_image_view_ = lv_image_create(live_tv_overlay_);
    lv_obj_center(live_tv_image_view_);
    lv_display_add_event_cb(display_, LiveTvRefreshReady, LV_EVENT_REFR_READY, this);
    live_tv_title_ = lv_label_create(live_tv_overlay_);
    // lv_layer_top does not inherit the screen's Vietnamese-capable font.
    lv_obj_set_style_text_font(live_tv_title_, text_font, 0);
    lv_obj_set_width(live_tv_title_, width_ * 2 / 3);
    lv_obj_align(live_tv_title_, LV_ALIGN_TOP_RIGHT, -6, 5);
    lv_label_set_long_mode(live_tv_title_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(live_tv_title_, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_color(live_tv_title_, lv_color_white(), 0);
    lv_obj_set_style_bg_color(live_tv_title_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(live_tv_title_, LV_OPA_70, 0);
    lv_obj_set_style_pad_hor(live_tv_title_, 4, 0);
    lv_obj_add_flag(live_tv_overlay_, LV_OBJ_FLAG_HIDDEN);

    traffic_camera_selection_overlay_ = lv_obj_create(lv_layer_top());
    lv_obj_set_size(traffic_camera_selection_overlay_, width_, height_);
    lv_obj_center(traffic_camera_selection_overlay_);
    lv_obj_set_style_bg_color(traffic_camera_selection_overlay_, lv_color_hex(0x071323), 0);
    lv_obj_set_style_bg_opa(traffic_camera_selection_overlay_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(traffic_camera_selection_overlay_, 0, 0);
    lv_obj_set_style_pad_all(traffic_camera_selection_overlay_, 7, 0);
    lv_obj_clear_flag(traffic_camera_selection_overlay_, LV_OBJ_FLAG_SCROLLABLE);

    traffic_camera_selection_title_ = lv_label_create(traffic_camera_selection_overlay_);
    lv_obj_set_style_text_font(traffic_camera_selection_title_, text_font, 0);
    lv_obj_set_style_text_color(traffic_camera_selection_title_, lv_color_hex(0xEAF2FF), 0);
    lv_label_set_text(traffic_camera_selection_title_, "Chọn camera giao thông");
    lv_obj_set_pos(traffic_camera_selection_title_, 5, 1);
    lv_obj_set_size(traffic_camera_selection_title_, width_ - 65, 22);
    lv_label_set_long_mode(traffic_camera_selection_title_, LV_LABEL_LONG_DOT);

    traffic_camera_selection_count_ = lv_label_create(traffic_camera_selection_overlay_);
    lv_obj_set_style_text_font(traffic_camera_selection_count_, text_font, 0);
    lv_obj_set_style_text_color(traffic_camera_selection_count_, lv_color_hex(0x36D6C3), 0);
    lv_obj_set_style_text_align(traffic_camera_selection_count_, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(traffic_camera_selection_count_, width_ - 52, 2);
    lv_obj_set_size(traffic_camera_selection_count_, 37, 20);

    constexpr int kSelectionListTop = 26;
    constexpr int kSelectionHintReserve = 27;
    constexpr int kSelectionRowGap = 3;
    const int selection_list_height =
        std::max(0, height_ - kSelectionListTop - kSelectionHintReserve);
    traffic_camera_visible_rows_ = std::clamp<size_t>(
        static_cast<size_t>((selection_list_height + kSelectionRowGap) / (40 + kSelectionRowGap)),
        1, traffic_camera_selection_rows_.size());
    const int selection_row_height =
        std::max(24, (selection_list_height -
                      static_cast<int>(traffic_camera_visible_rows_ - 1) * kSelectionRowGap) /
                         static_cast<int>(traffic_camera_visible_rows_));
    const int selection_name_height = selection_row_height / 2;
    for (size_t index = 0; index < traffic_camera_selection_rows_.size(); ++index) {
        auto* row = lv_obj_create(traffic_camera_selection_overlay_);
        traffic_camera_selection_rows_[index] = row;
        lv_obj_set_size(row, width_ - 14, selection_row_height);
        lv_obj_set_pos(row, 0,
                       kSelectionListTop +
                           static_cast<int>(index) * (selection_row_height + kSelectionRowGap));
        lv_obj_set_style_radius(row, 5, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x263B57), 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(0x101F33), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_all(row, 2, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        auto* name = lv_label_create(row);
        traffic_camera_selection_names_[index] = name;
        lv_obj_set_style_text_font(name, text_font, 0);
        lv_obj_set_style_text_color(name, lv_color_hex(0xF4F7FF), 0);
        lv_obj_set_pos(name, 2, 0);
        lv_obj_set_size(name, width_ - 28, selection_name_height);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        auto* location = lv_label_create(row);
        traffic_camera_selection_locations_[index] = location;
        lv_obj_set_style_text_font(location, text_font, 0);
        lv_obj_set_style_text_color(location, lv_color_hex(0x9CB1CC), 0);
        lv_obj_set_pos(location, 2, selection_name_height - 1);
        lv_obj_set_size(location, width_ - 28, selection_row_height - selection_name_height);
        lv_label_set_long_mode(location, LV_LABEL_LONG_DOT);
        lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
    }

    traffic_camera_selection_hint_ = lv_label_create(traffic_camera_selection_overlay_);
    lv_obj_set_style_text_font(traffic_camera_selection_hint_, text_font, 0);
    lv_obj_set_style_text_color(traffic_camera_selection_hint_, lv_color_hex(0x36D6C3), 0);
    lv_obj_set_style_text_align(traffic_camera_selection_hint_, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(traffic_camera_selection_hint_, "Chạm: cuộn  ·  đôi: chọn  ·  giữ: hủy");
    lv_obj_set_pos(traffic_camera_selection_hint_, 3, height_ - 24);
    lv_obj_set_size(traffic_camera_selection_hint_, width_ - 14, 18);
    lv_label_set_long_mode(traffic_camera_selection_hint_, LV_LABEL_LONG_DOT);
    lv_obj_add_flag(traffic_camera_selection_overlay_, LV_OBJ_FLAG_HIDDEN);

    info_shuttle_view_ = std::make_unique<kynangso::RobotInfoShuttleView>(
        width_, height_, text_font, info_shuttle_config_.calendar_theme,
        info_shuttle_config_.color_theme);
    info_shuttle_timer_ =
        lv_timer_create(OnInfoShuttleTimer, info_shuttle_config_.interval_seconds * 1000, this);
    if (info_shuttle_timer_ != nullptr)
        lv_timer_ready(info_shuttle_timer_);
    name_wheel_view_ = std::make_unique<kynangso::RobotNameWheelView>(
        width_, height_, text_font, [this]() { NameWheelFinished(); });
    random_list_view_ = std::make_unique<kynangso::RobotRandomListView>(width_, height_, text_font);
    lunar_calendar_view_ =
        std::make_unique<kynangso::RobotLunarCalendarView>(width_, height_, text_font);
    cultural_reading_view_ =
        std::make_unique<kynangso::RobotCulturalReadingView>(width_, height_, text_font);
    story_view_ = std::make_unique<kynangso::RobotStoryView>(width_, height_, text_font);
    market_bulletin_view_ =
        std::make_unique<kynangso::RobotMarketBulletinView>(width_, height_, text_font);
    market_bulletin_timer_ =
        lv_timer_create(OnMarketBulletinTimer, kMarketBulletinMinimumTileMs, this);
    if (market_bulletin_timer_ != nullptr)
        lv_timer_pause(market_bulletin_timer_);
    lottery_draw_view_ = std::make_unique<kynangso::RobotLotteryDrawView>(
        width_, height_, text_font, [this]() { LotteryDrawFinished(); });
    lottery_draw_timer_ = lv_timer_create(OnLotteryDrawTimer, kVietlottMinimumDisplayMs, this);
    if (lottery_draw_timer_ != nullptr)
        lv_timer_pause(lottery_draw_timer_);
    ApplyUiMode();
}

KyNangSoRobotDisplay::UiMode KyNangSoRobotDisplay::GetBaseUiMode() const {
    if (boot_state_ == BootState::Finished && time_alert_)
        return UiMode::Time;
    if (payment_qr_active_) {
        return UiMode::PaymentQr;
    }
    if (boot_state_ == BootState::Active) {
        return UiMode::BootConsole;
    }
    if (boot_state_ == BootState::Finished && time_visible_ && time_alert_)
        return UiMode::Time;
    if (bluetooth_active_ && boot_state_ == BootState::Finished)
        return UiMode::Bluetooth;
    if (traffic_camera_selection_active_)
        return UiMode::TrafficCameraSelection;
    if (live_tv_active_)
        return UiMode::LiveTv;
    if (boot_state_ == BootState::Finished && time_visible_)
        return UiMode::Time;
    // Keep the player visible for the whole media session. Audio output can
    // briefly drain between stream frames; that is not the end of playback.
    if (boot_state_ == BootState::Finished &&
        (audio_playback_active_ || music_session_.IsActive())) {
        return UiMode::AudioVisualizer;
    }
    if (boot_state_ == BootState::Finished && name_wheel_view_ && name_wheel_view_->IsActive()) {
        return UiMode::NameWheel;
    }
    if (sd_image_active_) {
        return UiMode::SdImage;
    }
    if (random_list_active_)
        return UiMode::RandomList;
    return UiMode::NormalFace;
}

KyNangSoRobotDisplay::UiMode KyNangSoRobotDisplay::GetUiMode() const {
    const UiMode base_mode = GetBaseUiMode();
    const bool can_use_content_overlay =
        base_mode == UiMode::NormalFace || base_mode == UiMode::RandomList ||
        (base_mode == UiMode::Time && !time_alert_) ||
        (base_mode == UiMode::AudioVisualizer &&
         (market_bulletin_speaking_ ||
          (lottery_draw_active_ && lottery_draw_hold_enabled_ && lottery_draw_speaking_)));
    if (can_use_content_overlay && lottery_draw_active_)
        return UiMode::LotteryDraw;
    if (can_use_content_overlay && market_bulletin_active_)
        return UiMode::MarketBulletin;
    if ((base_mode == UiMode::NormalFace || base_mode == UiMode::AudioVisualizer) &&
        story_active_ && !music_session_.IsActive())
        return UiMode::Story;
    if ((base_mode == UiMode::NormalFace || base_mode == UiMode::RandomList) &&
        lunar_calendar_active_)
        return UiMode::LunarCalendar;
    if (can_use_content_overlay && cultural_reading_active_)
        return UiMode::CulturalReading;
    if (CanPresentDailyBriefing(base_mode) && daily_briefing_rendered_stage_ != 0)
        return UiMode::InfoShuttle;
    if (base_mode == UiMode::NormalFace && info_shuttle_active_)
        return UiMode::InfoShuttle;
    return base_mode;
}

bool KyNangSoRobotDisplay::CanPresentInfoShuttle(UiMode base_mode) const {
    return daily_briefing_stage_ == 0 && info_shuttle_config_.enabled &&
           boot_state_ == BootState::Finished && base_mode == UiMode::NormalFace &&
           !market_bulletin_active_ && !lottery_draw_active_ && !lunar_calendar_active_ &&
           !cultural_reading_active_ && !random_list_active_ && !conversation_active_ &&
           (screen_layout_ == nullptr || !screen_layout_->HasLearning()) &&
           face_preview_timer_ == nullptr && !exploring_.load() && info_shuttle_view_ != nullptr &&
           screen_layout_ != nullptr && screen_layout_->CanShowInfoShuttle() &&
           (notification_label_ == nullptr ||
            lv_obj_has_flag(notification_label_, LV_OBJ_FLAG_HIDDEN));
}

void KyNangSoRobotDisplay::ApplyUiMode() {
    const UiMode base_mode = GetBaseUiMode();
    if (lunar_calendar_active_ && base_mode != UiMode::NormalFace &&
        base_mode != UiMode::RandomList)
        HideLunarCalendar();
    const bool can_present_shuttle = CanPresentInfoShuttle(base_mode);
    if (!can_present_shuttle) {
        info_shuttle_active_ = false;
        if (info_shuttle_timer_ != nullptr && !info_shuttle_timer_paused_) {
            lv_timer_pause(info_shuttle_timer_);
            info_shuttle_timer_paused_ = true;
        }
        if (daily_briefing_stage_ != 0 && !CanPresentDailyBriefing(base_mode))
            daily_briefing_rendered_stage_ = 0;
    } else if (info_shuttle_timer_ != nullptr && info_shuttle_timer_paused_) {
        lv_timer_resume(info_shuttle_timer_);
        lv_timer_ready(info_shuttle_timer_);
        info_shuttle_timer_paused_ = false;
    }

    const UiMode mode = GetUiMode();
    const bool random_list_visible =
        mode == UiMode::RandomList &&
        (ota_overlay_ == nullptr || lv_obj_has_flag(ota_overlay_, LV_OBJ_FLAG_HIDDEN));
    if (market_bulletin_active_ && market_bulletin_timer_ != nullptr) {
        if (mode == UiMode::MarketBulletin && market_bulletin_timer_paused_) {
            const uint32_t period = std::max<uint32_t>(market_bulletin_remaining_ms_, 1);
            lv_timer_set_period(market_bulletin_timer_, period);
            lv_timer_reset(market_bulletin_timer_);
            market_bulletin_started_at_ = lv_tick_get();
            lv_timer_resume(market_bulletin_timer_);
            market_bulletin_timer_paused_ = false;
        } else if (mode != UiMode::MarketBulletin && !market_bulletin_timer_paused_) {
            const uint32_t elapsed = lv_tick_elaps(market_bulletin_started_at_);
            market_bulletin_remaining_ms_ = elapsed >= market_bulletin_remaining_ms_
                                                ? 1
                                                : market_bulletin_remaining_ms_ - elapsed;
            lv_timer_pause(market_bulletin_timer_);
            market_bulletin_timer_paused_ = true;
        }
    }
    if (lottery_draw_active_ && lottery_draw_hold_enabled_ && lottery_draw_timer_ != nullptr) {
        if (mode == UiMode::LotteryDraw && lottery_draw_timer_paused_) {
            const uint32_t period = std::max<uint32_t>(lottery_draw_remaining_ms_, 1);
            lv_timer_set_period(lottery_draw_timer_, period);
            lv_timer_reset(lottery_draw_timer_);
            lottery_draw_started_at_ = lv_tick_get();
            lv_timer_resume(lottery_draw_timer_);
            lottery_draw_timer_paused_ = false;
        } else if (mode != UiMode::LotteryDraw && !lottery_draw_timer_paused_) {
            const uint32_t elapsed = lv_tick_elaps(lottery_draw_started_at_);
            lottery_draw_remaining_ms_ =
                elapsed >= lottery_draw_remaining_ms_ ? 0 : lottery_draw_remaining_ms_ - elapsed;
            lv_timer_pause(lottery_draw_timer_);
            lottery_draw_timer_paused_ = true;
        }
    }
    if (random_list_active_ && random_list_timer_ != nullptr) {
        if (random_list_visible && random_list_timer_paused_) {
            const uint32_t period = std::max<uint32_t>(random_list_remaining_ms_, 1);
            lv_timer_set_period(random_list_timer_, period);
            lv_timer_reset(random_list_timer_);
            random_list_started_at_ = lv_tick_get();
            lv_timer_resume(random_list_timer_);
            random_list_timer_paused_ = false;
        } else if (!random_list_visible && !random_list_timer_paused_) {
            const uint32_t elapsed = lv_tick_elaps(random_list_started_at_);
            random_list_remaining_ms_ =
                elapsed >= random_list_remaining_ms_ ? 1 : random_list_remaining_ms_ - elapsed;
            lv_timer_pause(random_list_timer_);
            random_list_timer_paused_ = true;
        }
    }
    const auto set_visible = [](lv_obj_t* object, bool visible) {
        if (object == nullptr) {
            return;
        }
        if (visible) {
            lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(object);
        } else {
            lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
        }
    };

    const bool face_shuttle = mode == UiMode::InfoShuttle && daily_briefing_stage_ == 0 &&
                              info_shuttle_card_ == InfoShuttleCard::Face;
    if (screen_layout_ != nullptr) {
        screen_layout_->SetInfoRegionVisible(!face_shuttle);
        screen_layout_->SetVisible(mode == UiMode::NormalFace || face_shuttle);
    }
    if (robot_eyes_ != nullptr) {
        robot_eyes_->SetAnimation(face_config_.animation &&
                                  (mode == UiMode::NormalFace || face_shuttle));
    }
    set_visible(boot_console_, mode == UiMode::BootConsole);
    set_visible(audio_visualizer_, mode == UiMode::AudioVisualizer);
    if (lunar_calendar_view_ != nullptr)
        lunar_calendar_view_->SetVisible(mode == UiMode::LunarCalendar);
    if (cultural_reading_view_ != nullptr)
        cultural_reading_view_->SetVisible(mode == UiMode::CulturalReading);
    if (story_view_ != nullptr)
        story_view_->SetVisible(mode == UiMode::Story);
    if (market_bulletin_view_ != nullptr)
        market_bulletin_view_->SetVisible(mode == UiMode::MarketBulletin);
    if (lottery_draw_view_ != nullptr)
        lottery_draw_view_->SetVisible(mode == UiMode::LotteryDraw);
    if (name_wheel_view_)
        name_wheel_view_->SetVisible(mode == UiMode::NameWheel);
    if (random_list_view_ != nullptr)
        random_list_view_->SetVisible(random_list_visible);
    set_visible(sd_image_overlay_, mode == UiMode::SdImage);
    set_visible(live_tv_overlay_, mode == UiMode::LiveTv);
    set_visible(traffic_camera_selection_overlay_, mode == UiMode::TrafficCameraSelection);
    set_visible(payment_qr_overlay_, mode == UiMode::PaymentQr);
    set_visible(bluetooth_overlay_, mode == UiMode::Bluetooth);
    if (time_view_)
        time_view_->SetVisible(mode == UiMode::Time);
    if (info_shuttle_view_ != nullptr)
        info_shuttle_view_->SetVisible(mode == UiMode::InfoShuttle);
    HideLegacyEmoji();
    if (ota_overlay_ && !lv_obj_has_flag(ota_overlay_, LV_OBJ_FLAG_HIDDEN))
        lv_obj_move_foreground(ota_overlay_);
}

void KyNangSoRobotDisplay::SetLiveTvActive(bool active, const std::string& title) {
    DisplayLockGuard lock(this);
    if (!lock || live_tv_overlay_ == nullptr || live_tv_image_view_ == nullptr)
        return;
    live_tv_active_ = active;
    traffic_camera_active_ = false;
    if (active) {
        live_tv_refresh_count_.store(0);
        live_tv_frame_sequence_ = 0;
        live_tv_refreshed_sequence_ = 0;
        live_tv_frame_.reset();
        lv_image_set_src(live_tv_image_view_, nullptr);
        live_tv_title_text_ = title;
        lv_label_set_text(live_tv_title_, title.c_str());
        lv_obj_remove_flag(live_tv_title_, LV_OBJ_FLAG_HIDDEN);
    } else {
        live_tv_title_text_.clear();
        lv_image_set_src(live_tv_image_view_, nullptr);
        live_tv_frame_.reset();
        lv_label_set_text(live_tv_title_, "");
        lv_obj_add_flag(live_tv_title_, LV_OBJ_FLAG_HIDDEN);
    }
    ApplyUiMode();
}

void KyNangSoRobotDisplay::SetTrafficCameraActive(bool active, const std::string& title) {
    DisplayLockGuard lock(this);
    if (!lock || live_tv_overlay_ == nullptr || live_tv_image_view_ == nullptr)
        return;
    live_tv_active_ = active;
    traffic_camera_active_ = active;
    if (active) {
        live_tv_refresh_count_.store(0);
        live_tv_frame_sequence_ = 0;
        live_tv_refreshed_sequence_ = 0;
        live_tv_frame_.reset();
        lv_image_set_src(live_tv_image_view_, nullptr);
        live_tv_title_text_ = title;
        lv_label_set_text(live_tv_title_, title.c_str());
        lv_obj_add_flag(live_tv_title_, LV_OBJ_FLAG_HIDDEN);
    } else {
        live_tv_title_text_.clear();
        lv_image_set_src(live_tv_image_view_, nullptr);
        live_tv_frame_.reset();
        lv_label_set_text(live_tv_title_, "");
        lv_obj_add_flag(live_tv_title_, LV_OBJ_FLAG_HIDDEN);
    }
    ApplyUiMode();
}

void KyNangSoRobotDisplay::SetLiveTvInterruptedCallback(std::function<void(bool)> callback) {
    DisplayLockGuard lock(this);
    if (lock)
        live_tv_interrupted_callback_ = std::move(callback);
}

void KyNangSoRobotDisplay::SetTrafficCameraInterruptedCallback(std::function<void()> callback) {
    DisplayLockGuard lock(this);
    if (lock)
        traffic_camera_interrupted_callback_ = std::move(callback);
}

bool KyNangSoRobotDisplay::CanStartLiveTv() {
    DisplayLockGuard lock(this);
    return lock && live_tv_overlay_ && boot_state_ == BootState::Finished && !time_alert_ &&
           !live_tv_active_ && !traffic_camera_selection_active_;
}

bool KyNangSoRobotDisplay::CanStartTrafficCamera() {
    DisplayLockGuard lock(this);
    return lock && live_tv_overlay_ && boot_state_ == BootState::Finished && !time_alert_ &&
           !live_tv_active_ && !bluetooth_active_ && !payment_qr_active_ && !time_visible_ &&
           !audio_playback_active_ && !music_session_.IsActive() && !sd_image_active_;
}

void KyNangSoRobotDisplay::ShowTrafficCameraSelection(
    const std::vector<std::pair<std::string, std::string>>& choices, size_t selected) {
    DisplayLockGuard lock(this);
    if (!lock || traffic_camera_selection_overlay_ == nullptr || choices.empty() ||
        choices.size() > 10 || live_tv_active_ || bluetooth_active_ || payment_qr_active_ ||
        time_visible_ || time_alert_ || audio_playback_active_ || music_session_.IsActive() ||
        sd_image_active_ || boot_state_ != BootState::Finished)
        return;
    traffic_camera_choices_ = choices;
    traffic_camera_selected_ = std::min(selected, choices.size() - 1);
    traffic_camera_selection_active_ = true;
    RenderTrafficCameraSelection();
    ApplyUiMode();
}

void KyNangSoRobotDisplay::ClearTrafficCameraSelection() {
    DisplayLockGuard lock(this);
    if (!lock)
        return;
    traffic_camera_selection_active_ = false;
    traffic_camera_choices_.clear();
    traffic_camera_selected_ = 0;
    ApplyUiMode();
}

void KyNangSoRobotDisplay::RenderTrafficCameraSelection() {
    if (traffic_camera_choices_.empty() || traffic_camera_selection_title_ == nullptr)
        return;
    const size_t count = traffic_camera_choices_.size();
    const size_t visible = std::min(traffic_camera_visible_rows_, count);
    size_t first = traffic_camera_selected_ >= visible ? traffic_camera_selected_ - visible + 1 : 0;
    first = std::min(first, count - visible);
    lv_label_set_text_fmt(traffic_camera_selection_count_, "%u/%u",
                          static_cast<unsigned>(traffic_camera_selected_ + 1),
                          static_cast<unsigned>(count));
    for (size_t row_index = 0; row_index < traffic_camera_selection_rows_.size(); ++row_index) {
        auto* row = traffic_camera_selection_rows_[row_index];
        const size_t item_index = first + row_index;
        if (row_index >= visible) {
            lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(row, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(row,
                                  item_index == traffic_camera_selected_ ? lv_color_hex(0x164C5B)
                                                                         : lv_color_hex(0x101F33),
                                  0);
        lv_obj_set_style_border_color(row,
                                      item_index == traffic_camera_selected_
                                          ? lv_color_hex(0x36D6C3)
                                          : lv_color_hex(0x263B57),
                                      0);
        lv_label_set_text(traffic_camera_selection_names_[row_index],
                          traffic_camera_choices_[item_index].first.c_str());
        lv_label_set_text(traffic_camera_selection_locations_[row_index],
                          traffic_camera_choices_[item_index].second.c_str());
    }
}

bool KyNangSoRobotDisplay::CanStartNameWheel() {
    DisplayLockGuard lock(this);
    return lock && name_wheel_view_ && boot_state_ == BootState::Finished && !payment_qr_active_ &&
           !bluetooth_active_ && !live_tv_active_ && !time_visible_ && !time_alert_ &&
           !audio_playback_active_ && !music_session_.IsActive() && !sd_image_active_;
}

bool KyNangSoRobotDisplay::CanStartRandomListLocked() const {
    const UiMode base_mode = GetBaseUiMode();
    const bool display_is_available =
        base_mode == UiMode::NormalFace || base_mode == UiMode::RandomList;
    return display_is_available && setup_ui_called_ && random_list_view_ != nullptr &&
           boot_state_ == BootState::Finished && !payment_qr_active_ && !bluetooth_active_ &&
           !live_tv_active_ && !traffic_camera_selection_active_ && !time_visible_ &&
           !time_alert_ && !audio_playback_active_ && !music_session_.IsActive() &&
           !sd_image_active_ && !market_bulletin_active_ && !lottery_draw_active_ &&
           !lunar_calendar_active_ && !cultural_reading_active_ && daily_briefing_stage_ == 0 &&
           face_preview_timer_ == nullptr && !exploring_.load() &&
           (ota_overlay_ == nullptr || lv_obj_has_flag(ota_overlay_, LV_OBJ_FLAG_HIDDEN)) &&
           (notification_label_ == nullptr ||
            lv_obj_has_flag(notification_label_, LV_OBJ_FLAG_HIDDEN));
}

bool KyNangSoRobotDisplay::CanStartRandomList() {
    DisplayLockGuard lock(this);
    return lock && CanStartRandomListLocked();
}

bool KyNangSoRobotDisplay::ShowRandomList(std::vector<std::string> items) {
    DisplayLockGuard lock(this);
    if (!lock || !CanStartRandomListLocked() || !random_list_view_->Show(items))
        return false;

    if (random_list_timer_ != nullptr) {
        lv_timer_delete(random_list_timer_);
        random_list_timer_ = nullptr;
    }
    random_list_remaining_ms_ = 30000;
    random_list_started_at_ = lv_tick_get();
    random_list_timer_paused_ = false;
    random_list_active_ = true;
    random_list_timer_ = lv_timer_create(OnRandomListTimer, random_list_remaining_ms_, this);
    if (random_list_timer_ == nullptr) {
        random_list_active_ = false;
        random_list_remaining_ms_ = 0;
        random_list_view_->SetVisible(false);
        ApplyUiMode();
        return false;
    }
    lv_timer_set_repeat_count(random_list_timer_, 1);
    ApplyUiMode();
    return true;
}

bool KyNangSoRobotDisplay::StartNameWheel(std::vector<std::string> names, std::string winner) {
    DisplayLockGuard lock(this);
    if (!lock || !name_wheel_view_ || boot_state_ != BootState::Finished || payment_qr_active_ ||
        bluetooth_active_ || live_tv_active_ || time_visible_ || time_alert_ ||
        audio_playback_active_ || music_session_.IsActive() || sd_image_active_)
        return false;
    if (!name_wheel_view_->Start(std::move(names), std::move(winner)))
        return false;
    ApplyUiMode();
    return true;
}

void KyNangSoRobotDisplay::NameWheelFinished() { ApplyUiMode(); }

void KyNangSoRobotDisplay::OnRandomListTimer(lv_timer_t* timer) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    if (display == nullptr || display->random_list_timer_ != timer)
        return;

    display->random_list_timer_ = nullptr;
    display->random_list_active_ = false;
    display->random_list_timer_paused_ = false;
    display->random_list_remaining_ms_ = 0;
    display->ApplyUiMode();
    lv_timer_delete(timer);
}

bool KyNangSoRobotDisplay::IsLiveTvVisible() {
    DisplayLockGuard lock(this);
    return lock && GetUiMode() == UiMode::LiveTv;
}

void KyNangSoRobotDisplay::InterruptLiveTv(bool stop_audio) {
    if (!live_tv_active_)
        return;
    const bool was_traffic_camera = traffic_camera_active_;
    traffic_camera_active_ = false;
    live_tv_active_ = false;
    live_tv_title_text_.clear();
    lv_image_set_src(live_tv_image_view_, nullptr);
    live_tv_frame_.reset();
    if (was_traffic_camera && traffic_camera_interrupted_callback_)
        traffic_camera_interrupted_callback_();
    else if (live_tv_interrupted_callback_)
        live_tv_interrupted_callback_(stop_audio);
}

void KyNangSoRobotDisplay::LiveTvRefreshReady(lv_event_t* event) {
    auto* self = static_cast<KyNangSoRobotDisplay*>(lv_event_get_user_data(event));
    if (self->live_tv_active_ && self->GetUiMode() == UiMode::LiveTv &&
        self->live_tv_frame_sequence_ != self->live_tv_refreshed_sequence_) {
        self->live_tv_refreshed_sequence_ = self->live_tv_frame_sequence_;
        self->live_tv_refresh_count_.fetch_add(1);
    }
}

bool KyNangSoRobotDisplay::SetLiveTvFrame(std::unique_ptr<LvglImage> image) {
    DisplayLockGuard lock(this);
    if (!lock || !live_tv_active_ || live_tv_image_view_ == nullptr || !image)
        return false;
    const auto* descriptor = image->image_dsc();
    if (descriptor == nullptr || descriptor->header.w == 0 || descriptor->header.h == 0)
        return false;

    auto previous = std::move(live_tv_frame_);
    live_tv_frame_ = std::move(image);
    lv_image_set_src(live_tv_image_view_, live_tv_frame_->image_dsc());
    const auto scale_x = static_cast<uint32_t>(256 * width_ / descriptor->header.w);
    const auto scale_y = static_cast<uint32_t>(256 * height_ / descriptor->header.h);
    lv_image_set_scale(live_tv_image_view_, std::min(scale_x, scale_y));
    ++live_tv_frame_sequence_;
    lv_obj_invalidate(live_tv_image_view_);
    return true;
}

void KyNangSoRobotDisplay::SetPreviewImage(std::unique_ptr<LvglImage> image) {
    SetPreviewImage(std::move(image), 30000);
}

void KyNangSoRobotDisplay::SetTimeView(const kynangso::TimeView& view) {
    DisplayLockGuard lock(this);
    if (!lock || !setup_ui_called_)
        return;
    if (!view.visible && !time_visible_)
        return;
    if (view.visible && !time_view_) {
        time_view_ = std::make_unique<kynangso::RobotTimeView>(
            width_, height_, static_cast<LvglTheme*>(current_theme_)->text_font()->font());
    }
    if (time_view_ && view.visible) {
        time_view_->SetFont(static_cast<LvglTheme*>(current_theme_)->text_font()->font());
        time_view_->Update(view);
    }
    time_visible_ = view.visible;
    time_alert_ = view.alert;
    ApplyUiMode();
}

void KyNangSoRobotDisplay::ShowLunarCalendarResult(int solar_day, int solar_month, int solar_year,
                                                   const kynangso::VietnameseLunarDate& lunar,
                                                   const kynangso::LunarCalendarEvents& events,
                                                   size_t event_count, bool events_loaded) {
    DisplayLockGuard lock(this);
    if (!lock || !setup_ui_called_ || lunar_calendar_view_ == nullptr)
        return;
    const UiMode base_mode = GetBaseUiMode();
    if (base_mode != UiMode::NormalFace && base_mode != UiMode::RandomList)
        return;

    HideCulturalReading();
    if (lunar_calendar_timer_ != nullptr) {
        lv_timer_delete(lunar_calendar_timer_);
        lunar_calendar_timer_ = nullptr;
    }
    lunar_calendar_view_->Show(solar_day, solar_month, solar_year, lunar, events, event_count,
                               events_loaded);
    lunar_calendar_active_ = true;
    ApplyUiMode();
    lunar_calendar_timer_ = lv_timer_create(OnLunarCalendarTimer, 5000, this);
    if (lunar_calendar_timer_ == nullptr) {
        HideLunarCalendar();
        ApplyUiMode();
        return;
    }
    lv_timer_set_repeat_count(lunar_calendar_timer_, 1);
}

void KyNangSoRobotDisplay::ShowCulturalReading(const kynangso::CulturalReading& reading) {
    DisplayLockGuard lock(this);
    if (!lock || !setup_ui_called_ || cultural_reading_view_ == nullptr ||
        market_bulletin_active_ || lottery_draw_active_ || daily_briefing_stage_ != 0)
        return;

    const UiMode base_mode = GetBaseUiMode();
    if (base_mode != UiMode::NormalFace && base_mode != UiMode::RandomList &&
        (base_mode != UiMode::Time || time_alert_))
        return;

    HideLunarCalendar();
    HideCulturalReading();
    cultural_reading_timer_ = lv_timer_create(OnCulturalReadingTimer, 30000, this);
    if (cultural_reading_timer_ == nullptr) {
        ApplyUiMode();
        return;
    }
    lv_timer_set_repeat_count(cultural_reading_timer_, 1);
    cultural_reading_view_->Show(reading);
    cultural_reading_active_ = true;
    ApplyUiMode();
}

bool KyNangSoRobotDisplay::ShowStory(const std::string& title, const std::string& category,
                                     int duration_ms) {
    DisplayLockGuard lock(this);
    if (!lock || !setup_ui_called_ || story_view_ == nullptr || duration_ms < 10000 ||
        duration_ms > 240000 || title.empty() || title.size() > 120 || category.empty() ||
        category.size() > 48)
        return false;

    const UiMode base_mode = GetBaseUiMode();
    if (base_mode != UiMode::NormalFace && base_mode != UiMode::AudioVisualizer)
        return false;
    if (music_session_.IsActive() || live_tv_active_ || traffic_camera_active_)
        return false;

    HideStory();
    story_timer_ = lv_timer_create(OnStoryTimer, duration_ms, this);
    if (story_timer_ == nullptr)
        return false;
    lv_timer_set_repeat_count(story_timer_, 1);
    story_view_->Show(title, category);
    story_active_ = true;
    ApplyUiMode();
    return true;
}

bool KyNangSoRobotDisplay::StopStory() {
    std::function<void()> finished_callback;
    {
        DisplayLockGuard lock(this);
        if (!lock || !story_active_)
            return false;
        HideStory();
        ApplyUiMode();
        finished_callback = story_finished_callback_;
    }
    if (finished_callback)
        finished_callback();
    return true;
}

void KyNangSoRobotDisplay::SetStoryFinishedCallback(std::function<void()> callback) {
    DisplayLockGuard lock(this);
    if (lock)
        story_finished_callback_ = std::move(callback);
}

void KyNangSoRobotDisplay::SetStoryStandbyCallback(std::function<void()> callback) {
    DisplayLockGuard lock(this);
    if (lock)
        story_standby_callback_ = std::move(callback);
}

void KyNangSoRobotDisplay::SetStoryTimeoutCallback(std::function<void()> callback) {
    DisplayLockGuard lock(this);
    if (lock)
        story_timeout_callback_ = std::move(callback);
}

void KyNangSoRobotDisplay::ShowMarketBulletin(kynangso::MarketBulletin bulletin) {
    DisplayLockGuard lock(this);
    if (!lock || !setup_ui_called_ || market_bulletin_view_ == nullptr ||
        market_bulletin_timer_ == nullptr || bulletin.tile_count == 0 ||
        bulletin.tile_count > bulletin.tiles.size())
        return;

    market_bulletin_ = std::move(bulletin);
    football_bulletin_active_ = false;
    football_bulletin_ = {};
    market_bulletin_index_ = 0;
    market_bulletin_pending_index_ = -1;
    market_bulletin_remaining_ms_ = kMarketBulletinMinimumTileMs;
    market_bulletin_started_at_ = 0;
    market_bulletin_timer_paused_ = true;
    market_bulletin_active_ = true;
    market_bulletin_view_->SetTile(market_bulletin_.tiles[0], 0, market_bulletin_.tile_count);
    ApplyUiMode();
}

void KyNangSoRobotDisplay::ShowFootballBulletin(kynangso::FootballBulletin bulletin) {
    DisplayLockGuard lock(this);
    if (!lock || !setup_ui_called_ || market_bulletin_view_ == nullptr ||
        market_bulletin_timer_ == nullptr || bulletin.row_count == 0 ||
        bulletin.row_count > bulletin.rows.size())
        return;

    market_bulletin_ = {};
    football_bulletin_ = std::move(bulletin);
    football_bulletin_active_ = true;
    market_bulletin_index_ = 0;
    market_bulletin_remaining_ms_ = 30000;
    market_bulletin_started_at_ = 0;
    market_bulletin_timer_paused_ = true;
    market_bulletin_active_ = true;
    market_bulletin_view_->SetFootball(football_bulletin_);
    ApplyUiMode();
}

bool KyNangSoRobotDisplay::ShowLotteryDraw(kynangso::LotteryDraw draw) {
    DisplayLockGuard lock(this);
    if (!lock || !setup_ui_called_ || lottery_draw_view_ == nullptr)
        return false;
    const bool is_vietlott = draw.game != kynangso::LotteryDrawGame::Province;
    if (!lottery_draw_view_->Start(std::move(draw)))
        return false;
    // Vietlott results remain on screen for at least seven visible seconds and
    // stay there longer while the assistant is reading them aloud.
    lottery_draw_active_ = true;
    lottery_draw_hold_enabled_ = is_vietlott && lottery_draw_timer_ != nullptr;
    lottery_draw_speaking_ = market_bulletin_speaking_;
    lottery_draw_remaining_ms_ = lottery_draw_hold_enabled_ ? kVietlottMinimumDisplayMs : 0;
    lottery_draw_started_at_ = 0;
    lottery_draw_timer_paused_ = true;
    if (lottery_draw_timer_ != nullptr)
        lv_timer_pause(lottery_draw_timer_);
    ApplyUiMode();
    return true;
}

void KyNangSoRobotDisplay::LotteryDrawFinished() {
    if (lottery_draw_hold_enabled_) {
        ApplyUiMode();
        return;
    }
    lottery_draw_active_ = false;
    ApplyUiMode();
}

void KyNangSoRobotDisplay::OnLotteryDrawTimer(lv_timer_t* timer) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    if (display == nullptr || display->lottery_draw_timer_ != timer ||
        !display->lottery_draw_active_ || !display->lottery_draw_hold_enabled_)
        return;

    if (display->lottery_draw_speaking_ ||
        (display->lottery_draw_view_ != nullptr && display->lottery_draw_view_->IsActive())) {
        display->lottery_draw_remaining_ms_ = 0;
        display->lottery_draw_timer_paused_ = true;
        lv_timer_pause(timer);
        return;
    }

    display->lottery_draw_active_ = false;
    display->lottery_draw_hold_enabled_ = false;
    display->lottery_draw_remaining_ms_ = 0;
    display->lottery_draw_timer_paused_ = true;
    lv_timer_pause(timer);
    display->ApplyUiMode();
}

void KyNangSoRobotDisplay::OnMarketBulletinTimer(lv_timer_t* timer) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    if (display == nullptr || display->market_bulletin_timer_ != timer ||
        !display->market_bulletin_active_)
        return;

    if (display->football_bulletin_active_) {
        display->football_bulletin_active_ = false;
        display->market_bulletin_active_ = false;
        display->market_bulletin_remaining_ms_ = 0;
        display->market_bulletin_timer_paused_ = true;
        lv_timer_pause(timer);
        display->football_bulletin_ = {};
        display->ApplyUiMode();
        return;
    }

    if (display->market_bulletin_index_ + 1 < display->market_bulletin_.tile_count) {
        if (display->market_bulletin_speaking_ &&
            display->market_bulletin_pending_index_ <=
                static_cast<int>(display->market_bulletin_index_)) {
            display->market_bulletin_remaining_ms_ = 0;
            display->market_bulletin_timer_paused_ = true;
            lv_timer_pause(timer);
            return;
        }
        display->AdvanceMarketBulletinTile();
        return;
    }

    if (display->market_bulletin_speaking_) {
        display->market_bulletin_remaining_ms_ = 0;
        display->market_bulletin_timer_paused_ = true;
        lv_timer_pause(timer);
        return;
    }

    display->market_bulletin_active_ = false;
    display->market_bulletin_pending_index_ = -1;
    display->market_bulletin_remaining_ms_ = 0;
    display->market_bulletin_timer_paused_ = true;
    lv_timer_pause(timer);
    display->market_bulletin_ = {};
    display->ApplyUiMode();
}

void KyNangSoRobotDisplay::AdvanceMarketBulletinTile() {
    if (!market_bulletin_active_ || market_bulletin_view_ == nullptr ||
        market_bulletin_index_ + 1 >= market_bulletin_.tile_count)
        return;

    ++market_bulletin_index_;
    if (market_bulletin_pending_index_ <= static_cast<int>(market_bulletin_index_))
        market_bulletin_pending_index_ = -1;
    market_bulletin_remaining_ms_ = kMarketBulletinMinimumTileMs;
    market_bulletin_timer_paused_ = true;
    market_bulletin_view_->SetTile(market_bulletin_.tiles[market_bulletin_index_],
                                   market_bulletin_index_, market_bulletin_.tile_count);
    ApplyUiMode();
}

void KyNangSoRobotDisplay::QueueMarketBulletinTileForSpeech(const char* text) {
    if (!market_bulletin_active_ || text == nullptr ||
        market_bulletin_index_ + 1 >= market_bulletin_.tile_count)
        return;

    const size_t next_index = market_bulletin_index_ + 1;
    if (!MarketCategoryMentioned(market_bulletin_.tiles[next_index].category, text))
        return;

    market_bulletin_pending_index_ = static_cast<int>(next_index);
    const bool minimum_elapsed =
        market_bulletin_timer_paused_
            ? market_bulletin_remaining_ms_ == 0
            : lv_tick_elaps(market_bulletin_started_at_) >= market_bulletin_remaining_ms_;
    if (minimum_elapsed)
        AdvanceMarketBulletinTile();
}

void KyNangSoRobotDisplay::HideLunarCalendar() {
    lunar_calendar_active_ = false;
    if (lunar_calendar_timer_ != nullptr) {
        lv_timer_delete(lunar_calendar_timer_);
        lunar_calendar_timer_ = nullptr;
    }
}

void KyNangSoRobotDisplay::HideCulturalReading() {
    cultural_reading_active_ = false;
    if (cultural_reading_timer_ != nullptr) {
        lv_timer_delete(cultural_reading_timer_);
        cultural_reading_timer_ = nullptr;
    }
}

void KyNangSoRobotDisplay::HideStory() {
    story_active_ = false;
    if (story_timer_ != nullptr) {
        lv_timer_delete(story_timer_);
        story_timer_ = nullptr;
    }
}

void KyNangSoRobotDisplay::OnStoryTimer(lv_timer_t* timer) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    if (display == nullptr || display->story_timer_ != timer)
        return;
    display->story_timer_ = nullptr;
    display->story_active_ = false;
    display->ApplyUiMode();
    const auto finished_callback = display->story_finished_callback_;
    lv_timer_delete(timer);
    if (finished_callback)
        finished_callback();
    const auto timeout_callback = display->story_timeout_callback_;
    if (timeout_callback)
        timeout_callback();
}

void KyNangSoRobotDisplay::OnCulturalReadingTimer(lv_timer_t* timer) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    if (display == nullptr || display->cultural_reading_timer_ != timer)
        return;
    display->cultural_reading_timer_ = nullptr;
    display->cultural_reading_active_ = false;
    if (display->info_shuttle_timer_ != nullptr && display->info_shuttle_timer_paused_) {
        lv_timer_set_period(display->info_shuttle_timer_,
                            display->info_shuttle_config_.interval_seconds * 1000);
        lv_timer_reset(display->info_shuttle_timer_);
        lv_timer_resume(display->info_shuttle_timer_);
        display->info_shuttle_timer_paused_ = false;
    }
    display->ApplyUiMode();
    lv_timer_delete(timer);
}

void KyNangSoRobotDisplay::OnLunarCalendarTimer(lv_timer_t* timer) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    if (display == nullptr || display->lunar_calendar_timer_ != timer)
        return;
    display->lunar_calendar_timer_ = nullptr;
    display->lunar_calendar_active_ = false;
    if (display->info_shuttle_timer_ != nullptr && display->info_shuttle_timer_paused_) {
        lv_timer_set_period(display->info_shuttle_timer_,
                            display->info_shuttle_config_.interval_seconds * 1000);
        lv_timer_reset(display->info_shuttle_timer_);
        lv_timer_resume(display->info_shuttle_timer_);
        display->info_shuttle_timer_paused_ = false;
    }
    display->ApplyUiMode();
    lv_timer_delete(timer);
}

void KyNangSoRobotDisplay::SetPreviewImage(std::unique_ptr<LvglImage> image, uint32_t duration_ms) {
    DisplayLockGuard lock(this);
    if (!lock || sd_image_overlay_ == nullptr || sd_image_view_ == nullptr)
        return;
    if (!image) {
        if (sd_image_timer_ != nullptr) {
            lv_timer_delete(sd_image_timer_);
            sd_image_timer_ = nullptr;
        }
        sd_image_active_ = false;
        lv_image_set_src(sd_image_view_, nullptr);
        sd_image_.reset();
        ApplyUiMode();
        return;
    }

    const auto* descriptor = image->image_dsc();
    if (descriptor == nullptr || descriptor->header.w == 0 || descriptor->header.h == 0)
        return;
    if (sd_image_timer_ != nullptr) {
        lv_timer_delete(sd_image_timer_);
        sd_image_timer_ = nullptr;
    }
    sd_image_ = std::move(image);
    InterruptLiveTv(true);
    lv_image_set_src(sd_image_view_, descriptor);
    const auto scale_x = static_cast<uint32_t>(256 * width_ / descriptor->header.w);
    const auto scale_y = static_cast<uint32_t>(256 * height_ / descriptor->header.h);
    lv_image_set_scale(sd_image_view_, std::min(scale_x, scale_y));
    sd_image_active_ = true;
    ApplyUiMode();
    sd_image_timer_ = lv_timer_create(OnSdImageTimer, duration_ms, this);
    if (sd_image_timer_ != nullptr) {
        lv_timer_set_repeat_count(sd_image_timer_, 1);
    } else {
        sd_image_active_ = false;
        lv_image_set_src(sd_image_view_, nullptr);
        sd_image_.reset();
        ApplyUiMode();
    }
}

void KyNangSoRobotDisplay::OnSdImageTimer(lv_timer_t* timer) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    display->sd_image_timer_ = nullptr;
    display->sd_image_active_ = false;
    lv_image_set_src(display->sd_image_view_, nullptr);
    display->sd_image_.reset();
    display->ApplyUiMode();
    lv_timer_delete(timer);
}

void KyNangSoRobotDisplay::SetBehaviorCallbacks(std::function<void(bool)> speaking,
                                                std::function<void(const char*)> emotion) {
    DisplayLockGuard lock(this);
    if (lock) {
        speaking_callback_ = std::move(speaking);
        emotion_callback_ = std::move(emotion);
    }
}

void KyNangSoRobotDisplay::SetFaceGifRequestCallback(std::function<void(const char*)> callback) {
    DisplayLockGuard lock(this);
    if (!lock)
        return;
    face_gif_request_callback_ = std::move(callback);
    if (face_gif_request_callback_ && !exploring_.load())
        face_gif_request_callback_(current_face_expression_.c_str());
}

void KyNangSoRobotDisplay::SetFaceTheme(const kynangso::FaceTheme& theme) {
    DisplayLockGuard lock(this);
    if (!lock)
        return;
    face_theme_ = theme;
    if (screen_layout_ != nullptr)
        screen_layout_->SetBackgroundColor(face_theme_.background);
    if (robot_eyes_ != nullptr)
        robot_eyes_->SetTheme(face_theme_);
}

void KyNangSoRobotDisplay::ConfigureFace(const kynangso::FaceConfig& config) {
    DisplayLockGuard lock(this);
    if (!lock)
        return;
    face_config_ = config;
    current_face_expression_ = kynangso::kFaceEmotions[config.idle_emotion];
    if (face_preview_timer_ != nullptr) {
        lv_timer_delete(face_preview_timer_);
        face_preview_timer_ = nullptr;
    }
    if (robot_eyes_ != nullptr) {
        robot_eyes_->SetAnimation(config.animation);
        robot_eyes_->SetEmotion(kynangso::kFaceEmotions[config.idle_emotion]);
        robot_eyes_->SetVisible(config.eyes);
    }
    if (face_gif_request_callback_ && !exploring_.load())
        face_gif_request_callback_(current_face_expression_.c_str());
    ApplyUiMode();
}

void KyNangSoRobotDisplay::ConfigureInfoShuttle(const kynangso::InfoShuttleConfig& config) {
    DisplayLockGuard lock(this);
    if (!lock)
        return;
    if (info_shuttle_view_ != nullptr &&
        (info_shuttle_config_.color_theme != config.color_theme ||
         info_shuttle_config_.calendar_theme != config.calendar_theme))
        info_shuttle_view_->SetColorThemes(config.calendar_theme, config.color_theme);
    if (config.weather_location != info_shuttle_config_.weather_location) {
        info_shuttle_weather_.clear();
        info_shuttle_humidity_ = info_shuttle_wind_kmh_ = -1;
        info_shuttle_weather_icon_ = -1;
    }
    info_shuttle_config_ = config;
    info_shuttle_card_ = InfoShuttleCard::None;
    info_shuttle_active_ = false;
    if (info_shuttle_timer_ != nullptr) {
        lv_timer_set_period(info_shuttle_timer_, config.interval_seconds * 1000);
        lv_timer_ready(info_shuttle_timer_);
    }
    ApplyUiMode();
}

void KyNangSoRobotDisplay::ShowNextInfoShuttleCard() {
    DisplayLockGuard lock(this);
    if (!lock)
        return;
    AdvanceInfoShuttle();
}

void KyNangSoRobotDisplay::SetUpcomingScheduleProvider(
    std::function<kynangso::UpcomingScheduleList()> provider) {
    DisplayLockGuard lock(this);
    if (lock)
        upcoming_schedule_provider_ = std::move(provider);
}

void KyNangSoRobotDisplay::SetInfoShuttleWeather(const std::string& summary, int icon_kind,
                                              int humidity, int wind_kmh) {
    DisplayLockGuard lock(this);
    if (!lock)
        return;
    info_shuttle_weather_ = summary;
    weather_received_at_ = lv_tick_get();
    info_shuttle_weather_icon_ = icon_kind;
    info_shuttle_humidity_ = humidity;
    info_shuttle_wind_kmh_ = wind_kmh;
    if (info_shuttle_active_ && info_shuttle_card_ == InfoShuttleCard::Weather &&
        GetUiMode() == UiMode::InfoShuttle && info_shuttle_view_ != nullptr)
        info_shuttle_view_->ShowWeather(info_shuttle_weather_,
                                        info_shuttle_config_.weather_location,
                                        info_shuttle_weather_icon_,
                                        info_shuttle_humidity_, info_shuttle_wind_kmh_);
}

void KyNangSoRobotDisplay::SetWaitScreenPack(std::shared_ptr<const kynangso::WaitScreenPack> pack) {
    DisplayLockGuard lock(this);
    if (!lock || info_shuttle_view_ == nullptr)
        return;
    info_shuttle_view_->SetWaitScreenPack(std::move(pack));
    if (info_shuttle_active_ && info_shuttle_card_ == InfoShuttleCard::Weather &&
        GetUiMode() == UiMode::InfoShuttle)
        RenderInfoShuttleCard();
}

bool KyNangSoRobotDisplay::CanPresentDailyBriefing(UiMode base_mode) const {
    return daily_briefing_stage_ != 0 &&
           (base_mode == UiMode::NormalFace || base_mode == UiMode::RandomList) &&
           boot_state_ == BootState::Finished && !conversation_active_ &&
           !market_bulletin_active_ &&
           (screen_layout_ == nullptr || !screen_layout_->HasLearning()) &&
           !lunar_calendar_active_ && face_preview_timer_ == nullptr && !exploring_.load() &&
           screen_layout_ != nullptr && screen_layout_->CanShowInfoShuttle() &&
           (notification_label_ == nullptr ||
            lv_obj_has_flag(notification_label_, LV_OBJ_FLAG_HIDDEN));
}

std::string KyNangSoRobotDisplay::BriefingWeather() {
    DisplayLockGuard lock(this);
    if (!lock || lv_tick_elaps(weather_received_at_) > 30 * 60 * 1000)
        return {};
    return info_shuttle_weather_;
}

bool KyNangSoRobotDisplay::StartDailyBriefing(kynangso::UpcomingScheduleList schedules,
                                              bool single_card, const char* heading,
                                              bool page_each_item, const char* title) {
    DisplayLockGuard lock(this);
    if (!lock || !info_shuttle_view_ || boot_state_ != BootState::Finished)
        return false;
    if (!daily_briefing_timer_)
        daily_briefing_timer_ = lv_timer_create(OnDailyBriefingTimer, 1000, this);
    if (!daily_briefing_timer_)
        return false;

    single_briefing_card_ = single_card;
    briefing_title_ = title;
    briefing_page_each_item_ = page_each_item && !schedules.events.empty();
    briefing_heading_ = heading ? heading : single_card ? "Kịp giờ" : "Hôm nay";
    daily_schedules_ = std::move(schedules);
    daily_briefing_stage_ = 1;
    daily_briefing_ticks_ = 0;
    daily_briefing_rendered_stage_ = 0;
    daily_briefing_started_at_ = lv_tick_get();
    lv_timer_ready(daily_briefing_timer_);
    ApplyUiMode();
    return true;
}

void KyNangSoRobotDisplay::OnDailyBriefingTimer(lv_timer_t* timer) {
    auto* self = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    const bool has_prep = !self->daily_schedules_.events.empty() &&
                          !self->daily_schedules_.events.front().prepare_at.empty();
    const int page_count = self->briefing_page_each_item_
                               ? static_cast<int>(self->daily_schedules_.events.size())
                           : self->single_briefing_card_ ? 1
                           : has_prep                    ? 3
                                                         : 2;
    if (lv_tick_elaps(self->daily_briefing_started_at_) >= 90000 ||
        self->daily_briefing_stage_ > page_count) {
        lv_timer_delete(timer);
        self->daily_briefing_timer_ = nullptr;
        self->daily_briefing_stage_ = 0;
        self->daily_briefing_rendered_stage_ = 0;
        self->daily_schedules_ = {};
        self->ApplyUiMode();
        return;
    }

    if (!self->CanPresentDailyBriefing(self->GetBaseUiMode()))
        return;

    const int stage = self->daily_briefing_stage_;
    if (stage != self->daily_briefing_rendered_stage_) {
        if (self->briefing_page_each_item_) {
            const auto page = std::to_string(stage) + "/" + std::to_string(page_count);
            self->info_shuttle_view_->ShowSchedule(
                {true, {self->daily_schedules_.events[stage - 1]}}, page.c_str(), "Tiến độ");
        } else if (stage == 1 && self->briefing_title_ == "SePay" &&
                   !self->daily_schedules_.events.empty()) {
            self->info_shuttle_view_->ShowCredit(self->daily_schedules_.events.front().title,
                                                 self->briefing_heading_);
        } else if (stage == 1) {
            self->info_shuttle_view_->ShowSchedule(self->daily_schedules_,
                                                   self->briefing_heading_.c_str(),
                                                   self->briefing_title_.c_str());
        } else if (stage == 2) {
            const bool fresh = lv_tick_elaps(self->weather_received_at_) <= 30 * 60 * 1000;
            self->info_shuttle_view_->ShowWeather(fresh ? self->info_shuttle_weather_ : "",
                                                  self->info_shuttle_config_.weather_location,
                                                  fresh ? self->info_shuttle_weather_icon_ : -1,
                                                  fresh ? self->info_shuttle_humidity_ : -1,
                                                  fresh ? self->info_shuttle_wind_kmh_ : -1);
        } else {
            auto next = self->daily_schedules_.events.front();
            next.time = next.prepare_at.substr(11, 5);
            self->info_shuttle_view_->ShowSchedule({true, {std::move(next)}}, "Chuẩn bị");
        }
        self->daily_briefing_rendered_stage_ = stage;
        self->ApplyUiMode();
    }

    if (++self->daily_briefing_ticks_ >= (self->briefing_page_each_item_ ? 12 : 7)) {
        self->daily_briefing_ticks_ = 0;
        ++self->daily_briefing_stage_;
    }
}

void KyNangSoRobotDisplay::OnInfoShuttleTimer(lv_timer_t* timer) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    display->AdvanceInfoShuttle();
}

void KyNangSoRobotDisplay::AdvanceInfoShuttle() {
    if (!CanPresentInfoShuttle(GetBaseUiMode())) {
        ApplyUiMode();
        return;
    }

    std::array<InfoShuttleCard, 3> cards{};
    size_t count = 0;
    if (info_shuttle_config_.show_face)
        cards[count++] = InfoShuttleCard::Face;
    if (info_shuttle_config_.show_schedule)
        cards[count++] = InfoShuttleCard::Schedule;
    if (info_shuttle_config_.show_weather)
        cards[count++] = InfoShuttleCard::Weather;
    if (count == 0) {
        ApplyUiMode();
        return;
    }

    size_t selected = 0;
    if (info_shuttle_config_.random) {
        selected = esp_random() % count;
        if (count > 1 && cards[selected] == info_shuttle_card_)
            selected = (selected + 1 + esp_random() % (count - 1)) % count;
    } else {
        size_t current = 0;
        for (; current < count; ++current) {
            if (cards[current] == info_shuttle_card_)
                break;
        }
        selected = current == count ? 0 : (current + 1) % count;
    }

    info_shuttle_card_ = cards[selected];
    info_shuttle_active_ = true;
    RenderInfoShuttleCard();
    ApplyUiMode();
}

void KyNangSoRobotDisplay::RenderInfoShuttleCard() {
    if (info_shuttle_view_ == nullptr)
        return;
    switch (info_shuttle_card_) {
        case InfoShuttleCard::Face:
            info_shuttle_view_->ShowFace();
            break;
        case InfoShuttleCard::Schedule: {
            const auto schedules = upcoming_schedule_provider_ ? upcoming_schedule_provider_()
                                                               : kynangso::UpcomingScheduleList{};
            info_shuttle_view_->ShowSchedule(schedules);
            break;
        }
        case InfoShuttleCard::Weather:
            info_shuttle_view_->ShowWeather(info_shuttle_weather_,
                                            info_shuttle_config_.weather_location,
                                            info_shuttle_weather_icon_,
                                        info_shuttle_humidity_, info_shuttle_wind_kmh_);
            break;
        case InfoShuttleCard::None:
            break;
    }
}

void KyNangSoRobotDisplay::PreviewFaceEmotion(const char* emotion, int duration_ms) {
    DisplayLockGuard lock(this);
    if (!lock || robot_eyes_ == nullptr)
        return;
    if (exploring_.load())
        FinishExplorationLocked();
    if (face_preview_timer_ != nullptr)
        lv_timer_delete(face_preview_timer_);
    robot_eyes_->SetEmotion(emotion);
    const int preview_index = kynangso::CanonicalFaceGifExpression(emotion);
    if (preview_index >= 0) {
        current_face_expression_ =
            kynangso::FaceGifExpressionName(static_cast<size_t>(preview_index));
        if (face_gif_request_callback_)
            face_gif_request_callback_(current_face_expression_.c_str());
    }
    face_preview_timer_ = lv_timer_create(
        [](lv_timer_t* timer) {
            auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
            display->robot_eyes_->SetEmotion(
                kynangso::kFaceEmotions[display->face_config_.idle_emotion]);
            display->current_face_expression_ =
                kynangso::kFaceEmotions[display->face_config_.idle_emotion];
            if (display->face_gif_request_callback_)
                display->face_gif_request_callback_(display->current_face_expression_.c_str());
            display->face_preview_timer_ = nullptr;
            display->ApplyUiMode();
            lv_timer_delete(timer);
        },
        duration_ms, this);
    ApplyUiMode();
}

bool KyNangSoRobotDisplay::StartExploration(std::string* unavailable_reason) {
    DisplayLockGuard lock(this);
    const auto state = Application::GetInstance().GetDeviceState();
    auto reject = [unavailable_reason](const char* reason) {
        if (unavailable_reason != nullptr)
            *unavailable_reason = reason;
        return false;
    };
    if (!lock)
        return reject("TFT đang bận; hãy thử lại sau một chút.");
    if (!robot_eyes_ || !face_config_.eyes)
        return reject("Hãy bật hiển thị khuôn mặt robot trong mục Biểu cảm.");
    if (exploring_.load())
        return reject("Robot đang tự khám phá rồi.");
    if (face_preview_timer_)
        return reject("TFT đang xem thử biểu cảm; đợi preview kết thúc rồi thử lại.");
    if (boot_state_ != BootState::Finished)
        return reject("TFT vẫn đang khởi động; hãy thử lại sau.");
    if (GetBaseUiMode() != UiMode::NormalFace || market_bulletin_active_ || lunar_calendar_active_)
        return reject("TFT đang hiển thị nội dung khác; đợi màn hình trở về khuôn mặt robot.");
    if (state != kDeviceStateIdle && state != kDeviceStateSpeaking &&
        state != kDeviceStateListening)
        return reject("Robot đang bận một tác vụ khác; hãy đợi tác vụ đó kết thúc.");
    if (unavailable_reason != nullptr)
        unavailable_reason->clear();

    exploring_.store(true);
    robot_eyes_->SetExplorationMode(true);
    current_face_expression_ = "exploring";
    ApplyUiMode();
    return true;
}

void KyNangSoRobotDisplay::SetExplorationCue(kynangso::ExplorationCue cue, int range_mm) {
    if (cue == kynangso::ExplorationCue::Stopped) {
        StopExploration();
        return;
    }
    if (!exploring_.load())
        return;
    DisplayLockGuard lock(this);
    if (lock && exploring_.load() && robot_eyes_ != nullptr)
        robot_eyes_->SetExplorationCue(cue, range_mm);
}

void KyNangSoRobotDisplay::FinishExplorationLocked() {
    if (!exploring_.load())
        return;
    exploring_.store(false);
    robot_eyes_->SetLookOffset(0);
    robot_eyes_->SetExplorationMode(false);
    if (Application::GetInstance().GetDeviceState() == kDeviceStateIdle) {
        current_face_expression_ = kynangso::kFaceEmotions[face_config_.idle_emotion];
        robot_eyes_->SetEmotion(current_face_expression_.c_str());
        if (face_gif_request_callback_)
            face_gif_request_callback_(current_face_expression_.c_str());
    }
}

void KyNangSoRobotDisplay::StopExploration() {
    if (!exploring_.load())
        return;
    DisplayLockGuard lock(this);
    if (lock) {
        FinishExplorationLocked();
        ApplyUiMode();
    }
}

void KyNangSoRobotDisplay::HideLegacyEmoji() {
    if (emoji_box_ != nullptr) {
        lv_obj_add_flag(emoji_box_, LV_OBJ_FLAG_HIDDEN);
    }
    if (emoji_image_ != nullptr) {
        lv_obj_add_flag(emoji_image_, LV_OBJ_FLAG_HIDDEN);
    }
    if (emoji_label_ != nullptr) {
        lv_obj_add_flag(emoji_label_, LV_OBJ_FLAG_HIDDEN);
    }
}

void KyNangSoRobotDisplay::SetStatus(const char* status) {
    if (status == nullptr) {
        return;
    }

    bool music = false;
    std::function<void()> story_finished_callback;
    std::function<void()> story_standby_callback;
    {
        DisplayLockGuard lock(this);
        if (!lock) {
            return;
        }
        market_bulletin_speaking_ = std::strcmp(status, Lang::Strings::SPEAKING) == 0;
        lottery_draw_speaking_ = market_bulletin_speaking_;
        if (std::strcmp(status, Lang::Strings::LISTENING) == 0 || market_bulletin_speaking_) {
            conversation_active_ = true;
        } else if (std::strcmp(status, Lang::Strings::STANDBY) == 0 ||
                   std::strcmp(status, Lang::Strings::CONNECTING) == 0 ||
                   std::strcmp(status, Lang::Strings::ERROR) == 0) {
            conversation_active_ = false;
            if (story_active_ && std::strcmp(status, Lang::Strings::ERROR) == 0) {
                HideStory();
                story_finished_callback = story_finished_callback_;
            }
        }
        if (story_active_ && story_view_ != nullptr) {
            if (std::strcmp(status, Lang::Strings::SPEAKING) == 0)
                story_view_->SetStatus("ĐANG KỂ");
            else if (std::strcmp(status, Lang::Strings::LISTENING) == 0)
                story_view_->SetStatus("ĐANG NGHE");
            else if (std::strcmp(status, Lang::Strings::CONNECTING) == 0)
                story_view_->SetStatus("ĐANG KẾT NỐI");
            else if (std::strcmp(status, Lang::Strings::STANDBY) == 0)
                story_view_->SetStatus("SẴN SÀNG KỂ TIẾP");
        }
        if (story_active_ && std::strcmp(status, Lang::Strings::STANDBY) == 0) {
            if (story_timer_ != nullptr) {
                lv_timer_set_period(story_timer_, kStoryContinuationTimeoutMs);
                lv_timer_reset(story_timer_);
            }
            story_standby_callback = story_standby_callback_;
        }
        if (screen_layout_ != nullptr && std::strcmp(status, Lang::Strings::STANDBY) != 0) {
            // Status changes dismiss only the transient hint. Speaking text
            // follows SetChatMessage/ClearChatMessages instead.
            screen_layout_->DismissStartupHint();
        }
        if (std::strcmp(status, Lang::Strings::SPEAKING) != 0) {
            music_session_.Reset();
            audio_playback_active_ = false;
            if (spectrum_ != nullptr) {
                spectrum_->Reset();
            }
            RenderMusicInfo();
            ApplyUiMode();
        } else if (market_bulletin_active_ ||
                   (lottery_draw_active_ && lottery_draw_hold_enabled_)) {
            ApplyUiMode();
        }
        music = music_session_.IsActive();
        if (speaking_callback_)
            speaking_callback_(std::strcmp(status, Lang::Strings::SPEAKING) == 0 && !music);
    }
    if (story_finished_callback)
        story_finished_callback();
    if (story_standby_callback)
        story_standby_callback();
    // The wire-level state remains speaking for tenclass music. Only the
    // presentation changes; do not break the transport's TTS lifecycle.
    SpiLcdDisplay::SetStatus(music ? "Music" : status);

    RobotEyesMode mode;
    if (std::strcmp(status, Lang::Strings::LISTENING) == 0) {
        mode = RobotEyesMode::Listening;
    } else if (std::strcmp(status, Lang::Strings::SPEAKING) == 0) {
        mode = RobotEyesMode::Speaking;
    } else if (std::strcmp(status, Lang::Strings::ERROR) == 0) {
        mode = RobotEyesMode::Sad;
    } else if (std::strcmp(status, Lang::Strings::STANDBY) == 0 ||
               std::strcmp(status, Lang::Strings::CONNECTING) == 0 ||
               std::strcmp(status, "Radio") == 0) {
        mode = RobotEyesMode::Neutral;
    } else {
        return;
    }

    DisplayLockGuard lock(this);
    if (lock && robot_eyes_ != nullptr) {
        robot_eyes_->SetStatus(mode);
        if (mode == RobotEyesMode::Neutral || !face_config_.follow_emotion) {
            current_face_expression_ = kynangso::kFaceEmotions[face_config_.idle_emotion];
            robot_eyes_->SetEmotion(kynangso::kFaceEmotions[face_config_.idle_emotion]);
        } else if (mode == RobotEyesMode::Sad) {
            current_face_expression_ = "sad";
        }
        const char* expression = mode == RobotEyesMode::Speaking    ? "speaking"
                                 : mode == RobotEyesMode::Listening ? "listening"
                                 : mode == RobotEyesMode::Sad ? "sad"
                                                              : current_face_expression_.c_str();
        if (face_gif_request_callback_ && !exploring_.load())
            face_gif_request_callback_(expression);
        ApplyUiMode();
    }
}

void KyNangSoRobotDisplay::RenderMusicInfo() {
    if (music_title_ == nullptr) {
        return;
    }
    lv_label_set_text(
        music_title_,
        music_session_.IsActive()
            ? (music_session_.Title().empty() ? "MUSIC" : music_session_.Title().c_str())
            : "RADIO / MUSIC");
    std::string artist_line = music_session_.Artist();
    if (!music_session_.Station().empty() && artist_line.empty()) {
        artist_line = "LIVE RADIO";
    }
    lv_label_set_text(music_artist_, artist_line.c_str());
    const uint32_t duration_ms = music_session_.DurationMs();
    const bool show_progress =
        music_session_.IsActive() && music_session_.Station().empty() && duration_ms > 0;
    if (show_progress) {
        const uint32_t duration_seconds = duration_ms / 1000;
        const uint32_t position_seconds = music_session_.PositionMs() / 1000;
        char time_text[32] = {};
        std::snprintf(time_text, sizeof(time_text), "%lu:%02lu / %lu:%02lu",
                      static_cast<unsigned long>(position_seconds / 60),
                      static_cast<unsigned long>(position_seconds % 60),
                      static_cast<unsigned long>(duration_seconds / 60),
                      static_cast<unsigned long>(duration_seconds % 60));
        lv_label_set_text(music_progress_time_, time_text);
        lv_obj_remove_flag(music_progress_bar_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(music_progress_time_, LV_OBJ_FLAG_HIDDEN);
        const auto progress = static_cast<int>(
            std::min<uint64_t>(1000ULL * music_session_.PositionMs() / duration_ms, 1000));
        lv_bar_set_value(music_progress_bar_, progress, LV_ANIM_OFF);
    } else {
        lv_obj_add_flag(music_progress_bar_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(music_progress_time_, LV_OBJ_FLAG_HIDDEN);
        lv_bar_set_value(music_progress_bar_, 0, LV_ANIM_OFF);
        lv_label_set_text(music_progress_time_, "");
    }
    lv_label_set_text(music_previous_lyric_, music_session_.PreviousLine().c_str());
    lv_label_set_text(music_lyric_,
                      music_session_.CurrentLine().empty()
                          ? (music_session_.IsActive() ? "Đang chờ lời bài hát..." : "")
                          : music_session_.CurrentLine().c_str());
}

void KyNangSoRobotDisplay::SetLearning(const kynangso::LearningDisplay& state) {
    DisplayLockGuard lock(this);
    if (lock && screen_layout_) {
        screen_layout_->SetLearning(state);
        ApplyUiMode();
    }
}

void KyNangSoRobotDisplay::SetLearningChatCallback(
    std::function<void(const char*, const char*)> callback) {
    learning_chat_callback_ = std::move(callback);
}

void KyNangSoRobotDisplay::SetChatMessage(const char* role, const char* content) {
    if (role == nullptr || content == nullptr) {
        return;
    }
    if (learning_chat_callback_)
        learning_chat_callback_(role, content);
    bool consumed = false;
    bool music = false;
    if (std::strcmp(role, "assistant") == 0) {
        DisplayLockGuard lock(this);
        if (!lock) {
            return;
        }
        QueueMarketBulletinTileForSpeech(content);
        const auto update = music_session_.OnAssistantText(content);
        consumed = update != kynangso::RobotMusicSession::Update::None;
        music = music_session_.IsActive();
        if (update == kynangso::RobotMusicSession::Update::Started ||
            update == kynangso::RobotMusicSession::Update::Stopped) {
            audio_playback_active_ = false;
            if (spectrum_ != nullptr) {
                spectrum_->Reset();
            }
            if (robot_eyes_ != nullptr) {
                robot_eyes_->SetSpeechLevel(0);
            }
        }
        if (consumed) {
            RenderMusicInfo();
            ApplyUiMode();
        }
    }
    if (consumed) {
        SpiLcdDisplay::SetStatus(music ? "Music" : Lang::Strings::SPEAKING);
    } else {
        DisplayLockGuard lock(this);
        if (lock && screen_layout_ != nullptr) {
            screen_layout_->SetText(role, content);
            ApplyUiMode();
        }
    }
}

void KyNangSoRobotDisplay::RemoveChatMessage(const char* role, const char* content) {
    DisplayLockGuard lock(this);
    if (lock && screen_layout_ != nullptr) {
        screen_layout_->RemoveText(role, content);
        ApplyUiMode();
    }
}

void KyNangSoRobotDisplay::ClearChatMessages() {
    DisplayLockGuard lock(this);
    if (lock && screen_layout_ != nullptr) {
        screen_layout_->ClearText();
        ApplyUiMode();
    }
}

void KyNangSoRobotDisplay::ShowStartupHint(const char* text) {
    DisplayLockGuard lock(this);
    if (lock && screen_layout_ != nullptr && GetBaseUiMode() == UiMode::NormalFace &&
        boot_state_ == BootState::Finished && text != nullptr) {
        screen_layout_->ShowStartupHint(text);
        ApplyUiMode();
    }
}

void KyNangSoRobotDisplay::HideStartupHint(const char* text) {
    DisplayLockGuard lock(this);
    if (lock && screen_layout_ != nullptr) {
        screen_layout_->HideStartupHint(text);
        ApplyUiMode();
    }
}

void KyNangSoRobotDisplay::SetHideSubtitle(bool hide) {
    SpiLcdDisplay::SetHideSubtitle(hide);
    DisplayLockGuard lock(this);
    if (lock && screen_layout_ != nullptr) {
        screen_layout_->SetHideSubtitle(hide);
        ApplyUiMode();
    }
}

void KyNangSoRobotDisplay::ShowNotification(const char* notification, int duration_ms) {
    SpiLcdDisplay::ShowNotification(notification, duration_ms);
    AppendBootConsoleLine(notification);
    DisplayLockGuard lock(this);
    if (!lock || notification_label_ == nullptr ||
        lv_obj_has_flag(notification_label_, LV_OBJ_FLAG_HIDDEN))
        return;
    if (info_shuttle_notification_timer_ != nullptr)
        lv_timer_delete(info_shuttle_notification_timer_);
    info_shuttle_notification_timer_ =
        lv_timer_create(OnInfoShuttleNotificationTimer, std::max(1, duration_ms) + 100, this);
    if (info_shuttle_notification_timer_ != nullptr)
        lv_timer_set_repeat_count(info_shuttle_notification_timer_, 1);
    ApplyUiMode();
}

void KyNangSoRobotDisplay::OnInfoShuttleNotificationTimer(lv_timer_t* timer) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    if (display == nullptr || display->info_shuttle_notification_timer_ != timer)
        return;
    display->info_shuttle_notification_timer_ = nullptr;
    display->ApplyUiMode();
    lv_timer_delete(timer);
}

bool KyNangSoRobotDisplay::SetEmotion(const char* emotion) {
    DisplayLockGuard lock(this);
    if (!lock) {
        return false;
    }

    if (robot_eyes_ == nullptr) {
        return SpiLcdDisplay::SetEmotion(emotion);
    }

    if (emotion_callback_ && emotion != nullptr)
        emotion_callback_(emotion);

    if (exploring_.load()) {
        ApplyUiMode();
        return true;
    }

    bool emotion_set = false;
    if (face_preview_timer_ == nullptr && face_config_.follow_emotion) {
        emotion_set = robot_eyes_->SetEmotion(emotion);
        if (!emotion_set) {
            robot_eyes_->SetEmotion("neutral");
        }

        const int expression_index = kynangso::CanonicalFaceGifExpression(emotion);
        current_face_expression_ =
            expression_index >= 0
                ? kynangso::FaceGifExpressionName(static_cast<size_t>(expression_index))
                : "neutral";
        if (face_gif_request_callback_)
            face_gif_request_callback_(current_face_expression_.c_str());
    }

    ApplyUiMode();
    return emotion_set;
}

void KyNangSoRobotDisplay::StartBootSequence() {
    DisplayLockGuard lock(this);
    if (!lock || !setup_ui_called_ || boot_state_ == BootState::Active) {
        return;
    }

    boot_state_ = BootState::Active;
    music_session_.Reset();
    RenderMusicInfo();
    audio_playback_active_ = false;
    if (boot_console_ == nullptr) {
        auto* theme = static_cast<LvglTheme*>(current_theme_);
        boot_console_ = lv_obj_create(lv_screen_active());
        lv_obj_set_size(boot_console_, LV_HOR_RES, LV_VER_RES);
        lv_obj_align(boot_console_, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_style_bg_color(boot_console_, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(boot_console_, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(boot_console_, 0, 0);
        lv_obj_set_style_radius(boot_console_, 0, 0);
        lv_obj_set_style_pad_all(boot_console_, 10, 0);
        lv_obj_add_flag(boot_console_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(boot_console_, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(boot_console_, LV_SCROLLBAR_MODE_OFF);

        boot_console_label_ = lv_label_create(boot_console_);
        lv_obj_set_width(boot_console_label_, LV_HOR_RES - 20);
        lv_obj_set_height(boot_console_label_, LV_SIZE_CONTENT);
        lv_obj_align(boot_console_label_, LV_ALIGN_TOP_LEFT, 0, 0);
        lv_obj_set_style_text_font(boot_console_label_, theme->text_font()->font(), 0);
        lv_obj_set_style_text_color(boot_console_label_, lv_color_hex(0x0ABDE3), 0);
        lv_obj_set_style_text_line_space(boot_console_label_, 2, 0);
        lv_label_set_long_mode(boot_console_label_, LV_LABEL_LONG_WRAP);
    }

    boot_console_text_ = "KYNANGSO ROBOT // BOOT\n";
    boot_console_visible_chars_ = 0;
    boot_console_timer_ = lv_timer_create(OnBootConsoleTimer, 35, this);
    RenderBootConsole();
    ApplyUiMode();
}

void KyNangSoRobotDisplay::FinishBootSequence() {
    DisplayLockGuard lock(this);
    if (!lock) {
        return;
    }

    boot_state_ = BootState::Finished;
    if (boot_console_timer_ != nullptr) {
        lv_timer_delete(boot_console_timer_);
        boot_console_timer_ = nullptr;
    }
    ApplyUiMode();
}

void KyNangSoRobotDisplay::OnBootEvent(BootStage stage, const char* detail) {
    char line[128] = {};
    if (detail != nullptr && detail[0] != '\0') {
        std::snprintf(line, sizeof(line), "[%s] %s", BootStageName(stage), detail);
    } else {
        std::snprintf(line, sizeof(line), "[%s]", BootStageName(stage));
    }
    AppendBootConsoleLine(line);

    if (stage == BootStage::Ready || stage == BootStage::Error) {
        FinishBootSequence();
    }
    if (stage == BootStage::Ready) {
        DisplayLockGuard lock(this);
        if (lock && robot_eyes_ != nullptr) {
            // The app can already be idle when boot finishes, so no later
            // status transition is guaranteed to replace the boot expression.
            robot_eyes_->SetStatus(RobotEyesMode::Neutral);
            robot_eyes_->SetEmotion("neutral");
        }
    }
}

void KyNangSoRobotDisplay::SetMusicFrameCallback(
    std::function<void(const AudioPlaybackFrame&, int, int)> callback) {
    DisplayLockGuard lock(this);
    if (lock)
        music_frame_callback_ = std::move(callback);
}

void KyNangSoRobotDisplay::OnAudioPlaybackFrame(const AudioPlaybackFrame& frame) {
    DisplayLockGuard lock(this);
    if (!lock || boot_state_ != BootState::Finished) {
        return;
    }

    const bool server_music =
        frame.source == AudioPlaybackSource::Conversation && music_session_.IsActive();
    if (frame.source == AudioPlaybackSource::Conversation && !server_music) {
        if (audio_visualizer_ == nullptr)
            return;
        conversation_active_ = true;
        audio_playback_active_ = false;
        if (robot_eyes_ != nullptr) {
            robot_eyes_->SetSpeechLevel(kynangso::RobotSpectrum::SpeechLevel(frame));
        }
        ApplyUiMode();
        return;
    }
    if (!server_music && (frame.source != AudioPlaybackSource::Media || preserve_media_display_))
        return;
    if (audio_visualizer_ == nullptr || spectrum_ == nullptr || !spectrum_->Analyze(frame)) {
        if (music_frame_callback_)
            music_frame_callback_(frame, -1, -1);
        return;
    }
    const auto& levels = spectrum_->Levels();
    if (music_frame_callback_) {
        const int bass = *std::max_element(levels.begin(), levels.begin() + 4);
        const int treble = *std::max_element(levels.begin() + 7, levels.end());
        music_frame_callback_(frame, bass, treble);
    }
    audio_playback_active_ = true;
    ApplyUiMode();

    const int bar_area_height = std::max(12, height_ / 2 - 88);
    for (size_t index = 0; index < audio_visualizer_bars_.size(); ++index) {
        if (audio_visualizer_bars_[index] == nullptr) {
            continue;
        }
        const uint8_t level = levels[index];
        const int bar_height = 4 + (bar_area_height * level) / 255;
        lv_obj_set_height(audio_visualizer_bars_[index], bar_height);
    }
    lv_obj_invalidate(audio_visualizer_);
}

void KyNangSoRobotDisplay::OnAudioPlaybackStopped() {
    DisplayLockGuard lock(this);
    if (!lock) {
        return;
    }

    audio_playback_active_ = false;
    if (spectrum_ != nullptr) {
        spectrum_->Reset();
    }
    if (robot_eyes_ != nullptr) {
        robot_eyes_->SetSpeechLevel(0);
    }
    ApplyUiMode();
}

void KyNangSoRobotDisplay::SetMediaMetadata(const MediaPlaybackMetadata& playback) {
    const MediaPlaybackMetadata empty;
    const auto& metadata = playback.preserve_display ? empty : playback;
    std::string artist_line = metadata.artist;
    if (!metadata.station.empty()) {
        auto append_detail = [&artist_line](const std::string& value) {
            if (value.empty()) {
                return;
            }
            if (!artist_line.empty()) {
                artist_line += " | ";
            }
            artist_line += value;
        };
        append_detail(metadata.frequency);
        append_detail(metadata.genre);
        append_detail(metadata.country);
        if (metadata.bitrate_kbps > 0 || !metadata.codec.empty()) {
            std::string stream_quality;
            if (metadata.bitrate_kbps > 0) {
                stream_quality = std::to_string(metadata.bitrate_kbps) + " kbps";
            }
            if (!metadata.codec.empty()) {
                if (!stream_quality.empty()) {
                    stream_quality += " ";
                }
                stream_quality += metadata.codec;
            }
            append_detail(stream_quality);
        }
        if (artist_line.empty()) {
            artist_line = "LIVE RADIO";
        }
    }
    {
        DisplayLockGuard lock(this);
        if (!lock) {
            return;
        }
        preserve_media_display_ = playback.preserve_display;
        if (live_tv_active_ && (!metadata.title.empty() || !metadata.station.empty()) &&
            (metadata.station != live_tv_title_text_ || metadata.title != live_tv_title_text_)) {
            // A normal radio/music command took over the shared audio player.
            // The new audio owner must keep playing when TV video ends.
            InterruptLiveTv(false);
        }
        if (speaking_callback_)
            speaking_callback_(false);
        music_session_.SetMediaMetadata(metadata.title, artist_line, metadata.station,
                                        metadata.duration_ms);
        audio_playback_active_ = false;
        if (spectrum_ != nullptr) {
            spectrum_->Reset();
        }
        RenderMusicInfo();
        ApplyUiMode();
        if (!metadata.station.empty()) {
            ESP_LOGI("RobotDisplay", "Radio TFT: station=%s details=%s visible=%d",
                     music_session_.Title().c_str(), music_session_.Artist().c_str(),
                     audio_visualizer_ != nullptr &&
                         !lv_obj_has_flag(audio_visualizer_, LV_OBJ_FLAG_HIDDEN));
        }
    }
    if (!metadata.title.empty() || !metadata.station.empty()) {
        SpiLcdDisplay::SetStatus(metadata.station.empty() ? "Music" : "Radio");
    }
}

void KyNangSoRobotDisplay::SetMediaPlaybackProgress(uint32_t position_ms, uint32_t duration_ms) {
    DisplayLockGuard lock(this);
    if (!lock || !music_session_.IsActive() || !music_session_.Station().empty()) {
        return;
    }
    music_session_.SetPlaybackProgress(position_ms, duration_ms);
    RenderMusicInfo();
}

void KyNangSoRobotDisplay::SetMediaSubtitle(const char* text) {
    if (text == nullptr) {
        return;
    }
    DisplayLockGuard lock(this);
    if (!lock) {
        return;
    }
    music_session_.SetSubtitle(text);
    RenderMusicInfo();
}

void KyNangSoRobotDisplay::OnThemeTextFontChanged(const lv_font_t* text_font) {
    if (time_view_ != nullptr) {
        time_view_->SetFont(text_font);
    }
    if (screen_layout_ != nullptr) {
        screen_layout_->SetFont(text_font);
        if (robot_eyes_ != nullptr) {
            robot_eyes_->SetSize(width_, screen_layout_->FaceHeight());
        }
    }
    if (boot_console_label_ != nullptr) {
        lv_obj_set_style_text_font(boot_console_label_, text_font, 0);
    }
    if (info_shuttle_view_ != nullptr)
        info_shuttle_view_->SetFont(text_font);
    if (lunar_calendar_view_ != nullptr)
        lunar_calendar_view_->SetFont(text_font);
    if (cultural_reading_view_ != nullptr)
        cultural_reading_view_->SetFont(text_font);
    if (market_bulletin_view_ != nullptr)
        market_bulletin_view_->SetFont(text_font);
    if (name_wheel_view_ != nullptr)
        name_wheel_view_->SetFont(text_font);
    if (random_list_view_ != nullptr)
        random_list_view_->SetFont(text_font);
    if (lottery_draw_view_ != nullptr)
        lottery_draw_view_->SetFont(text_font);
    for (auto* label : {music_title_, music_artist_, music_progress_time_, music_previous_lyric_,
                        music_lyric_, payment_qr_caption_, live_tv_title_}) {
        if (label != nullptr) {
            lv_obj_set_style_text_font(label, text_font, 0);
        }
    }
    // These labels live on lv_layer_top and do not inherit the screen font. Rebind
    // them before SetTextFont releases the previous font owner.
    for (auto* label : {traffic_camera_selection_title_, traffic_camera_selection_count_,
                        traffic_camera_selection_hint_}) {
        if (label != nullptr) {
            lv_obj_set_style_text_font(label, text_font, 0);
        }
    }
    for (auto* label : traffic_camera_selection_names_) {
        if (label != nullptr) {
            lv_obj_set_style_text_font(label, text_font, 0);
        }
    }
    for (auto* label : traffic_camera_selection_locations_) {
        if (label != nullptr) {
            lv_obj_set_style_text_font(label, text_font, 0);
        }
    }
}

void KyNangSoRobotDisplay::ShowPaymentQr(int duration_ms,
                                         std::shared_ptr<const kynangso::RobotQrCode> code,
                                         const std::string& caption) {
    DisplayLockGuard lock(this);
    if (!lock || !setup_ui_called_ || payment_qr_overlay_ == nullptr) {
        return;
    }

    if (payment_qr_timer_ != nullptr) {
        lv_timer_delete(payment_qr_timer_);
        payment_qr_timer_ = nullptr;
    }
    payment_qr_code_ = std::move(code);
    lv_label_set_text(payment_qr_caption_, caption.c_str());
    payment_qr_active_ = true;
    ApplyUiMode();
    lv_obj_invalidate(payment_qr_overlay_);

    payment_qr_timer_ = lv_timer_create(OnPaymentQrTimer, std::max(1, duration_ms), this);
    lv_timer_set_repeat_count(payment_qr_timer_, 1);
}

void KyNangSoRobotDisplay::HidePaymentQr() {
    payment_qr_active_ = false;
    payment_qr_code_.reset();
    ApplyUiMode();
}

void KyNangSoRobotDisplay::OnPaymentQrTimer(lv_timer_t* timer) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    if (display == nullptr || display->payment_qr_timer_ != timer) {
        return;
    }
    display->payment_qr_timer_ = nullptr;
    display->HidePaymentQr();
}

void KyNangSoRobotDisplay::DrawPaymentQr(lv_event_t* event) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_event_get_user_data(event));
    if (display == nullptr || display->payment_qr_overlay_ == nullptr) {
        return;
    }

    lv_layer_t* layer = lv_event_get_layer(event);
    if (layer == nullptr) {
        return;
    }

    lv_area_t overlay_area;
    lv_obj_get_coords(display->payment_qr_overlay_, &overlay_area);
    constexpr int kQuietZone = 4;
    const int overlay_width = overlay_area.x2 - overlay_area.x1 + 1;
    const bool has_caption = lv_label_get_text(display->payment_qr_caption_)[0] != '\0';
    const int overlay_height = overlay_area.y2 - overlay_area.y1 + 1 - (has_caption ? 28 : 0);
    const auto* code = display->payment_qr_code_.get();
    const int modules = code != nullptr ? code->modules : kynangso::payment_qr::kModules;
    const int scale = std::min(overlay_width, overlay_height) / (modules + 2 * kQuietZone);
    if (scale < 2)
        return;
    const int qr_size = (modules + 2 * kQuietZone) * scale;
    const auto is_black = [code](int row, int column) {
        return code != nullptr ? code->IsBlack(row, column)
                               : kynangso::payment_qr::IsBlack(row, column);
    };
    const int origin_x = overlay_area.x1 + std::max(0, (overlay_width - qr_size) / 2);
    const int origin_y = overlay_area.y1 + std::max(0, (overlay_height - qr_size) / 2);

    lv_draw_rect_dsc_t rect_dsc;
    lv_draw_rect_dsc_init(&rect_dsc);
    rect_dsc.bg_color = lv_color_black();
    rect_dsc.bg_opa = LV_OPA_COVER;
    rect_dsc.radius = 0;

    for (int row = 0; row < modules; ++row) {
        int column = 0;
        while (column < modules) {
            while (column < modules && !is_black(row, column)) {
                ++column;
            }
            const int start = column;
            while (column < modules && is_black(row, column)) {
                ++column;
            }
            if (start == column) {
                continue;
            }
            lv_area_t module_area = {
                static_cast<lv_coord_t>(origin_x + (kQuietZone + start) * scale),
                static_cast<lv_coord_t>(origin_y + (kQuietZone + row) * scale),
                static_cast<lv_coord_t>(origin_x + (kQuietZone + column) * scale - 1),
                static_cast<lv_coord_t>(origin_y + (kQuietZone + row + 1) * scale - 1),
            };
            lv_draw_rect(layer, &rect_dsc, &module_area);
        }
    }
}

void KyNangSoRobotDisplay::RenderBootConsole() {
    if (boot_console_label_ == nullptr) {
        return;
    }

    const size_t visible = std::min(boot_console_visible_chars_, boot_console_text_.size());
    std::string text = boot_console_text_.substr(0, visible);
    if (boot_state_ == BootState::Active) {
        text += ((visible / 8) % 2 == 0) ? "_" : " ";
    }
    lv_label_set_text(boot_console_label_, text.c_str());
    lv_obj_update_layout(boot_console_);
    const int32_t bottom =
        lv_obj_get_scroll_y(boot_console_) + lv_obj_get_scroll_bottom(boot_console_);
    lv_obj_scroll_to_y(boot_console_, bottom, LV_ANIM_OFF);
}

void KyNangSoRobotDisplay::OnBootConsoleTimer(lv_timer_t* timer) {
    auto* display = static_cast<KyNangSoRobotDisplay*>(lv_timer_get_user_data(timer));
    if (display == nullptr || display->boot_state_ != BootState::Active) {
        return;
    }
    if (display->boot_console_visible_chars_ < display->boot_console_text_.size()) {
        ++display->boot_console_visible_chars_;
    }
    display->RenderBootConsole();
}

void KyNangSoRobotDisplay::AppendBootConsoleLine(const char* text) {
    if (text == nullptr || text[0] == '\0') {
        return;
    }

    DisplayLockGuard lock(this);
    if (!lock || boot_state_ != BootState::Active) {
        return;
    }

    if (!boot_console_text_.empty() && boot_console_text_.back() != '\n') {
        boot_console_text_ += '\n';
    }
    boot_console_text_ += text;
    boot_console_text_ += '\n';

    constexpr size_t kMaxBootConsoleChars = 1200;
    if (boot_console_text_.size() > kMaxBootConsoleChars) {
        const size_t trim = boot_console_text_.size() - kMaxBootConsoleChars;
        const size_t next_line = boot_console_text_.find('\n', trim);
        boot_console_text_.erase(0, next_line == std::string::npos ? trim : next_line + 1);
        boot_console_visible_chars_ =
            std::min(boot_console_visible_chars_, boot_console_text_.size());
    }
    RenderBootConsole();
}

void KyNangSoRobotDisplay::ShowBluetooth(const kynangso::BluetoothStatus& status, size_t selected,
                                         const std::string& message) {
    DisplayLockGuard lock(this);
    if (!lock)
        return;
    if (!bluetooth_overlay_) {
        bluetooth_overlay_ = lv_obj_create(lv_display_get_layer_top(display_));
        auto* panel = bluetooth_overlay_;
        lv_obj_set_size(panel, LV_PCT(100), LV_PCT(100));
        lv_obj_set_style_pad_all(panel, 6, 0);
        lv_obj_set_style_radius(panel, 0, 0);
        lv_obj_set_style_border_width(panel, 0, 0);
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x091827), 0);
        lv_obj_set_style_text_color(panel, lv_color_hex(0xeaf5ff), 0);
        lv_obj_set_style_text_font(panel, &robot_time_font_14, 0);
        lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
        static const lv_point_precise_t points[] = {{0, 3}, {12, 15}, {6, 21},
                                                    {6, 0}, {12, 6},  {0, 18}};
        auto* icon = lv_line_create(panel);
        lv_line_set_points(icon, points, 6);
        lv_obj_set_pos(icon, 3, 0);
        lv_obj_set_style_line_width(icon, 2, 0);
        lv_obj_set_style_line_color(icon, lv_color_hex(0x42dfbd), 0);
        if (bluetooth_touch_enabled_) {
            static const lv_point_precise_t touch_points[] = {
                {3, 17},  {3, 7},   {4, 5},   {6, 5},  {7, 7},  {7, 12}, {10, 10},
                {12, 11}, {12, 13}, {10, 16}, {7, 18}, {4, 18}, {3, 17}};
            auto* touch_icon = lv_line_create(panel);
            lv_line_set_points(touch_icon, touch_points,
                               sizeof(touch_points) / sizeof(touch_points[0]));
            lv_obj_set_pos(touch_icon, 160, 0);
            lv_obj_set_style_line_width(touch_icon, 2, 0);
            lv_obj_set_style_line_color(touch_icon, lv_color_hex(0xffd166), 0);
        }
        auto* title = lv_label_create(panel);
        lv_label_set_text(title, "Loa Bluetooth");
        lv_obj_set_pos(title, 25, 0);
        bluetooth_spinner_ = lv_bar_create(panel);
        lv_obj_set_size(bluetooth_spinner_, 30, 5);
        lv_obj_align(bluetooth_spinner_, LV_ALIGN_TOP_RIGHT, 0, 6);
        lv_obj_set_style_bg_color(bluetooth_spinner_, lv_color_hex(0x42dfbd), LV_PART_INDICATOR);
        lv_obj_add_flag(bluetooth_spinner_, LV_OBJ_FLAG_HIDDEN);
        bluetooth_status_ = lv_label_create(panel);
        lv_obj_set_pos(bluetooth_status_, 0, 25);
        lv_obj_set_width(bluetooth_status_, LV_PCT(100));
        lv_label_set_long_mode(bluetooth_status_, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_style_text_color(bluetooth_status_, lv_color_hex(0x42dfbd), 0);
        for (int i = 0; i < 3; ++i) {
            auto* row = bluetooth_rows_[i] = lv_obj_create(panel);
            lv_obj_set_pos(row, 0, 47 + i * 34);
            lv_obj_set_size(row, LV_PCT(100), 30);
            lv_obj_set_style_pad_all(row, 2, 0);
            lv_obj_set_style_radius(row, 7, 0);
            lv_obj_set_style_border_width(row, 1, 0);
            lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
            bluetooth_names_[i] = lv_label_create(row);
            lv_obj_set_width(bluetooth_names_[i], LV_PCT(100));
            lv_label_set_long_mode(bluetooth_names_[i], LV_LABEL_LONG_DOT);
            lv_obj_set_style_text_color(bluetooth_names_[i], lv_color_hex(0xffd166), 0);
            lv_obj_center(bluetooth_names_[i]);
        }
        bluetooth_count_ = lv_label_create(panel);
        lv_obj_set_pos(bluetooth_count_, 0, 153);
        lv_obj_set_width(bluetooth_count_, LV_PCT(100));
        lv_label_set_long_mode(bluetooth_count_, LV_LABEL_LONG_DOT);
        auto* help = bluetooth_hint_ = lv_label_create(panel);
        lv_obj_set_width(help, LV_PCT(100));
        lv_label_set_text(help, "VOL +/-: chọn  BOOT: nối\nGiữ VOL-: đóng bảng");
        lv_obj_set_style_text_color(help, lv_color_hex(0x9bb2c8), 0);
        lv_obj_align(help, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    }
    bluetooth_active_ = true;
    lv_label_set_text(bluetooth_status_, message.c_str());
    if (status.scanning || status.switching) {
        if (lv_obj_has_flag(bluetooth_spinner_, LV_OBJ_FLAG_HIDDEN)) {
            lv_anim_t activity;
            lv_anim_init(&activity);
            lv_anim_set_var(&activity, bluetooth_spinner_);
            lv_anim_set_values(&activity, 10, 100);
            lv_anim_set_duration(&activity, 900);
            lv_anim_set_reverse_duration(&activity, 900);
            lv_anim_set_repeat_count(&activity, LV_ANIM_REPEAT_INFINITE);
            lv_anim_set_exec_cb(&activity, [](void* obj, int32_t value) {
                lv_bar_set_value(static_cast<lv_obj_t*>(obj), value, LV_ANIM_OFF);
            });
            lv_anim_start(&activity);
        }
        lv_obj_remove_flag(bluetooth_spinner_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_anim_delete(bluetooth_spinner_, nullptr);
        lv_obj_add_flag(bluetooth_spinner_, LV_OBJ_FLAG_HIDDEN);
    }
    const size_t start = selected / 3 * 3;
    for (size_t i = 0; i < 3; ++i) {
        const size_t index = start + i;
        auto* row = bluetooth_rows_[i];
        if (index >= status.devices.size()) {
            lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(row, LV_OBJ_FLAG_HIDDEN);
        const bool active = index == selected;
        lv_obj_set_style_bg_color(row, lv_color_hex(active ? 0x17443f : 0x11263b), 0);
        lv_obj_set_style_border_color(row, lv_color_hex(active ? 0x42dfbd : 0x263b52), 0);
        const auto& device = status.devices[index];
        lv_label_set_text(bluetooth_names_[i],
                          device.name.empty() ? "Loa không có tên" : device.name.c_str());
    }
    if (status.devices.empty())
        lv_label_set_text(bluetooth_count_,
                          status.scanning ? "Đang tìm loa ở gần..." : "Chưa tìm thấy loa");
    else
        lv_label_set_text_fmt(bluetooth_count_, "%u/%u · chọn loa",
                              static_cast<unsigned>(selected + 1),
                              static_cast<unsigned>(status.devices.size()));
    if (bluetooth_touch_enabled_) {
        lv_label_set_text(bluetooth_hint_, status.devices.empty()
                                               ? "2 touch rescan · hold to exit"
                                               : "1 touch move · 2 touch connect\nHold to exit");
        lv_obj_set_style_text_color(bluetooth_hint_, lv_color_hex(0xffd166), 0);
    } else {
        lv_label_set_text(bluetooth_hint_, status.devices.empty()
                                               ? "BOOT: quét lại\nGiữ VOL- để thoát"
                                               : "VOL +/- chọn · BOOT nối\nGiữ VOL- để thoát");
    }
    ApplyUiMode();
}

void KyNangSoRobotDisplay::HideBluetooth() {
    DisplayLockGuard lock(this);
    if (!lock)
        return;
    bluetooth_active_ = false;
    if (bluetooth_spinner_) {
        lv_anim_delete(bluetooth_spinner_, nullptr);
        lv_obj_add_flag(bluetooth_spinner_, LV_OBJ_FLAG_HIDDEN);
    }
    ApplyUiMode();
}

bool KyNangSoRobotDisplay::IsBluetoothVisible() {
    DisplayLockGuard lock(this);
    return lock && GetUiMode() == UiMode::Bluetooth &&
           (!ota_overlay_ || lv_obj_has_flag(ota_overlay_, LV_OBJ_FLAG_HIDDEN));
}
