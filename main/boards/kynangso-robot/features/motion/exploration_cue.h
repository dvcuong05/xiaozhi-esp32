#ifndef KYNANGSO_ROBOT_EXPLORATION_CUE_H_
#define KYNANGSO_ROBOT_EXPLORATION_CUE_H_

#include <cstdint>

namespace kynangso {

enum class ExplorationCue : uint8_t {
    Scanning,
    Curious,
    Obstacle,
    Edge,
    Reversing,
    TurningLeft,
    TurningRight,
    Stopped,
    Playful,
    Surprised,
};

}  // namespace kynangso

#endif  // KYNANGSO_ROBOT_EXPLORATION_CUE_H_
