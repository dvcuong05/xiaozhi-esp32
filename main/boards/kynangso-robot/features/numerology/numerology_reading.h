#pragma once

#include <string>

namespace kynangso {
struct NumerologyReading {
    int life_path = 0;
    int personal_day = 0;
    std::string headline;
    std::string profile;
    std::string suggestion;
    std::string lucky_color;
    std::string disclaimer;
};
}  // namespace kynangso
