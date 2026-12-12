#include "display/tft/robot_market_bulletin_view.h"

#include <algorithm>

LV_FONT_DECLARE(robot_time_font_14);
LV_FONT_DECLARE(robot_oled_font_10);

namespace kynangso {
namespace {

constexpr std::array<uint32_t, kFootballBulletinMaxDates> kFixtureDateColors = {
    0xFFD166, 0x55D6FF, 0x8BE0A0, 0xFF8CB4, 0xFF9D6E, 0xB6A0FF, 0xF0E36D};

struct CategoryStyle {
    const char* title;
    uint32_t accent;
    uint32_t tint;
    uint32_t border;
    uint32_t surface_top;
    uint32_t surface_bottom;
    uint32_t row_primary;
    uint32_t row_secondary;
    bool show_vnd_header;
};

CategoryStyle StyleFor(const std::string& category) {
    if (category == "football")
        return {"BÓNG ĐÁ", 0xFF2882, 0x541E5D, 0x853A8D, 0x37003C,
                0x37003C,  0x541E5D, 0x45134A, false};
    if (category == "agriculture")
        return {"GIÁ NÔNG SẢN", 0x4ADE80, 0x123022, 0x244A36, 0x111D17,
                0x0B1410,       0x17271D, 0x121E17, true};
    if (category == "gold_silver")
        return {"GIÁ VÀNG", 0xFBBF24, 0x382A10, 0x57451B, 0x1E1A11,
                0x12110C,   0x292216, 0x201B12, true};
    if (category == "fuel")
        return {"GIÁ XĂNG DẦU", 0xFB923C, 0x3A2113, 0x58331D, 0x1E1712,
                0x12100E,       0x292016, 0x201912, true};
    return {"TỶ GIÁ NGOẠI TỆ", 0x38BDF8, 0x142D3D, 0x24465B, 0x111923,
            0x0B1119,          0x17232E, 0x121D27, false};
}

lv_obj_t* CreateLabel(lv_obj_t* parent, int x, int y, int width, int height, const lv_font_t* font,
                      uint32_t color, lv_label_long_mode_t long_mode) {
    auto* label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_size(label, width, height);
    lv_label_set_long_mode(label, long_mode);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_line_space(label, 1, 0);
    return label;
}

lv_obj_t* CreateShape(lv_obj_t* parent, int x, int y, int width, int height, uint32_t color,
                      int radius = 0) {
    auto* shape = lv_obj_create(parent);
    lv_obj_remove_style_all(shape);
    lv_obj_set_pos(shape, x, y);
    lv_obj_set_size(shape, width, height);
    lv_obj_set_style_bg_color(shape, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(shape, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(shape, radius, 0);
    lv_obj_remove_flag(shape, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(shape, LV_OBJ_FLAG_CLICKABLE);
    return shape;
}

template <size_t N>
void AddIconLine(lv_obj_t* parent, int x, int y, const lv_point_precise_t (&points)[N],
                 uint32_t color, int line_width = 2) {
    auto* line = lv_line_create(parent);
    lv_line_set_points(line, points, N);
    lv_obj_set_pos(line, x, y);
    lv_obj_set_style_line_width(line, line_width, 0);
    lv_obj_set_style_line_color(line, lv_color_hex(color), 0);
}

lv_obj_t* CreateOutlineShape(lv_obj_t* parent, int x, int y, int width, int height, uint32_t color,
                             int radius) {
    auto* shape = lv_obj_create(parent);
    lv_obj_remove_style_all(shape);
    lv_obj_set_pos(shape, x, y);
    lv_obj_set_size(shape, width, height);
    lv_obj_set_style_bg_opa(shape, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(shape, lv_color_hex(color), 0);
    lv_obj_set_style_border_width(shape, 2, 0);
    lv_obj_set_style_radius(shape, radius, 0);
    lv_obj_remove_flag(shape, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(shape, LV_OBJ_FLAG_CLICKABLE);
    return shape;
}

}  // namespace

RobotMarketBulletinView::RobotMarketBulletinView(int width, int height,
                                                 const lv_font_t* fallback_font)
    : width_(width), height_(height) {
    text_font_ = robot_time_font_14;
    text_font_.fallback = fallback_font;
    compact_font_ = robot_oled_font_10;
    compact_font_.fallback = fallback_font;
    Build();
}

RobotMarketBulletinView::~RobotMarketBulletinView() {
    StopScroll();
    if (root_ != nullptr)
        lv_obj_delete(root_);
}

void RobotMarketBulletinView::SetFont(const lv_font_t* fallback_font) {
    if (fallback_font == nullptr)
        return;

    text_font_ = robot_time_font_14;
    text_font_.fallback = fallback_font;
    compact_font_ = robot_oled_font_10;
    compact_font_.fallback = fallback_font;

    auto rebind_label = [](lv_obj_t* label, const lv_font_t* font) {
        if (label == nullptr)
            return;
        lv_obj_set_style_text_font(label, font, 0);
        lv_obj_refresh_self_size(label);
    };

    rebind_label(title_, &text_font_);
    rebind_label(sequence_, &compact_font_);
    rebind_label(updated_at_, football_mode_ ? &text_font_ : &compact_font_);
    rebind_label(currency_, football_standings_ ? &text_font_ : &compact_font_);
    for (auto* label : fixture_date_labels_)
        rebind_label(label, &compact_font_);

    if (rows_ != nullptr) {
        for (int32_t row_index = 0; row_index < lv_obj_get_child_count(rows_); ++row_index) {
            auto* row = lv_obj_get_child(rows_, row_index);
            if (lv_obj_check_type(row, &lv_label_class)) {
                rebind_label(row, &text_font_);
                continue;
            }

            for (int32_t label_index = 0; label_index < lv_obj_get_child_count(row);
                 ++label_index) {
                auto* label = lv_obj_get_child(row, label_index);
                if (lv_obj_check_type(label, &lv_label_class)) {
                    rebind_label(label, football_mode_ ? &text_font_ : &compact_font_);
                }
            }
        }
    }
}

void RobotMarketBulletinView::Build() {
    root_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(root_);
    lv_obj_set_pos(root_, 0, 0);
    lv_obj_set_size(root_, width_, height_);
    lv_obj_set_style_bg_color(root_, lv_color_hex(0x080B12), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    card_ = lv_obj_create(root_);
    lv_obj_remove_style_all(card_);
    lv_obj_set_pos(card_, 2, 2);
    lv_obj_set_size(card_, width_ - 4, height_ - 4);
    lv_obj_set_style_bg_color(card_, lv_color_hex(0x111923), 0);
    lv_obj_set_style_bg_grad_color(card_, lv_color_hex(0x0B1119), 0);
    lv_obj_set_style_bg_grad_dir(card_, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(card_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card_, lv_color_hex(0x293545), 0);
    lv_obj_set_style_border_width(card_, 1, 0);
    lv_obj_set_style_radius(card_, 10, 0);
    lv_obj_remove_flag(card_, LV_OBJ_FLAG_SCROLLABLE);

    icon_badge_ = CreateShape(card_, 6, 5, 26, 26, 0x142D3D, 8);
    title_ = CreateLabel(card_, 38, 5, width_ - 82, 20, &text_font_, 0xF4F8FC, LV_LABEL_LONG_DOT);
    sequence_ =
        CreateLabel(card_, width_ - 39, 8, 30, 14, &compact_font_, 0xC1D4E6, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(sequence_, LV_TEXT_ALIGN_RIGHT, 0);
    updated_at_ =
        CreateLabel(card_, 38, 23, width_ - 91, 13, &compact_font_, 0x91A9BE, LV_LABEL_LONG_DOT);
    for (auto& label : fixture_date_labels_) {
        label = CreateLabel(card_, 38, 22, width_ - 46, 16, &compact_font_, 0xFFF7FF,
                            LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_text(label, "");
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
    }
    currency_ =
        CreateLabel(card_, width_ - 48, 23, 38, 13, &compact_font_, 0x38BDF8, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(currency_, LV_TEXT_ALIGN_RIGHT, 0);
    divider_ = CreateShape(card_, 5, 38, width_ - 10, 1, 0x293545);

    rows_ = lv_obj_create(card_);
    lv_obj_remove_style_all(rows_);
    lv_obj_set_pos(rows_, 4, 41);
    lv_obj_set_size(rows_, width_ - 8, height_ - 46);
    lv_obj_set_style_bg_opa(rows_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(rows_, 0, 0);
    lv_obj_set_style_pad_row(rows_, 1, 0);
    lv_obj_set_flex_flow(rows_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(rows_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_add_flag(rows_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(rows_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(rows_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void RobotMarketBulletinView::BuildCategoryIcon(const std::string& category, uint32_t accent) {
    lv_obj_clean(icon_badge_);
    if (category == "agriculture") {
        static constexpr lv_point_precise_t stem[] = {{13, 21}, {13, 10}};
        static constexpr lv_point_precise_t left_leaf[] = {
            {13, 15}, {8, 13}, {6, 8}, {10, 7}, {13, 11}};
        static constexpr lv_point_precise_t right_leaf[] = {
            {13, 12}, {16, 7}, {20, 6}, {20, 10}, {13, 15}};
        AddIconLine(icon_badge_, 0, 0, stem, accent);
        AddIconLine(icon_badge_, 0, 0, left_leaf, accent);
        AddIconLine(icon_badge_, 0, 0, right_leaf, accent);
    } else if (category == "gold_silver") {
        auto* coin = CreateOutlineShape(icon_badge_, 5, 5, 16, 16, accent, 8);
        auto* inner = CreateOutlineShape(coin, 3, 3, 8, 8, accent, 4);
        lv_obj_set_style_border_width(inner, 1, 0);
    } else if (category == "fuel") {
        auto* pump = CreateOutlineShape(icon_badge_, 6, 4, 12, 17, accent, 2);
        CreateShape(pump, 2, 3, 5, 4, accent, 1);
        CreateShape(pump, 4, 15, 6, 2, accent, 1);
        static constexpr lv_point_precise_t hose[] = {{18, 7}, {21, 9}, {21, 16}, {19, 18}};
        AddIconLine(icon_badge_, 0, 0, hose, accent);
    } else if (category == "football") {
        CreateOutlineShape(icon_badge_, 5, 5, 16, 16, accent, 8);
        static constexpr lv_point_precise_t center[] = {{10, 8},  {14, 6}, {18, 9}, {17, 14},
                                                        {12, 17}, {8, 13}, {10, 8}};
        static constexpr lv_point_precise_t seam_left[] = {{10, 8}, {6, 7}};
        static constexpr lv_point_precise_t seam_right[] = {{18, 9}, {21, 7}};
        static constexpr lv_point_precise_t seam_bottom[] = {{12, 17}, {12, 21}};
        AddIconLine(icon_badge_, 0, 0, center, accent, 1);
        AddIconLine(icon_badge_, 0, 0, seam_left, accent, 1);
        AddIconLine(icon_badge_, 0, 0, seam_right, accent, 1);
        AddIconLine(icon_badge_, 0, 0, seam_bottom, accent, 1);
    } else {
        static constexpr lv_point_precise_t forward[] = {{5, 8}, {20, 8}};
        static constexpr lv_point_precise_t forward_head[] = {{16, 4}, {20, 8}, {16, 12}};
        static constexpr lv_point_precise_t reverse[] = {{20, 18}, {5, 18}};
        static constexpr lv_point_precise_t reverse_head[] = {{9, 14}, {5, 18}, {9, 22}};
        AddIconLine(icon_badge_, 0, 0, forward, accent);
        AddIconLine(icon_badge_, 0, 0, forward_head, accent);
        AddIconLine(icon_badge_, 0, 0, reverse, accent);
        AddIconLine(icon_badge_, 0, 0, reverse_head, accent);
    }
}

void RobotMarketBulletinView::SetTile(const MarketBulletinTile& tile, size_t index, size_t total) {
    football_mode_ = false;
    football_standings_ = false;
    const size_t row_count = std::min(tile.row_count, tile.rows.size());
    SetContent(tile.category, {}, tile.updated_at, tile.stale, tile.available, tile.rows.data(),
               row_count, index, total);
}

void RobotMarketBulletinView::SetFootball(const FootballBulletin& bulletin) {
    football_mode_ = true;
    football_standings_ = bulletin.layout == FootballBulletinLayout::Standings;
    SetContent("football", bulletin.title, bulletin.subtitle, false, false, nullptr, 0, 0, 1);
    lv_obj_clean(rows_);

    if (bulletin.layout == FootballBulletinLayout::Fixtures && bulletin.date_count > 0) {
        lv_obj_add_flag(updated_at_, LV_OBJ_FLAG_HIDDEN);
        const size_t date_count = std::min(bulletin.date_count, fixture_date_labels_.size());
        const int dates_width = width_ - 46;
        const int date_slot_width = dates_width / static_cast<int>(date_count);
        for (size_t i = 0; i < date_count; ++i) {
            auto* label = fixture_date_labels_[i];
            lv_obj_set_pos(label, 38 + static_cast<int>(i) * date_slot_width, 22);
            lv_obj_set_size(label, date_slot_width, 16);
            lv_label_set_text(label, bulletin.dates[i].c_str());
            lv_obj_set_style_text_color(label, lv_color_hex(kFixtureDateColors[i]), 0);
            lv_obj_clear_flag(label, LV_OBJ_FLAG_HIDDEN);
        }
    }

    const bool standings = bulletin.layout == FootballBulletinLayout::Standings;
    lv_obj_set_style_text_font(updated_at_, &text_font_, 0);
    if (standings) {
        lv_obj_set_size(updated_at_, width_ - 112, 20);
        lv_obj_set_pos(currency_, width_ - 69, 22);
        lv_obj_set_size(currency_, 59, 20);
        lv_obj_set_style_text_font(currency_, &text_font_, 0);
        lv_obj_set_style_text_color(currency_, lv_color_hex(0xF7E8F8), 0);
        lv_label_set_text(currency_, "P   PTS");
    } else {
        lv_obj_set_size(updated_at_, width_ - 55, 20);
        lv_obj_set_pos(currency_, width_ - 48, 22);
        lv_obj_set_size(currency_, 38, 20);
        lv_label_set_text(currency_, "");
    }

    const uint32_t row_primary = 0x541E5D;
    const uint32_t row_secondary = 0x45134A;
    const uint32_t primary_text = 0xFFF7FF;
    const int row_width = width_ - 16;
    const int row_height = standings                                             ? 32
                           : bulletin.layout == FootballBulletinLayout::Fixtures ? 32
                           : bulletin.layout == FootballBulletinLayout::Results  ? 30
                                                                                 : 28;

    auto create_label = [this](lv_obj_t* row, const std::string& text, int x, int y, int width,
                               int height, uint32_t color, lv_text_align_t align,
                               lv_label_long_mode_t mode) {
        auto* label = lv_label_create(row);
        lv_obj_set_pos(label, x, y);
        lv_obj_set_size(label, width, height);
        lv_label_set_long_mode(label, mode);
        lv_label_set_text(label, text.c_str());
        lv_obj_set_style_text_font(label, &text_font_, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
        lv_obj_set_style_text_align(label, align, 0);
        lv_obj_set_style_text_line_space(label, 0, 0);
        return label;
    };

    for (size_t i = 0; i < bulletin.row_count; ++i) {
        const auto& item = bulletin.rows[i];
        auto* row = lv_obj_create(rows_);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), row_height);
        lv_obj_set_style_bg_color(row, lv_color_hex(i % 2 == 0 ? row_primary : row_secondary), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row, 4, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        if (standings) {
            const int stats_width = 62;
            const int team_width = row_width - stats_width;
            create_label(row, item.left, 2, 1, team_width - 4, row_height - 2, primary_text,
                         LV_TEXT_ALIGN_LEFT, LV_LABEL_LONG_DOT);
            create_label(row, item.center, team_width, 0, 25, row_height, primary_text,
                         LV_TEXT_ALIGN_RIGHT, LV_LABEL_LONG_DOT);
            create_label(row, item.right, row_width - 34, 0, 30, row_height, primary_text,
                         LV_TEXT_ALIGN_RIGHT, LV_LABEL_LONG_DOT);
        } else if (bulletin.layout == FootballBulletinLayout::Results) {
            const int center_width = 44;
            const int team_width = (row_width - center_width) / 2;
            create_label(row, item.left, 2, 0, team_width - 4, row_height, primary_text,
                         LV_TEXT_ALIGN_RIGHT, LV_LABEL_LONG_DOT);
            create_label(row, item.center, team_width, 0, center_width, row_height, primary_text,
                         LV_TEXT_ALIGN_CENTER, LV_LABEL_LONG_DOT);
            create_label(row, item.right, team_width + center_width + 2, 0, team_width - 4,
                         row_height, primary_text, LV_TEXT_ALIGN_LEFT, LV_LABEL_LONG_DOT);
        } else if (bulletin.layout == FootballBulletinLayout::Fixtures) {
            const int center_width = 56;
            const int team_width = (row_width - center_width) / 2;
            const uint32_t time_color =
                bulletin.date_count > 0 && item.date_index < kFixtureDateColors.size()
                    ? kFixtureDateColors[item.date_index]
                    : primary_text;
            create_label(row, item.left, 2, 0, team_width - 4, row_height, primary_text,
                         LV_TEXT_ALIGN_RIGHT, LV_LABEL_LONG_DOT);
            create_label(row, item.center, team_width, 1, center_width, row_height - 2, time_color,
                         LV_TEXT_ALIGN_CENTER, LV_LABEL_LONG_DOT);
            create_label(row, item.right, team_width + center_width + 2, 0, team_width - 4,
                         row_height, primary_text, LV_TEXT_ALIGN_LEFT, LV_LABEL_LONG_DOT);
        } else {
            const int value_width = 76;
            create_label(row, item.left, 3, 0, row_width - value_width - 8, row_height,
                         primary_text, LV_TEXT_ALIGN_LEFT, LV_LABEL_LONG_DOT);
            create_label(row, item.right, row_width - value_width - 3, 0, value_width, row_height,
                         primary_text, LV_TEXT_ALIGN_RIGHT, LV_LABEL_LONG_DOT);
        }
    }
    StartScroll();
}

void RobotMarketBulletinView::SetContent(const std::string& category, const std::string& title,
                                         const std::string& updated_at, bool stale, bool available,
                                         const DisplayBulletinRow* rows, size_t row_count,
                                         size_t index, size_t total) {
    StopScroll();
    const CategoryStyle style = StyleFor(category);
    const bool football = category == "football";
    lv_obj_clear_flag(updated_at_, LV_OBJ_FLAG_HIDDEN);
    for (auto* label : fixture_date_labels_)
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_pad_row(rows_, football ? 0 : 1, 0);
    lv_obj_set_style_bg_color(root_, lv_color_hex(football ? 0x37003C : 0x080B12), 0);
    if (football) {
        lv_obj_set_pos(title_, 38, 2);
        lv_obj_set_pos(updated_at_, 38, 22);
        lv_obj_set_style_text_font(updated_at_, &text_font_, 0);
        lv_obj_set_pos(divider_, 5, 44);
        lv_obj_set_pos(rows_, 4, 47);
        lv_obj_set_size(rows_, width_ - 8, height_ - 52);
    } else {
        lv_obj_set_pos(title_, 38, 5);
        lv_obj_set_pos(updated_at_, 38, 23);
        lv_obj_set_style_text_font(updated_at_, &compact_font_, 0);
        lv_obj_set_pos(divider_, 5, 38);
        lv_obj_set_pos(rows_, 4, 41);
        lv_obj_set_size(rows_, width_ - 8, height_ - 46);
    }
    lv_obj_set_style_bg_color(card_, lv_color_hex(style.surface_top), 0);
    lv_obj_set_style_bg_grad_color(card_, lv_color_hex(style.surface_bottom), 0);
    lv_obj_set_style_border_color(card_, lv_color_hex(style.border), 0);
    lv_obj_set_style_bg_color(icon_badge_, lv_color_hex(style.tint), 0);
    lv_obj_set_style_bg_color(divider_, lv_color_hex(style.border), 0);
    BuildCategoryIcon(category, style.accent);
    lv_label_set_text(title_, title.empty() ? style.title : title.c_str());
    lv_label_set_text_fmt(sequence_, "%u/%u", static_cast<unsigned>(index + 1),
                          static_cast<unsigned>(total));
    std::string update_text;
    if (!updated_at.empty()) {
        if (category == "football")
            update_text = updated_at;
        else
            update_text =
                stale ? "C\u0168 \u00b7 " + updated_at : "C\u1EACP NH\u1EACT " + updated_at;
    }
    lv_label_set_text(updated_at_, update_text.c_str());
    lv_obj_set_style_text_color(updated_at_, lv_color_hex(stale ? 0xFCD34D : 0x91A9BE), 0);
    lv_label_set_text(currency_, style.show_vnd_header ? "VND" : "");
    lv_obj_set_style_text_color(currency_, lv_color_hex(style.accent), 0);

    lv_obj_clean(rows_);
    lv_obj_scroll_to_y(rows_, 0, LV_ANIM_OFF);
    if (!available || row_count == 0 || rows == nullptr) {
        auto* empty = lv_label_create(rows_);
        lv_obj_set_width(empty, LV_PCT(100));
        lv_obj_set_style_text_font(empty, &text_font_, 0);
        lv_obj_set_style_text_color(empty, lv_color_hex(0xD7E3EE), 0);
        lv_label_set_long_mode(empty, LV_LABEL_LONG_DOT);
        lv_label_set_text(empty, "Ch\u01b0a c\u00f3 d\u1eef li\u1ec7u.");
        return;
    }

    for (size_t i = 0; i < row_count; ++i) {
        auto* row = lv_obj_create(rows_);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), 28);
        lv_obj_set_style_bg_color(
            row, lv_color_hex(i % 2 == 0 ? style.row_primary : style.row_secondary), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row, 4, 0);
        lv_obj_set_style_pad_hor(row, 3, 0);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        auto* label = lv_label_create(row);
        const int row_content_width = width_ - 16;
        lv_obj_set_size(label, row_content_width * 44 / 100, 14);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 3, 0);
        lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
        lv_label_set_text(label, rows[i].label.c_str());
        lv_obj_set_style_text_font(label, &compact_font_, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(0xD5E2EE), 0);

        auto* value = lv_label_create(row);
        lv_obj_set_size(value, row_content_width * 52 / 100, 14);
        lv_obj_align(value, LV_ALIGN_RIGHT_MID, -3, 0);
        lv_label_set_long_mode(value, LV_LABEL_LONG_DOT);
        std::string display_value = rows[i].value;
        if (style.show_vnd_header) {
            const size_t currency = display_value.find(" VND");
            if (currency != std::string::npos)
                display_value.erase(currency, 4);
        }
        lv_label_set_text(value, display_value.c_str());
        lv_obj_set_style_text_font(value, &compact_font_, 0);
        lv_obj_set_style_text_color(value, lv_color_hex(style.accent), 0);
        lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_RIGHT, 0);
    }
    StartScroll();
}

void RobotMarketBulletinView::SetVisible(bool visible) {
    if (root_ == nullptr)
        return;
    if (visible) {
        lv_obj_remove_flag(root_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(root_);
        if (scroll_timer_ != nullptr)
            lv_timer_resume(scroll_timer_);
        else
            StartScroll();
    } else {
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
        if (scroll_timer_ != nullptr)
            lv_timer_pause(scroll_timer_);
    }
}

void RobotMarketBulletinView::StopScroll() {
    if (scroll_timer_ != nullptr) {
        lv_timer_delete(scroll_timer_);
        scroll_timer_ = nullptr;
    }
    scroll_index_ = 0;
    first_scroll_index_ = 0;
}

void RobotMarketBulletinView::StartScroll() {
    // LVGL skips layout for hidden objects. Measure after the tile becomes visible.
    if (lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN))
        return;
    lv_obj_update_layout(rows_);
    if (lv_obj_get_scroll_bottom(rows_) <= 0)
        return;
    const int32_t viewport_height = lv_obj_get_height(rows_);
    const size_t row_count = lv_obj_get_child_count(rows_);
    while (first_scroll_index_ < row_count) {
        lv_obj_t* row = lv_obj_get_child(rows_, static_cast<int32_t>(first_scroll_index_));
        if (row == nullptr || lv_obj_get_y(row) + lv_obj_get_height(row) > viewport_height)
            break;
        ++first_scroll_index_;
    }
    if (first_scroll_index_ >= row_count)
        return;
    scroll_index_ = first_scroll_index_;
    scroll_timer_ = lv_timer_create(OnScrollTimer, 950, this);
}

void RobotMarketBulletinView::OnScrollTimer(lv_timer_t* timer) {
    auto* self = static_cast<RobotMarketBulletinView*>(lv_timer_get_user_data(timer));
    if (self == nullptr || self->root_ == nullptr || self->rows_ == nullptr ||
        lv_obj_has_flag(self->root_, LV_OBJ_FLAG_HIDDEN))
        return;
    const size_t row_count = lv_obj_get_child_count(self->rows_);
    if (row_count == 0)
        return;
    if (self->scroll_index_ >= row_count) {
        lv_obj_scroll_to_y(self->rows_, 0, LV_ANIM_ON);
        self->scroll_index_ = self->first_scroll_index_;
        return;
    }
    lv_obj_t* row = lv_obj_get_child(self->rows_, static_cast<int32_t>(self->scroll_index_++));
    if (row != nullptr)
        lv_obj_scroll_to_view(row, LV_ANIM_ON);
}

}  // namespace kynangso
