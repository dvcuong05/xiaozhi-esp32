#ifndef KYNANGSO_ROBOT_MARKET_BULLETIN_VIEW_H_
#define KYNANGSO_ROBOT_MARKET_BULLETIN_VIEW_H_

#include <lvgl.h>

#include "features/football/football_bulletin.h"
#include "features/market/market_bulletin.h"

namespace kynangso {

class RobotMarketBulletinView {
public:
    RobotMarketBulletinView(int width, int height, const lv_font_t* fallback_font);
    ~RobotMarketBulletinView();

    RobotMarketBulletinView(const RobotMarketBulletinView&) = delete;
    RobotMarketBulletinView& operator=(const RobotMarketBulletinView&) = delete;

    void SetTile(const MarketBulletinTile& tile, size_t index, size_t total);
    void SetFootball(const FootballBulletin& bulletin);
    void SetFont(const lv_font_t* fallback_font);
    void SetVisible(bool visible);

private:
    int width_;
    int height_;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* card_ = nullptr;
    lv_obj_t* icon_badge_ = nullptr;
    lv_obj_t* title_ = nullptr;
    lv_obj_t* sequence_ = nullptr;
    lv_obj_t* updated_at_ = nullptr;
    std::array<lv_obj_t*, kFootballBulletinMaxDates> fixture_date_labels_{};
    lv_obj_t* currency_ = nullptr;
    lv_obj_t* divider_ = nullptr;
    lv_obj_t* rows_ = nullptr;
    lv_timer_t* scroll_timer_ = nullptr;
    size_t scroll_index_ = 0;
    size_t first_scroll_index_ = 0;
    bool football_mode_ = false;
    bool football_standings_ = false;
    lv_font_t text_font_{};
    lv_font_t compact_font_{};

    void Build();
    void BuildCategoryIcon(const std::string& category, uint32_t accent);
    void SetContent(const std::string& category, const std::string& title,
                    const std::string& updated_at, bool stale, bool available,
                    const DisplayBulletinRow* rows, size_t row_count, size_t index, size_t total);
    void StopScroll();
    void StartScroll();
    static void OnScrollTimer(lv_timer_t* timer);
};

}  // namespace kynangso

#endif  // KYNANGSO_ROBOT_MARKET_BULLETIN_VIEW_H_
