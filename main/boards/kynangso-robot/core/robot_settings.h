#ifndef KYNANGSO_ROBOT_SETTINGS_H_
#define KYNANGSO_ROBOT_SETTINGS_H_

#include "boot_sequence.h"
#include "display/oled/oled_display_controller.h"
#include "features/payment/robot_qr_code.h"

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include <esp_err.h>

namespace kynangso {

// Append only: the index is persisted in the existing version-1 NVS record.
inline constexpr const char* kFaceEmotions[] = {
    "neutral",   "happy",   "sad",       "angry",  "surprised",   "sleepy", "confused",
    "listening", "laugh",   "love",      "dizzy",  "distracted",  "devil",  "confident",
    "yawn",      "playful", "delicious", "crying", "embarrassed", "cool"};
inline constexpr int kFaceEmotionCount = sizeof(kFaceEmotions) / sizeof(kFaceEmotions[0]);

struct ExtensionConfig {
    bool bluetooth = false;
    bool oled = false;
    bool touch = false;
    bool vl53l0x = false;
};

struct MotorConfig {
    int32_t steps = 512;
    int32_t delay_ms = 1;
    bool swap_motor_channels = false;
    bool left_inverted = false;
    bool right_inverted = true;
    int32_t left_power = 100;
    int32_t right_power = 100;
};

enum class DistanceMountMode : uint8_t { Forward = 0, Desk = 1 };

struct DistanceSafetyConfig {
    bool enabled = false;
    DistanceMountMode mode = DistanceMountMode::Forward;
    int32_t obstacle_threshold_mm = 180;
    int32_t edge_margin_mm = 100;
    int32_t desk_baseline_mm = 0;
    int32_t explore_speed_mm_s = 80;
    int32_t edge_retreat_min_mm = 180;
    int32_t edge_retreat_max_mm = 300;
    int32_t edge_clearance_ms = 700;
    int32_t wheel_track_mm = 100;
    int32_t edge_turn_angle_degrees = 240;
};

struct FaceConfig {
    bool eyes = true;
    bool animation = true;
    bool follow_emotion = true;
    bool motion = false;
    int intensity = 60;
    int idle_emotion = 0;
};

struct InfoShuttleConfig {
    bool enabled = true;
    bool random = true;
    bool show_face = true;
    bool show_schedule = true;
    bool show_weather = true;
    int interval_seconds = 30;
    int color_theme = 0;
    int calendar_theme = 0;
    std::string weather_location = "Phường Đông Hưng Thuận, Hồ Chí Minh";
};

struct OledConfig {
    char address[3] = {};
    int32_t sda = 0;
    int32_t scl = 0;
    int32_t width = 128;
    int32_t height = 32;
    int32_t rotation = 0;
    int32_t mode = static_cast<int32_t>(OledDisplayMode::Clock);
    char text[sizeof(OledDisplaySettings::text)] = {};
    int32_t speed = 2;
    int32_t font_size = 0;
    int32_t contrast = 255;
    bool invert = false;
};

// Owns the persistent schema, defaults and migrations for this product. Adapters
// and hardware drivers must not read/write these namespaces independently.
class RobotSettings {
public:
    ExtensionConfig LoadExtensions() const;
    esp_err_t SaveExtensions(const ExtensionConfig& config);
    MotorConfig LoadMotor() const;
    esp_err_t SaveMotor(const MotorConfig& config);
    DistanceSafetyConfig LoadDistanceSafety() const;
    esp_err_t SaveDistanceSafety(const DistanceSafetyConfig& config);
    OledConfig LoadOled() const;
    esp_err_t SaveOled(const OledConfig& config);
    esp_err_t SetOledMode(int mode);
    esp_err_t SaveMarquee(const std::string& text, int speed, int font_size);
    esp_err_t SaveOledSpeed(int speed);
    int LoadTftRotation() const;
    esp_err_t SaveTftRotation(int rotation);
    BootAudioConfig LoadBootAudio() const;
    esp_err_t SaveBootAudio(const BootAudioConfig& config);
    QrConfig LoadQr() const;
    esp_err_t SaveQr(const QrConfig& config);
    FaceConfig LoadFace() const;
    esp_err_t SaveFace(const FaceConfig& config);
    std::string LoadFaceTheme() const;
    esp_err_t SaveFaceTheme(const std::string& manifest);
    std::vector<std::string> LoadLocalFaceThemes() const;
    esp_err_t SaveLocalFaceTheme(const std::string& manifest);
    esp_err_t DeleteLocalFaceTheme(const std::string& id);
    InfoShuttleConfig LoadInfoShuttle() const;
    esp_err_t SaveInfoShuttle(const InfoShuttleConfig& config);
    std::string LoadWaitScreenPackId() const;
    esp_err_t SaveWaitScreenPackId(const std::string& id);
    bool LoadOfflineDiagnostics() const;
    esp_err_t SaveOfflineDiagnostics(bool enabled);

    static OledConfig DefaultOled();
    static bool ValidateMotor(const MotorConfig& config);
    static bool ValidateDistanceSafety(const DistanceSafetyConfig& config);
    static bool ValidateOled(const OledConfig& config);
    static bool ValidateInfoShuttle(const InfoShuttleConfig& config);
    static bool ValidOledPins(int sda, int scl);
    static bool IsValidTftRotation(int rotation);

private:
    mutable std::mutex mutex_;
};

}  // namespace kynangso

#endif  // KYNANGSO_ROBOT_SETTINGS_H_
