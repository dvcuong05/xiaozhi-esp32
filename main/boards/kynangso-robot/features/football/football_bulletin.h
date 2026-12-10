#ifndef KYNANGSO_FOOTBALL_BULLETIN_H_
#define KYNANGSO_FOOTBALL_BULLETIN_H_

#include "features/display/display_bulletin.h"

#include <array>
#include <cstddef>
#include <string>

namespace kynangso {

inline constexpr size_t kFootballBulletinMaxRows = 20;

struct FootballBulletin {
    std::string title;
    std::string subtitle;
    std::array<DisplayBulletinRow, kFootballBulletinMaxRows> rows{};
    size_t row_count = 0;
};

}  // namespace kynangso

#endif  // KYNANGSO_FOOTBALL_BULLETIN_H_
