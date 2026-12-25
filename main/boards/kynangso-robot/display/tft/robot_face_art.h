#ifndef KYNANGSO_ROBOT_FACE_ART_H_
#define KYNANGSO_ROBOT_FACE_ART_H_

#include "features/motion/exploration_cue.h"

#include <cmath>

enum class RobotEyesMode : unsigned char {
    Neutral,
    Listening,
    Speaking,
    Happy,
    Surprised,
    Sad,
    Angry,
    Sleepy,
    Confused,
    Boot,
    Laugh,
    Love,
    Dizzy,
    Distracted,
    Devil,
    Confident,
    Yawn,
    Playful,
    Delicious,
    Crying,
    Embarrassed,
    Cool,
    Exploring,
};

namespace kynangso::face_art {

constexpr unsigned kCyan = 0x0ABDE3;
constexpr unsigned kPink = 0xFF70AE;
constexpr unsigned kTear = 0x69D9FF;
constexpr unsigned kBlack = 0x000000;
constexpr float kPi = 3.14159265f;

// Fixed 240 x 144 design space. Both LVGL and the desktop preview consume
// these same primitives; rendering needs no frame buffer or per-frame heap.
template <typename Canvas>
void Curve(Canvas& c, float x, float y, float width, float depth, unsigned color = kCyan,
           float stroke = 5) {
    float px = x, py = y;
    for (int i = 1; i <= 10; ++i) {
        const float u = i / 10.0f;
        const float nx = x + width * u;
        const float ny = y + depth * 4 * u * (1 - u);
        c.Line(px, py, nx, ny, stroke, color);
        px = nx;
        py = ny;
    }
}

template <typename Canvas>
void Heart(Canvas& c, float x, float y, float size) {
    // Three primitives per heart, instead of dozens of scanline draw tasks.
    c.Box(x - size * 0.46f, y, size * 0.50f, size * 0.50f, size * 0.25f, kPink);
    c.Box(x - size * 0.04f, y, size * 0.50f, size * 0.50f, size * 0.25f, kPink);
    c.Triangle(x - size * 0.43f, y + size * 0.34f, x + size * 0.43f, y + size * 0.34f, x, y + size,
               kPink);
}

template <typename Canvas>
void Spiral(Canvas& c, float x, float y, float phase) {
    float px = x, py = y;
    for (int i = 1; i <= 32; ++i) {
        const float a = i * 0.40f + phase;
        const float r = i * 0.65f;
        const float nx = x + std::cos(a) * r;
        const float ny = y + std::sin(a) * r;
        c.Line(px, py, nx, ny, 4, kCyan);
        px = nx;
        py = ny;
    }
}

template <typename Canvas>
void Draw(Canvas& c, RobotEyesMode mode, unsigned frame, bool speaking,
          kynangso::ExplorationCue exploration_cue = kynangso::ExplorationCue::Scanning,
          int range_mm = 0) {
    const float t = frame * 0.04f;
    const float wave = std::sin(t * 3);
    float left_y = 48, right_y = 48, eye_h = 48, eye_w = 58;
    float gaze = 0;
    bool panels = true;
    // Blink late in the cycle: an emotion must be readable on its first frame.
    const unsigned blink = (frame + 72) % 153;
    bool can_blink = true;
    switch (mode) {
        case RobotEyesMode::Boot:
            eye_h = 4 + 44 * (frame < 36 ? frame / 36.0f : 1);
            left_y = right_y = 72 - eye_h / 2;
            can_blink = false;
            break;
        case RobotEyesMode::Neutral: {
            // At 25 fps: quick saccades, a curious hold, then settle back.
            // Keep the cycle bounded so long idle sessions retain precision.
            struct Pose {
                unsigned frame;
                float x, y, height, tilt;
            };
            static constexpr Pose poses[] = {
                {0, 0, 0, 48, 0},      {28, 0, 0, 48, 0},     {34, 12, -19, 52, -3},
                {67, 12, -19, 52, -3}, {73, -8, -15, 50, 3},  {94, -8, -15, 50, 3},
                {102, 0, 0, 48, 0},    {143, 0, 0, 48, 0},    {150, -13, 29, 35, 3},
                {187, -13, 29, 35, 3}, {193, 10, 25, 38, -3}, {216, 10, 25, 38, -3},
                {224, 0, 0, 48, 0},    {270, 0, 0, 48, 0},    {276, 15, -6, 44, -4},
                {305, 15, -6, 44, -4}, {313, 0, 0, 48, 0},    {350, 0, 0, 48, 0},
            };
            const unsigned phase = frame % 350;
            for (unsigned i = 1; i < sizeof(poses) / sizeof(poses[0]); ++i) {
                const auto& a = poses[i - 1];
                const auto& b = poses[i];
                if (phase > b.frame)
                    continue;
                float u = (phase - a.frame) / static_cast<float>(b.frame - a.frame);
                u = u * u * (3 - 2 * u);
                gaze = a.x + (b.x - a.x) * u;
                eye_h = a.height + (b.height - a.height) * u;
                const float y = a.y + (b.y - a.y) * u;
                const float tilt = a.tilt + (b.tilt - a.tilt) * u;
                left_y = 72 + y - eye_h / 2 + tilt;
                right_y = 72 + y - eye_h / 2 - tilt;
                break;
            }
            // Soft single blink, then a playful double blink after looking down.
            float openness = 1;
            static constexpr unsigned blink_starts[] = {112, 236, 245, 326};
            for (unsigned start : blink_starts) {
                if (phase >= start && phase < start + 7) {
                    const unsigned step = phase - start;
                    openness = step < 3 ? 1 - step / 3.0f : (step - 3) / 4.0f;
                }
            }
            const float closed_h = 4 + (eye_h - 4) * openness;
            left_y += (eye_h - closed_h) / 2;
            right_y += (eye_h - closed_h) / 2;
            eye_h = closed_h;
            can_blink = false;
            break;
        }
        case RobotEyesMode::Speaking:
            // Look, settle, then look the other way; brief pauses add intention.
            gaze = std::sin(t * 0.65f) * 7;
            left_y += std::sin(t * 1.3f) * 1.5f;
            right_y = left_y;
            break;
        case RobotEyesMode::Listening:
            eye_h = 54 + wave * 2;
            left_y = 43;
            right_y = 47;
            c.Box(41, 28, 42, 5, 2, kCyan);
            c.Box(151, 31, 34, 5, 2, kCyan);
            break;
        case RobotEyesMode::Happy:
        case RobotEyesMode::Laugh:
            panels = false;
            for (int side = 0; side < 2; ++side) {
                const float x = 69.0f + side * 102;
                const float y = 65 + (mode == RobotEyesMode::Laugh ? wave * 3 : wave);
                if (mode == RobotEyesMode::Laugh) {
                    const float direction = side == 0 ? 1 : -1;
                    c.Line(x - 23 * direction, y - 12, x + 14 * direction, y, 7, kCyan);
                    c.Line(x + 14 * direction, y, x - 23 * direction, y + 10, 7, kCyan);
                } else {
                    Curve(c, x - 25, y + 8, 50, -19, kCyan, 7);
                }
                c.Line(x - 17, 91, x - 11, 87, 3, kPink);
                c.Line(x - 6, 92, x, 88, 3, kPink);
            }
            break;
        case RobotEyesMode::Delicious:
            panels = false;
            for (int side = 0; side < 2; ++side) {
                const float x = 69.0f + side * 102;
                Curve(c, x - 24, 67 + wave * 1.5f, 48, -17, kCyan, 7);
                c.Line(x - 16, 91, x - 10, 87, 3, kPink);
                c.Line(x - 5, 92, x + 1, 88, 3, kPink);
            }
            break;
        case RobotEyesMode::Sad:
            eye_h = 26;
            left_y = right_y = 63;
            c.Line(44, 49, 85, 36, 5, kCyan);
            c.Line(155, 36, 196, 49, 5, kCyan);
            // One tear travels slowly down the cheek, then forms again.
            c.Box(87, 87 + (frame % 70) * 0.35f, 6, 11, 3, kTear);
            break;
        case RobotEyesMode::Crying: {
            panels = false;
            const float wobble = std::sin(t * 8) * 2;
            c.Line(42, 42, 87, 55, 5, kCyan);
            c.Line(153, 55, 198, 42, 5, kCyan);
            Curve(c, 44, 57, 48, 11, kCyan, 7);
            Curve(c, 148, 57, 48, 11, kCyan, 7);
            c.Box(62, 77 + (frame % 34) * 0.42f, 6, 14, 3, kTear);
            c.Box(172, 77 + ((frame + 17) % 34) * 0.42f, 6, 14, 3, kTear);
            c.Box(105, 100 + wobble, 30, 24, 14, kCyan);
            c.Box(112, 102 + wobble, 16, 15, 8, kBlack);
            break;
        }
        case RobotEyesMode::Embarrassed:
            left_y = 49;
            right_y = 53;
            eye_h = 30;
            gaze = 10;
            c.Line(43, 36, 85, 41, 4, kCyan);
            c.Line(155, 41, 195, 35, 4, kCyan);
            c.Line(38, 91, 59, 88, 4, kPink);
            c.Line(64, 90, 85, 94, 4, kPink);
            c.Line(155, 94, 176, 90, 4, kPink);
            c.Line(181, 88, 202, 91, 4, kPink);
            c.Box(202, 28 + (frame % 28) * 0.12f, 5, 8, 2, kTear);
            break;
        case RobotEyesMode::Cool:
            panels = false;
            c.Box(34, 45, 72, 42, 12, kCyan);
            c.Box(41, 52, 58, 28, 9, kBlack);
            c.Box(134, 45, 72, 42, 12, kCyan);
            c.Box(141, 52, 58, 28, 9, kBlack);
            c.Line(103, 57, 137, 57, 6, kCyan);
            c.Line(47, 56, 66, 74, 2, kTear);
            c.Line(147, 56, 166, 74, 2, kTear);
            break;
        case RobotEyesMode::Angry:
        case RobotEyesMode::Devil:
            panels = false;
            // Slanted, inward-pointing wedges rather than resized neutral eyes.
            c.Triangle(43, 50, 94, 68, 94, 83, kCyan);
            c.Triangle(43, 50, 94, 83, 43, 72, kCyan);
            c.Triangle(146, 68, 197, 50, 146, 83, kCyan);
            c.Triangle(197, 50, 197, 72, 146, 83, kCyan);
            c.Line(42, 36, 94, 55, 6, kCyan);
            c.Line(146, 55, 198, 36, 6, kCyan);
            if (mode == RobotEyesMode::Devil) {
                c.Line(44, 28, 37, 12, 7, kPink);
                c.Line(196, 28, 203, 12, 7, kPink);
            }
            break;
        case RobotEyesMode::Surprised:
            eye_w = 64;
            eye_h = 62 + wave * 3;
            left_y = 34;
            right_y = 38;
            c.Line(45, 24, 83, 20, 4, kCyan);
            c.Line(157, 20, 195, 24, 4, kCyan);
            break;
        case RobotEyesMode::Sleepy:
        case RobotEyesMode::Yawn:
            if (mode == RobotEyesMode::Yawn) {
                const unsigned phase = frame % 125;
                eye_h = phase < 25 ? 30 - phase : (phase > 100 ? phase - 94 : 6);
            } else {
                eye_h = 12 + wave * 3;
            }
            left_y = 69 + wave * 3;
            right_y = left_y + 3;
            can_blink = false;
            if (mode == RobotEyesMode::Sleepy) {
                const float y = 28 - (frame % 60) * 0.25f;
                c.Line(204, y, 216, y, 2, kCyan);
                c.Line(216, y, 204, y + 12, 2, kCyan);
                c.Line(204, y + 12, 216, y + 12, 2, kCyan);
            }
            break;
        case RobotEyesMode::Distracted:
            left_y = 55 + wave * 3;
            right_y = 58 - wave * 3;
            eye_h = 21;
            eye_w = 52;
            gaze = std::sin(t * 2) * 14;
            for (int dot = 0; dot < 3; ++dot)
                c.Box(104 + dot * 13, 27 - std::sin(t * 2 + dot) * 3, 5, 5, 2, kCyan);
            break;
        case RobotEyesMode::Confused:
            left_y = 43 + wave * 4;
            right_y = 63 - wave * 3;
            eye_w = 50;
            eye_h = 37;
            gaze = -5;
            c.Line(43, 30 + wave * 2, 85, 23, 5, kCyan);
            c.Line(155, 44, 190, 48, 4, kCyan);
            break;
        case RobotEyesMode::Love:
            panels = false;
            Heart(c, 69, 42 - wave * 2, 50 + wave * 2);
            Heart(c, 171, 42 + wave * 2, 50 - wave * 2);
            Heart(c, 205, 16 + (1 - std::sin(t * 2)) * 5, 12);
            break;
        case RobotEyesMode::Dizzy:
            panels = false;
            Spiral(c, 69, 67 + wave * 3, t * 3);
            Spiral(c, 171, 67 - wave * 3, -t * 3);
            break;
        case RobotEyesMode::Confident:
            panels = false;
            c.Box(38, 47, 65, 35, 9, kCyan);
            c.Box(137, 47, 65, 35, 9, kCyan);
            c.Line(103, 55, 137, 55, 6, kCyan);
            c.Line(44, 54, 58, 54, 3, kBlack);
            c.Line(143, 54, 157, 54, 3, kBlack);
            break;
        case RobotEyesMode::Playful:
            panels = false;
            c.Box(40, 43, 58, 49, 15, kCyan);
            c.Line(152, 53, 190, 65, 7, kCyan);
            c.Line(190, 65, 152, 77, 7, kCyan);
            break;
        case RobotEyesMode::Exploring: {
            panels = false;
            float vertical_gaze = std::sin(t * 0.85f) * 2.5f;
            gaze = std::sin(t * 1.3f) * 16;
            float eye_y = 39;
            float eye_height = 54;
            switch (exploration_cue) {
                case kynangso::ExplorationCue::Curious:
                    gaze = std::sin(t * 0.9f) * 8;
                    eye_y = 35 + std::sin(t * 1.2f) * 2;
                    eye_height = 58;
                    break;
                case kynangso::ExplorationCue::Obstacle:
                    gaze = std::sin(t * 2.1f) * 13;
                    eye_y = 34;
                    eye_height = 60;
                    vertical_gaze = -2;
                    break;
                case kynangso::ExplorationCue::Surprised:
                    gaze = std::sin(t * 3.2f) * 3;
                    eye_y = 28;
                    eye_height = 68;
                    vertical_gaze = -4;
                    break;
                case kynangso::ExplorationCue::Playful:
                    gaze = std::sin(t * 3.4f) * 14;
                    eye_y = 35 + std::sin(t * 2.3f) * 3;
                    eye_height = 50 + std::sin(t * 4.1f) * 5;
                    break;
                case kynangso::ExplorationCue::Edge:
                    gaze = std::sin(t * 1.7f) * 5;
                    vertical_gaze = 12;
                    eye_y = 37;
                    eye_height = 55;
                    break;
                case kynangso::ExplorationCue::Reversing:
                    gaze = std::sin(t * 0.7f) * 4;
                    vertical_gaze = 8;
                    eye_y = 42;
                    eye_height = 48;
                    break;
                case kynangso::ExplorationCue::TurningLeft:
                    gaze = -17;
                    eye_y = 38;
                    break;
                case kynangso::ExplorationCue::TurningRight:
                    gaze = 17;
                    eye_y = 38;
                    break;
                case kynangso::ExplorationCue::Scanning:
                case kynangso::ExplorationCue::Stopped:
                    break;
            }

            const float proximity =
                range_mm >= 20 && range_mm <= 500 ? (500 - range_mm) / 500.0f : 0.0f;
            const float pupil_width = 19 + proximity * 8;
            const float pupil_height = 24 + proximity * 7;
            const bool blink_now = can_blink && blink < 5;
            for (int side = 0; side < 2; ++side) {
                const float center_x = side == 0 ? 69.0f : 171.0f;
                const float bob = std::sin(t * 1.4f + side * 0.5f) * 1.5f;
                const float drawn_eye_height = blink_now ? 7.0f : eye_height;
                c.Box(center_x - 31, eye_y + bob, 62, drawn_eye_height, 4, kCyan);
                if (blink_now)
                    continue;
                const float pupil_x = center_x - pupil_width / 2 + gaze * 0.8f;
                const float pupil_y = eye_y + 12 + vertical_gaze + bob;
                c.Box(pupil_x, pupil_y, pupil_width, pupil_height, pupil_width / 2, kBlack);
                c.Box(pupil_x + 4, pupil_y + 4, 6, 6, 3, 0xFFFFFF);
                c.Box(pupil_x + pupil_width - 8, pupil_y + pupil_height - 9, 3, 3, 1, kCyan);
            }
            if (exploration_cue == kynangso::ExplorationCue::Obstacle ||
                exploration_cue == kynangso::ExplorationCue::Edge ||
                exploration_cue == kynangso::ExplorationCue::Surprised) {
                c.Line(40, 27, 87, 22, 4, kCyan);
                c.Line(153, 22, 200, 27, 4, kCyan);
            }
            break;
        }
    }
    if (panels) {
        if (can_blink && blink < 5) {
            left_y += eye_h / 2;
            right_y += eye_h / 2;
            eye_h = 4;
        }
        c.Box(69 - eye_w / 2 + gaze, left_y, eye_w, eye_h, 14, kCyan);
        c.Box(171 - eye_w / 2 + gaze, right_y, eye_w,
              mode == RobotEyesMode::Confused ? eye_h * 0.65f : eye_h, 14, kCyan);
    }
    if (speaking)
        return;  // The audio envelope continues to own the speaking mouth.
    switch (mode) {
        case RobotEyesMode::Neutral:
            break;  // Neutral communicates entirely through the eyes.
        case RobotEyesMode::Laugh:
            c.Box(101, 100, 38, 22 + wave * 3, 10, kCyan);
            c.Box(108, 101, 24, 5, 2, kBlack);
            break;
        case RobotEyesMode::Delicious:
            c.Box(103, 98, 34, 28, 15, kCyan);
            c.Box(110, 100, 20, 17, 9, kBlack);
            c.Box(111, 111 + wave, 18, 9, 5, kPink);
            break;
        case RobotEyesMode::Crying:
            c.Box(107, 120, 26, 7, 4, kTear);
            break;
        case RobotEyesMode::Embarrassed:
            Curve(c, 106, 111, 28, -5, kCyan, 3);
            break;
        case RobotEyesMode::Cool:
            Curve(c, 101, 108, 38, 10, kCyan, 5);
            break;
        case RobotEyesMode::Yawn: {
            const unsigned phase = frame % 125;
            const float stretch =
                phase > 25 && phase < 100 ? std::sin((phase - 25) / 75.0f * kPi) : 0;
            const float opening = 10 + stretch * 34;
            c.Box(105, 93, 30, opening, 15, kCyan);
            if (opening > 16)
                c.Box(112, 99, 16, opening - 12, 8, kBlack);
            break;
        }
        case RobotEyesMode::Surprised:
            c.Box(112, 106, 16, 22, 8, kCyan);
            c.Box(117, 111, 6, 12, 3, kBlack);
            break;
        case RobotEyesMode::Sad:
            Curve(c, 102, 119, 36, -8);
            break;
        case RobotEyesMode::Angry:
            c.Line(104, 113, 137, 113, 4, kCyan);
            break;
        case RobotEyesMode::Confused:
        case RobotEyesMode::Distracted:
        case RobotEyesMode::Dizzy:
            c.Line(104, 115, 114, 111, 3, kCyan);
            c.Line(114, 111, 124, 117, 3, kCyan);
            c.Line(124, 117, 136, 112, 3, kCyan);
            break;
        case RobotEyesMode::Exploring:
            if (exploration_cue == kynangso::ExplorationCue::Obstacle ||
                exploration_cue == kynangso::ExplorationCue::Edge) {
                c.Box(108, 105, 24, 20, 12, kCyan);
                c.Box(113, 108, 14, 13, 7, kBlack);
            } else if (exploration_cue == kynangso::ExplorationCue::Curious) {
                c.Box(108, 109, 24, 12, 6, kCyan);
                c.Box(113, 111, 14, 6, 3, kBlack);
            } else if (exploration_cue == kynangso::ExplorationCue::Surprised) {
                c.Box(108, 102, 24, 26, 12, kCyan);
                c.Box(114, 107, 12, 15, 6, kBlack);
            } else if (exploration_cue == kynangso::ExplorationCue::Playful) {
                Curve(c, 102, 109, 36, 13, kCyan, 5);
            } else {
                Curve(c, 102, 111, 36, 5, kCyan, 4);
            }
            break;
        case RobotEyesMode::Sleepy:
            c.Box(112, 112, 16, 5, 2, kCyan);
            break;
        default:
            Curve(c, 100, 107, 40, mode == RobotEyesMode::Devil ? 16 : 9);
            break;
    }
}

}  // namespace kynangso::face_art
#endif
