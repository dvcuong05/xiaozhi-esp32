#ifndef KYNANGSO_FOOTBALL_BULLETIN_H_
#define KYNANGSO_FOOTBALL_BULLETIN_H_

#include <array>
#include <cstddef>
#include <string>

namespace kynangso {

inline constexpr size_t kFootballBulletinMaxRows = 20;
inline constexpr size_t kFootballBulletinMaxDates = 7;

enum class FootballBulletinLayout { Legacy, Standings, Results, Fixtures };

struct FootballBulletinRow {
    std::string left;
    std::string center;
    std::string right;
    bool left_winner = false;
    bool right_winner = false;
    size_t date_index = 0;
};

struct FootballBulletin {
    FootballBulletinLayout layout = FootballBulletinLayout::Legacy;
    std::string title;
    std::string subtitle;
    std::array<FootballBulletinRow, kFootballBulletinMaxRows> rows{};
    std::array<std::string, kFootballBulletinMaxDates> dates{};
    size_t row_count = 0;
    size_t date_count = 0;
};

}  // namespace kynangso

#endif  // KYNANGSO_FOOTBALL_BULLETIN_H_
