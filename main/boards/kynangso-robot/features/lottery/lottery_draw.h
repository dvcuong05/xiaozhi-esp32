#ifndef KYNANGSO_ROBOT_LOTTERY_DRAW_H_
#define KYNANGSO_ROBOT_LOTTERY_DRAW_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace kynangso {

enum class LotteryDrawMode : uint8_t { Result, Lucky };
enum class LotteryDrawGame : uint8_t { Province, Mega645, Power655 };
enum class LotteryDrawOutcome : uint8_t { Results, Win, NoWin };

struct LotteryDraw {
    LotteryDrawMode mode = LotteryDrawMode::Result;
    LotteryDrawGame game = LotteryDrawGame::Mega645;
    LotteryDrawOutcome outcome = LotteryDrawOutcome::Results;
    std::array<uint8_t, 6> numbers{};
    size_t number_count = 0;
    bool has_special_number = false;
    uint8_t special_number = 0;
    std::string title;
    std::string subtitle;
    std::string status_text;
};

}  // namespace kynangso

#endif  // KYNANGSO_ROBOT_LOTTERY_DRAW_H_
