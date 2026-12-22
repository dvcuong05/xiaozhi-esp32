#ifndef KYNANGSO_ROBOT_INFO_SHUTTLE_VIEW_H_
#define KYNANGSO_ROBOT_INFO_SHUTTLE_VIEW_H_

#include <lvgl.h>

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "features/time/robot_time_service.h"
#include "features/wait_screen/wait_screen_pack.h"

namespace kynangso {

class RobotInfoShuttleView {
public:
    RobotInfoShuttleView(int width, int height, const lv_font_t* font, int calendar_theme = 0,
                         int weather_theme = 0);
    ~RobotInfoShuttleView();

    RobotInfoShuttleView(const RobotInfoShuttleView&) = delete;
    RobotInfoShuttleView& operator=(const RobotInfoShuttleView&) = delete;

    void SetFont(const lv_font_t* font);
    void SetColorThemes(int calendar_theme, int weather_theme);
    void ShowFace();
    void ShowCredit(const std::string& label, const std::string& heading);
    void ShowSchedule(const UpcomingScheduleList& schedules, const char* heading = "- TODO",
                      const char* title = "Calendar");
    void ShowWeather(const std::string& summary, const std::string& configured_location,
                     int icon_kind = -1, int humidity = -1, int wind_kmh = -1);
    void SetWaitScreenPack(std::shared_ptr<const WaitScreenPack> pack);
    void SetVisible(bool visible);

private:
    int width_;
    int height_;
    int calendar_theme_ = 0;
    int weather_theme_ = 0;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* face_page_ = nullptr;
    lv_obj_t* credit_page_ = nullptr;
    lv_obj_t* schedule_page_ = nullptr;
    lv_obj_t* weather_page_ = nullptr;
    lv_obj_t* schedule_title_ = nullptr;
    lv_obj_t* schedule_heading_ = nullptr;
    lv_obj_t* schedule_list_ = nullptr;
    std::vector<lv_obj_t*> schedule_rows_;
    struct PackLabel {
        std::string id;
        lv_obj_t* object = nullptr;
        std::string text;
    };
    struct FlipClockDigit {
        lv_obj_t* card = nullptr;
        std::array<lv_obj_t*, 7> segments{};
        std::string text;
        std::string pending;
        uint32_t color = 0xEAFBFF;
        bool animating = false;
    };
    std::vector<PackLabel> pack_labels_;
    FlipClockDigit pack_flip_digits_[4];
    bool pack_flip_clock_active_ = false;
    std::shared_ptr<const WaitScreenPack> wait_screen_pack_;
    lv_image_dsc_t wait_screen_image_{};
    lv_timer_t* pack_clock_timer_ = nullptr;
    lv_timer_t* schedule_scroll_timer_ = nullptr;
    std::size_t schedule_scroll_index_ = 0;
    std::size_t schedule_first_scroll_index_ = 0;
    lv_obj_t* weather_temperature_ = nullptr;
    lv_obj_t* weather_location_ = nullptr;
    lv_obj_t* weather_condition_ = nullptr;
    lv_obj_t* weather_footer_ = nullptr;
    lv_obj_t* weather_icon_sun_ = nullptr;
    lv_obj_t* weather_icon_cloud_ = nullptr;
    lv_obj_t* weather_icon_storm_ = nullptr;
    lv_obj_t* weather_icon_rain_group_ = nullptr;
    lv_obj_t* weather_icon_wind_group_ = nullptr;
    lv_obj_t* weather_icon_snow_ = nullptr;
    lv_obj_t* weather_icon_fog_ = nullptr;
    lv_obj_t* weather_icon_rain_[3] = {};
    lv_obj_t* weather_icon_storm_rain_[3] = {};
    lv_obj_t* weather_icon_flash_ = nullptr;
    lv_font_t text_font_{};
    lv_font_t title_font_{};
    const lv_font_t* large_font_ = nullptr;
    void SetWeatherIcon(int icon_kind);
    void StartWeatherAnimation();
    void StopWeatherAnimation();
    int weather_icon_kind_ = -1;
    bool weather_animation_active_ = false;
    std::string latest_weather_summary_;
    std::string latest_weather_location_;
    int latest_humidity_ = -1;
    int latest_wind_kmh_ = -1;
    int latest_weather_icon_ = -1;
    std::string latest_pack_temperature_;
    std::string latest_pack_location_;
    std::string latest_pack_condition_;

    void BuildSchedulePage();
    void BuildWeatherPage();
    void BuildPackedWeatherPage();
    void BuildPackFlipClock(const WaitScreenElement& element);
    void UpdatePackLabels(const std::string& temperature, const std::string& location,
                          const std::string& condition);
    void UpdatePackFlipClock(const char* time);
    static void SetPackFlipDigit(FlipClockDigit& digit, char value);
    static void StartPackFlipCollapse(FlipClockDigit& digit);
    void StopPackFlipAnimations();
    static void SetPackFlipScale(void* object, int32_t scale);
    static void OnPackFlipCollapseComplete(lv_anim_t* animation);
    static void OnPackFlipExpandComplete(lv_anim_t* animation);
    static void OnPackClockTimer(lv_timer_t* timer);
    void SelectPage(lv_obj_t* page);
    void StartScheduleScroll();
    void StopScheduleScroll();
    static void OnScheduleScrollTimer(lv_timer_t* timer);
};

}  // namespace kynangso

#endif  // KYNANGSO_ROBOT_INFO_SHUTTLE_VIEW_H_
