#include "display/tft/robot_lottery_draw_view.h"

#include <esp_random.h>

#include <algorithm>
#include <cctype>
#include <utility>

LV_FONT_DECLARE(robot_time_font_14);
LV_FONT_DECLARE(robot_info_bold_20);
LV_FONT_DECLARE(robot_info_bold_36);
LV_FONT_DECLARE(robot_info_bold_48);

namespace kynangso {
namespace {
constexpr uint32_t kGold = 0xF5C451;
constexpr uint32_t kGoldBright = 0xFFE28A;
constexpr uint32_t kGoldDark = 0x3A2C12;
constexpr uint32_t kCardTop = 0x142337;
constexpr uint32_t kCardBottom = 0x091321;

lv_obj_t* CreateCell(lv_obj_t* parent, int x, int y, int width, int height) {
    auto* cell = lv_obj_create(parent);
    lv_obj_remove_style_all(cell);
    lv_obj_set_pos(cell, x, y);
    lv_obj_set_size(cell, width, height);
    lv_obj_set_style_bg_color(cell, lv_color_hex(0x171A20), 0);
    lv_obj_set_style_bg_grad_color(cell, lv_color_hex(kGoldDark), 0);
    lv_obj_set_style_bg_grad_dir(cell, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(cell, lv_color_hex(0x8A6A21), 0);
    lv_obj_set_style_border_width(cell, 2, 0);
    lv_obj_set_style_radius(cell, 6, 0);
    lv_obj_remove_flag(cell, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(cell, LV_OBJ_FLAG_CLICKABLE);
    return cell;
}

lv_obj_t* CreateCenteredLabel(lv_obj_t* parent, int width, int height, const lv_font_t* font,
                              uint32_t color) {
    auto* label = lv_label_create(parent);
    lv_obj_set_size(label, width, height);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(label, 0, 0);
    lv_obj_center(label);
    return label;
}

int GridCellHeight(int height) { return std::min(58, std::max(42, (height - 154) / 2)); }

int GridFirstRowY(int height) { return height < 280 ? 54 : 63; }

int GridSecondRowY(int height) { return GridFirstRowY(height) + GridCellHeight(height) + 7; }

int SpecialCellY(int height) { return GridSecondRowY(height) + GridCellHeight(height) + 7; }

constexpr int kSpecialCellHeight = 39;

std::string FormatPrizeLabel(const std::string& label) {
    std::string normalized;
    normalized.reserve(label.size());
    for (unsigned char ch : label) {
        if (std::isalnum(ch))
            normalized.push_back(static_cast<char>(std::tolower(ch)));
    }

    if (normalized == "db" || normalized == "gdb" || normalized == "g0" || normalized == "0" ||
        normalized == "dacbiet" || normalized == "giaidb" || normalized == "giaidacbiet" ||
        normalized == "special" || normalized == "jackpot")
        return "ĐẶC BIỆT";

    static constexpr const char* kVietnameseRanks[] = {
        "", "GIẢI I", "GIẢI 2", "GIẢI 3", "GIẢI 4", "GIẢI 5", "GIẢI 6", "GIẢI 7", "GIẢI 8"};
    static constexpr const char* kRankAliases[][5] = {
        {nullptr, nullptr, nullptr, nullptr, nullptr}, {"g1", "giai1", "1", "nhat", "first"},
        {"g2", "giai2", "2", "nhi", "second"},         {"g3", "giai3", "3", "ba", "third"},
        {"g4", "giai4", "4", "tu", "fourth"},          {"g5", "giai5", "5", "nam", "fifth"},
        {"g6", "giai6", "6", "sau", "sixth"},          {"g7", "giai7", "7", "bay", "seventh"},
        {"g8", "giai8", "8", "tam", "eighth"},
    };
    for (size_t rank = 1; rank <= 8; ++rank) {
        for (const char* alias : kRankAliases[rank]) {
            if (normalized == alias)
                return kVietnameseRanks[rank];
        }
    }

    std::string uppercase = label;
    std::transform(uppercase.begin(), uppercase.end(), uppercase.begin(), [](unsigned char ch) {
        return ch < 0x80 ? static_cast<char>(std::toupper(ch)) : static_cast<char>(ch);
    });
    return uppercase;
}

std::string FormatVietnameseDate(const std::string& date) {
    if (date.size() == 10 && date[4] == '-' && date[7] == '-')
        return date.substr(8, 2) + "-" + date.substr(5, 2) + "-" + date.substr(0, 4);
    return date;
}

const lv_font_t* GridNumberFont(int cell_height) {
    return cell_height >= 47 ? &robot_info_bold_36 : &robot_info_bold_20;
}

int GridNumberLabelHeight(int cell_height) { return cell_height >= 47 ? 47 : 26; }
}  // namespace

RobotLotteryDrawView::RobotLotteryDrawView(int width, int height, const lv_font_t* fallback_font,
                                           std::function<void()> on_finished)
    : width_(width), height_(height), on_finished_(std::move(on_finished)) {
    text_font_ = robot_time_font_14;
    text_font_.fallback = fallback_font;
    fallback_font_ = fallback_font;
    Build();
    timer_ = lv_timer_create(OnTimer, kFramePeriodMs, this);
    if (timer_ != nullptr)
        lv_timer_pause(timer_);
}

RobotLotteryDrawView::~RobotLotteryDrawView() {
    if (timer_ != nullptr)
        lv_timer_delete(timer_);
    if (root_ != nullptr)
        lv_obj_delete(root_);
}

void RobotLotteryDrawView::Build() {
    root_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(root_);
    lv_obj_set_pos(root_, 0, 0);
    lv_obj_set_size(root_, width_, height_);
    lv_obj_set_style_bg_color(root_, lv_color_hex(0x070D17), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_CLICKABLE);

    card_ = lv_obj_create(root_);
    lv_obj_remove_style_all(card_);
    lv_obj_set_pos(card_, 3, 3);
    lv_obj_set_size(card_, width_ - 6, height_ - 6);
    lv_obj_set_style_bg_color(card_, lv_color_hex(kCardTop), 0);
    lv_obj_set_style_bg_grad_color(card_, lv_color_hex(kCardBottom), 0);
    lv_obj_set_style_bg_grad_dir(card_, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(card_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card_, lv_color_hex(0x7B5F23), 0);
    lv_obj_set_style_border_width(card_, 2, 0);
    lv_obj_set_style_radius(card_, 11, 0);
    lv_obj_remove_flag(card_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(card_, LV_OBJ_FLAG_CLICKABLE);

    title_ = lv_label_create(card_);
    lv_obj_set_pos(title_, 10, 8);
    lv_obj_set_size(title_, width_ - 26, 24);
    lv_label_set_long_mode(title_, LV_LABEL_LONG_DOT);
    lv_label_set_text(title_, "Vietlott");
    lv_obj_set_style_text_font(title_, &robot_info_bold_20, 0);
    lv_obj_set_style_text_color(title_, lv_color_hex(kGoldBright), 0);

    subtitle_ = lv_label_create(card_);
    lv_obj_set_pos(subtitle_, 10, 32);
    lv_obj_set_size(subtitle_, width_ - 26, 18);
    lv_label_set_long_mode(subtitle_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(subtitle_, &text_font_, 0);
    lv_obj_set_style_text_color(subtitle_, lv_color_hex(0xC8D4E3), 0);

    status_ = lv_label_create(card_);
    lv_obj_set_pos(status_, 8, height_ - 32);
    lv_obj_set_size(status_, width_ - 16, 20);
    lv_label_set_long_mode(status_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(status_, &text_font_, 0);
    lv_obj_set_style_text_color(status_, lv_color_hex(kGold), 0);
    lv_obj_set_style_text_align(status_, LV_TEXT_ALIGN_CENTER, 0);

    const int side_padding = 10;
    const int gap = 7;
    const int cell_width = (width_ - side_padding * 2 - gap * 2) / 3;
    const int cell_height = GridCellHeight(height_);
    const int first_row_y = GridFirstRowY(height_);
    const int second_row_y = GridSecondRowY(height_);
    for (size_t index = 0; index < number_cells_.size(); ++index) {
        const int column = static_cast<int>(index % 3);
        const int row = static_cast<int>(index / 3);
        const int x = side_padding + column * (cell_width + gap);
        const int y = row == 0 ? first_row_y : second_row_y;
        number_cells_[index] = CreateCell(card_, x, y, cell_width, cell_height);
        number_labels_[index] = CreateCenteredLabel(number_cells_[index], cell_width - 4,
                                                    GridNumberLabelHeight(cell_height),
                                                    GridNumberFont(cell_height), kGoldBright);
        number_text_[index] = {'0', '0', '\0'};
        lv_label_set_text_static(number_labels_[index], number_text_[index].data());
        lv_obj_add_flag(number_cells_[index], LV_OBJ_FLAG_HIDDEN);
    }

    const int special_y = SpecialCellY(height_);
    const int special_width = std::min(width_ - 40, 142);
    special_cell_ = CreateCell(card_, (width_ - special_width) / 2, special_y, special_width,
                               kSpecialCellHeight);
    lv_obj_set_style_bg_color(special_cell_, lv_color_hex(0x2D2412), 0);
    auto* special_caption = lv_label_create(special_cell_);
    lv_obj_set_pos(special_caption, 6, (kSpecialCellHeight - 18) / 2);
    lv_obj_set_size(special_caption, special_width - 48, 18);
    lv_label_set_text(special_caption, "ĐẶC BIỆT");
    lv_obj_set_style_text_font(special_caption, &text_font_, 0);
    lv_obj_set_style_text_color(special_caption, lv_color_hex(kGold), 0);
    lv_obj_set_style_text_align(special_caption, LV_TEXT_ALIGN_LEFT, 0);
    special_label_ = lv_label_create(special_cell_);
    lv_obj_set_pos(special_label_, special_width - 44, (kSpecialCellHeight - 31) / 2);
    lv_obj_set_size(special_label_, 38, 31);
    lv_obj_set_style_text_font(special_label_, &robot_info_bold_20, 0);
    lv_obj_set_style_text_color(special_label_, lv_color_hex(kGoldBright), 0);
    lv_obj_set_style_text_align(special_label_, LV_TEXT_ALIGN_CENTER, 0);
    number_text_[6] = {'0', '0', '\0'};
    lv_label_set_text_static(special_label_, number_text_[6].data());
    lv_obj_add_flag(special_cell_, LV_OBJ_FLAG_HIDDEN);

    table_ = lv_obj_create(card_);
    lv_obj_remove_style_all(table_);
    lv_obj_set_pos(table_, 8, 52);
    lv_obj_set_size(table_, width_ - 32, height_ - 90);
    body_ = lv_table_create(table_);
    lv_obj_set_pos(body_, 0, 0);
    lv_obj_set_width(body_, width_ - 36);
    lv_table_set_column_count(body_, 2);
    lv_table_set_row_count(body_, 1);
    lv_table_set_column_width(body_, 0, 78);
    lv_table_set_column_width(body_, 1, std::max(96, width_ - 114));
    lv_table_set_cell_value(body_, 0, 0, "GIẢI");
    lv_table_set_cell_value(body_, 0, 1, "KẾT QUẢ");
    lv_obj_set_style_bg_color(body_, lv_color_hex(0x17314B), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(body_, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_border_color(body_, lv_color_hex(0x45617A), LV_PART_ITEMS);
    lv_obj_set_style_border_width(body_, 1, LV_PART_ITEMS);
    lv_obj_set_style_pad_hor(body_, 4, LV_PART_ITEMS);
    lv_obj_set_style_pad_ver(body_, 1, LV_PART_ITEMS);
    lv_obj_set_style_text_font(body_, &text_font_, LV_PART_ITEMS);
    lv_obj_set_style_text_color(body_, lv_color_white(), LV_PART_ITEMS);
    lv_obj_add_flag(table_, LV_OBJ_FLAG_HIDDEN);
    for (auto& spark : sparks_) {
        spark = lv_obj_create(card_);
        lv_obj_remove_style_all(spark);
        lv_obj_set_size(spark, 3, 3);
        lv_obj_set_style_bg_opa(spark, LV_OPA_COVER, 0);
        lv_obj_add_flag(spark, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void RobotLotteryDrawView::SetFont(const lv_font_t* font) {
    fallback_font_ = font;
    text_font_ = robot_time_font_14;
    text_font_.fallback = fallback_font_;
    if (subtitle_ != nullptr)
        lv_obj_set_style_text_font(subtitle_, &text_font_, 0);
    if (status_ != nullptr)
        lv_obj_set_style_text_font(status_, &text_font_, 0);
    if (special_cell_ != nullptr) {
        auto* caption = lv_obj_get_child(special_cell_, 0);
        if (caption != nullptr)
            lv_obj_set_style_text_font(caption, &text_font_, 0);
    }
}

bool RobotLotteryDrawView::Start(LotteryDraw draw) {
    if (root_ == nullptr || timer_ == nullptr || draw.title.empty() ||
        (draw.pages.empty() && draw.number_count != 1 && draw.number_count != 6))
        return false;

    lv_obj_add_flag(table_, LV_OBJ_FLAG_HIDDEN);
    Celebrate(0, 0);
    draw_ = std::move(draw);
    frame_ = 0;
    slot_count_ = draw_.number_count + (draw_.has_special_number ? 1 : 0);
    switch (draw_.game) {
        case LotteryDrawGame::Mega645:
            rolling_max_ = 45;
            break;
        case LotteryDrawGame::Power655:
            rolling_max_ = 55;
            break;
        case LotteryDrawGame::Province:
            rolling_max_ = 99;
            break;
    }
    active_ = true;

    lv_label_set_text(title_, draw_.title.c_str());
    lv_label_set_text(subtitle_, draw_.subtitle.c_str());
    if (draw_.subtitle.empty())
        lv_obj_add_flag(subtitle_, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_remove_flag(subtitle_, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(status_, draw_.status_text.c_str());
    uint32_t status_color = kGold;
    if (draw_.mode == LotteryDrawMode::Lucky)
        status_color = 0xF6D889;
    else if (draw_.outcome == LotteryDrawOutcome::Win)
        status_color = 0x4ADE80;
    else if (draw_.outcome == LotteryDrawOutcome::NoWin)
        status_color = 0xFDA4AF;
    lv_obj_set_style_text_color(status_, lv_color_hex(status_color), 0);

    for (size_t index = 0; index < number_cells_.size(); ++index) {
        if (index < draw_.number_count) {
            lv_obj_remove_flag(number_cells_[index], LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_border_color(number_cells_[index], lv_color_hex(0x8A6A21), 0);
        } else {
            lv_obj_add_flag(number_cells_[index], LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (draw_.number_count == 1) {
        const int cell_width = std::min(width_ - 48, 132);
        const int cell_height = std::min(height_ - 104, 108);
        lv_obj_set_pos(number_cells_[0], (width_ - cell_width) / 2,
                       (height_ - cell_height) / 2 - 6);
        lv_obj_set_size(number_cells_[0], cell_width, cell_height);
        lv_obj_set_style_text_font(number_labels_[0], &robot_info_bold_48, 0);
        lv_obj_set_size(number_labels_[0], cell_width - 8, 63);
        lv_obj_center(number_labels_[0]);
    } else {
        const int side_padding = 10;
        const int gap = 7;
        const int cell_width = (width_ - side_padding * 2 - gap * 2) / 3;
        const int cell_height = GridCellHeight(height_);
        const int first_row_y = GridFirstRowY(height_);
        const int second_row_y = GridSecondRowY(height_);
        for (size_t index = 0; index < draw_.number_count; ++index) {
            const int column = static_cast<int>(index % 3);
            const int row = static_cast<int>(index / 3);
            lv_obj_set_pos(number_cells_[index], side_padding + column * (cell_width + gap),
                           row == 0 ? first_row_y : second_row_y);
            lv_obj_set_size(number_cells_[index], cell_width, cell_height);
            lv_obj_set_size(number_labels_[index], cell_width - 4,
                            GridNumberLabelHeight(cell_height));
            lv_obj_set_style_text_font(number_labels_[index], GridNumberFont(cell_height), 0);
            lv_obj_center(number_labels_[index]);
        }
        const int special_y = SpecialCellY(height_);
        const int special_width = std::min(width_ - 40, 142);
        lv_obj_set_pos(special_cell_, (width_ - special_width) / 2, special_y);
        lv_obj_set_size(special_cell_, special_width, kSpecialCellHeight);
        lv_obj_set_pos(lv_obj_get_child(special_cell_, 0), 6, (kSpecialCellHeight - 18) / 2);
        lv_obj_set_size(lv_obj_get_child(special_cell_, 0), special_width - 48, 18);
        lv_obj_set_pos(special_label_, special_width - 44, (kSpecialCellHeight - 31) / 2);
        lv_obj_set_size(special_label_, 38, 31);
    }
    if (draw_.has_special_number)
        lv_obj_remove_flag(special_cell_, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(special_cell_, LV_OBJ_FLAG_HIDDEN);

    for (size_t index = 0; index < draw_.number_count; ++index) {
        SetNumber(index, 0);
        lv_obj_set_style_text_color(number_labels_[index], lv_color_hex(kGoldBright), 0);
    }
    if (draw_.has_special_number)
        SetNumber(6, 0);
    if (!draw_.pages.empty())
        UpdateFrame();
    lv_timer_set_period(timer_, kFramePeriodMs);
    lv_timer_reset(timer_);
    return true;
}

void RobotLotteryDrawView::SetVisible(bool visible) {
    if (root_ == nullptr)
        return;
    if (visible) {
        lv_obj_remove_flag(root_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(root_);
        if (active_ && timer_ != nullptr)
            lv_timer_resume(timer_);
    } else {
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
        if (timer_ != nullptr)
            lv_timer_pause(timer_);
    }
}

void RobotLotteryDrawView::SetNumber(size_t index, uint8_t value) {
    if (index >= number_text_.size())
        return;
    number_text_[index][0] = static_cast<char>('0' + value / 10);
    number_text_[index][1] = static_cast<char>('0' + value % 10);
    number_text_[index][2] = '\0';
    lv_obj_t* label = index == 6 ? special_label_ : number_labels_[index];
    if (label != nullptr)
        lv_obj_invalidate(label);
}

void RobotLotteryDrawView::Celebrate(int strength, unsigned tick) {
    static constexpr int dx[] = {0, 7, 10, 7, 0, -7, -10, -7}, dy[] = {-10, -7, 0, 7, 10, 7, 0, -7};
    for (unsigned i = 0; i < sparks_.size(); ++i) {
        auto spark = sparks_[i];
        unsigned burst = i / 8, phase = (tick + burst * 7) % 25;
        if (!strength || burst >= unsigned(strength == 2 ? 3 : 1) || phase > 19) {
            lv_obj_add_flag(spark, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(spark, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(spark,
                                  lv_color_hex(burst == 0   ? 0xFFD45C
                                               : burst == 1 ? 0xFF7197
                                                            : 0x57DBFF),
                                  0);
        lv_obj_set_pos(spark, (width_ - 12) * (1 + burst * 2) / 6 + dx[i % 8] * int(phase) / 6,
                       height_ / 3 + int(burst % 2) * height_ / 3 + dy[i % 8] * int(phase) / 6 +
                           int(phase * phase) / 80);
    }
}

void RobotLotteryDrawView::UpdateFrame() {
    if (!draw_.pages.empty()) {
        constexpr unsigned ticks = (15000 + kFramePeriodMs - 1) / kFramePeriodMs;
        unsigned index = frame_ / ticks, t = frame_ % ticks;
        if (index >= draw_.pages.size()) {
            active_ = false;
            lv_timer_pause(timer_);
            if (on_finished_)
                on_finished_();
            return;
        }
        const auto& page = draw_.pages[index];
        if (t == 0) {
            lv_obj_remove_flag(table_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(subtitle_, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(title_, page.name.c_str());
            const auto display_date = FormatVietnameseDate(page.date);
            lv_label_set_text(subtitle_, display_date.c_str());
            lv_table_set_row_count(body_, static_cast<uint32_t>(page.prizes.size() + 1));
            lv_table_set_cell_value(body_, 0, 0, "GIẢI");
            lv_table_set_cell_value(body_, 0, 1, "KẾT QUẢ");
            for (size_t row_index = 0; row_index < page.prizes.size(); ++row_index) {
                const auto& prize = page.prizes[row_index];
                const auto display_label = FormatPrizeLabel(prize.label);
                std::string values;
                for (size_t number_index = 0; number_index < prize.numbers.size(); ++number_index) {
                    if (number_index > 0)
                        values += number_index % 2 == 0 ? "\n" : "  ";
                    values += prize.numbers[number_index];
                }
                lv_table_set_cell_value(body_, static_cast<uint32_t>(row_index + 1), 0,
                                        display_label.c_str());
                lv_table_set_cell_value(body_, static_cast<uint32_t>(row_index + 1), 1,
                                        values.c_str());
            }
            lv_label_set_text_fmt(status_, "%s%u / %u",
                                  page.effect == 2 ? "Trúng đặc biệt!   "
                                  : page.effect    ? "Chúc mừng!   "
                                                   : "",
                                  index + 1, unsigned(draw_.pages.size()));
            lv_obj_update_layout(table_);
            lv_obj_scroll_to_y(table_, 0, LV_ANIM_OFF);
        }
        int overflow = std::max(0, int(lv_obj_get_height(body_) - lv_obj_get_height(table_)));
        lv_obj_scroll_to_y(
            table_, overflow * std::clamp(int(t) - 22, 0, int(ticks) - 44) / (int(ticks) - 44),
            LV_ANIM_OFF);
        Celebrate(t < 45 ? page.effect : 0, t);
        return;
    }
    if (draw_.outcome == LotteryDrawOutcome::Win &&
        frame_ >= kRollStartFrame + slot_count_ * kRollStepFrames)
        Celebrate(2, frame_);

    for (size_t index = 0; index < slot_count_; ++index) {
        const size_t stop_frame = kRollStartFrame + index * kRollStepFrames;
        const bool stopped = frame_ >= stop_frame;
        uint8_t value = 0;
        if (stopped) {
            value = index == 6 ? draw_.special_number : draw_.numbers[index];
        } else if (draw_.game == LotteryDrawGame::Province) {
            value = static_cast<uint8_t>(esp_random() % 100);
        } else {
            value = static_cast<uint8_t>(esp_random() % rolling_max_ + 1);
        }
        SetNumber(index, value);
        if (stopped) {
            lv_obj_t* cell = index == 6 ? special_cell_ : number_cells_[index];
            if (cell != nullptr)
                lv_obj_set_style_border_color(cell, lv_color_hex(kGoldBright), 0);
        }
    }

    const size_t finish_frame = kRollStartFrame + slot_count_ * kRollStepFrames + kFinalHoldFrames;
    if (frame_ >= finish_frame) {
        active_ = false;
        lv_timer_pause(timer_);
        if (on_finished_)
            on_finished_();
    }
}

void RobotLotteryDrawView::OnTimer(lv_timer_t* timer) {
    auto* view = static_cast<RobotLotteryDrawView*>(lv_timer_get_user_data(timer));
    if (view == nullptr || view->timer_ != timer || !view->active_ ||
        lv_obj_has_flag(view->root_, LV_OBJ_FLAG_HIDDEN))
        return;
    ++view->frame_;
    view->UpdateFrame();
}

}  // namespace kynangso
