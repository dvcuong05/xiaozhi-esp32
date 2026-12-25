#include "core/robot_settings.h"

#include "config.h"
#include "features/face/face_theme.h"
#include "features/motion/robot_drive.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#include <esp_log.h>
#include <nvs.h>
#include <soc/soc_caps.h>

namespace kynangso {
namespace {
constexpr char kTag[] = "RobotSettings";
constexpr int32_t kRotationVersion = 4;
constexpr int32_t kBootVersion = 2;
constexpr uint8_t kFaceConfigVersion = 2;
constexpr int32_t kBootVolume = 45;
constexpr size_t kLocalFaceThemeSlots = 4;

class NvsHandle {
public:
    NvsHandle(const char* name, nvs_open_mode_t mode) {
        error = nvs_open(name, mode, &value);
        if (error != ESP_OK && error != ESP_ERR_NVS_NOT_FOUND) {
            ESP_LOGW(kTag, "Cannot open %s: %s", name, esp_err_to_name(error));
        }
    }
    ~NvsHandle() {
        if (error == ESP_OK) {
            nvs_close(value);
        }
    }
    nvs_handle_t value = 0;
    esp_err_t error = ESP_FAIL;
};

template <typename Writer>
esp_err_t WriteNamespace(const char* name, Writer write) {
    NvsHandle handle(name, NVS_READWRITE);
    if (handle.error != ESP_OK) {
        return handle.error;
    }
    esp_err_t error = write(handle.value);
    if (error == ESP_OK) {
        error = nvs_commit(handle.value);
    }
    return error;
}

bool ReadBool(nvs_handle_t handle, const char* key, bool fallback) {
    uint8_t value = 0;
    return nvs_get_u8(handle, key, &value) == ESP_OK && value <= 1 ? value != 0 : fallback;
}
}  // namespace

ExtensionConfig RobotSettings::LoadExtensions() const {
    std::lock_guard<std::mutex> lock(mutex_);
    ExtensionConfig config;
    NvsHandle handle("robot_ext", NVS_READONLY);
    if (handle.error == ESP_OK) {
        config.bluetooth = ReadBool(handle.value, "bluetooth", false);
        config.oled = ReadBool(handle.value, "oled", false);
        config.touch = ReadBool(handle.value, "touch", false);
        config.vl53l0x = ReadBool(handle.value, "vl53l0x", false);
    }
    return config;
}

esp_err_t RobotSettings::SaveExtensions(const ExtensionConfig& config) {
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("robot_ext", [&config](nvs_handle_t handle) {
        esp_err_t error = nvs_set_u8(handle, "bluetooth", config.bluetooth);
        if (error == ESP_OK)
            error = nvs_set_u8(handle, "oled", config.oled);
        if (error == ESP_OK)
            error = nvs_set_u8(handle, "touch", config.touch);
        if (error == ESP_OK)
            error = nvs_set_u8(handle, "vl53l0x", config.vl53l0x);
        return error;
    });
}

bool RobotSettings::ValidateMotor(const MotorConfig& config) {
    return config.steps >= 1 && config.steps <= RobotDrive::kMaxSteps &&
           config.delay_ms >= RobotDrive::kMinDelayMs &&
           config.delay_ms <= RobotDrive::kMaxDelayMs && config.left_power >= 0 &&
           config.left_power <= 100 && config.right_power >= 0 && config.right_power <= 100;
}

MotorConfig RobotSettings::LoadMotor() const {
    std::lock_guard<std::mutex> lock(mutex_);
    MotorConfig config;
    NvsHandle handle("motor_config", NVS_READONLY);
    if (handle.error == ESP_OK) {
        nvs_get_i32(handle.value, "steps", &config.steps);
        nvs_get_i32(handle.value, "delay_ms", &config.delay_ms);
        config.swap_motor_channels = ReadBool(handle.value, "swap_ab", false);
        config.left_inverted = ReadBool(handle.value, "left_inv", false);
        config.right_inverted = ReadBool(handle.value, "right_inv", true);
        nvs_get_i32(handle.value, "left_power", &config.left_power);
        nvs_get_i32(handle.value, "right_power", &config.right_power);
    }
    config.steps = std::clamp<int32_t>(config.steps, 1, RobotDrive::kMaxSteps);
    config.delay_ms =
        std::clamp<int32_t>(config.delay_ms, RobotDrive::kMinDelayMs, RobotDrive::kMaxDelayMs);
    config.left_power = std::clamp<int32_t>(config.left_power, 0, 100);
    config.right_power = std::clamp<int32_t>(config.right_power, 0, 100);
    return config;
}

esp_err_t RobotSettings::SaveMotor(const MotorConfig& config) {
    if (!ValidateMotor(config)) {
        return ESP_ERR_INVALID_ARG;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("motor_config", [&config](nvs_handle_t handle) {
        esp_err_t error = nvs_set_i32(handle, "steps", config.steps);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "delay_ms", config.delay_ms);
        if (error == ESP_OK)
            error = nvs_set_u8(handle, "swap_ab", config.swap_motor_channels);
        if (error == ESP_OK)
            error = nvs_set_u8(handle, "left_inv", config.left_inverted);
        if (error == ESP_OK)
            error = nvs_set_u8(handle, "right_inv", config.right_inverted);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "left_power", config.left_power);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "right_power", config.right_power);
        return error;
    });
}

bool RobotSettings::ValidateDistanceSafety(const DistanceSafetyConfig& config) {
    return (config.mode == DistanceMountMode::Forward || config.mode == DistanceMountMode::Desk) &&
           config.obstacle_threshold_mm >= 80 && config.obstacle_threshold_mm <= 1000 &&
           config.edge_margin_mm >= 30 && config.edge_margin_mm <= 500 &&
           config.desk_baseline_mm >= 0 && config.desk_baseline_mm <= 2000 &&
           config.explore_speed_mm_s >= 60 && config.explore_speed_mm_s <= 200 &&
           config.edge_retreat_min_mm >= 80 && config.edge_retreat_min_mm <= 300 &&
           config.edge_retreat_max_mm >= config.edge_retreat_min_mm &&
           config.edge_retreat_max_mm <= 350 &&
           (config.mode != DistanceMountMode::Desk ||
            (config.edge_retreat_max_mm - config.edge_retreat_min_mm) * 1000 >=
                config.explore_speed_mm_s * config.edge_clearance_ms) &&
           config.edge_clearance_ms >= 300 && config.edge_clearance_ms <= 1000 &&
           config.wheel_track_mm >= 60 && config.wheel_track_mm <= 180 &&
           config.edge_turn_angle_degrees >= 120 && config.edge_turn_angle_degrees <= 270;
}

DistanceSafetyConfig RobotSettings::LoadDistanceSafety() const {
    std::lock_guard<std::mutex> lock(mutex_);
    DistanceSafetyConfig config;
    NvsHandle handle("distance_safe", NVS_READONLY);
    if (handle.error == ESP_OK) {
        config.enabled = ReadBool(handle.value, "enabled", false);
        uint8_t mode = static_cast<uint8_t>(config.mode);
        if (nvs_get_u8(handle.value, "mode", &mode) == ESP_OK && mode <= 1)
            config.mode = static_cast<DistanceMountMode>(mode);
        nvs_get_i32(handle.value, "obstacle", &config.obstacle_threshold_mm);
        nvs_get_i32(handle.value, "edge_gap", &config.edge_margin_mm);
        nvs_get_i32(handle.value, "baseline", &config.desk_baseline_mm);
        nvs_get_i32(handle.value, "exp_speed", &config.explore_speed_mm_s);
        nvs_get_i32(handle.value, "edge_min_mm", &config.edge_retreat_min_mm);
        nvs_get_i32(handle.value, "edge_max_mm", &config.edge_retreat_max_mm);
        nvs_get_i32(handle.value, "edge_clear_ms", &config.edge_clearance_ms);
        nvs_get_i32(handle.value, "wheel_track", &config.wheel_track_mm);
        nvs_get_i32(handle.value, "edge_angle", &config.edge_turn_angle_degrees);
    }
    if (!ValidateDistanceSafety(config))
        return DistanceSafetyConfig{};
    return config;
}

esp_err_t RobotSettings::SaveDistanceSafety(const DistanceSafetyConfig& config) {
    if (!ValidateDistanceSafety(config))
        return ESP_ERR_INVALID_ARG;
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("distance_safe", [&config](nvs_handle_t handle) {
        esp_err_t error = nvs_set_u8(handle, "enabled", config.enabled);
        if (error == ESP_OK)
            error = nvs_set_u8(handle, "mode", static_cast<uint8_t>(config.mode));
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "obstacle", config.obstacle_threshold_mm);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "edge_gap", config.edge_margin_mm);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "baseline", config.desk_baseline_mm);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "exp_speed", config.explore_speed_mm_s);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "edge_min_mm", config.edge_retreat_min_mm);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "edge_max_mm", config.edge_retreat_max_mm);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "edge_clear_ms", config.edge_clearance_ms);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "wheel_track", config.wheel_track_mm);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "edge_angle", config.edge_turn_angle_degrees);
        return error;
    });
}

OledConfig RobotSettings::DefaultOled() {
    OledConfig config;
    std::snprintf(config.address, sizeof(config.address), "%02X", SECOND_DISPLAY_I2C_ADDRESS);
    config.sda = CONFIG_KYNANGSO_ROBOT_SECONDARY_OLED_SDA_GPIO < 0
                     ? SECOND_DISPLAY_SDA_PIN
                     : CONFIG_KYNANGSO_ROBOT_SECONDARY_OLED_SDA_GPIO;
    config.scl = CONFIG_KYNANGSO_ROBOT_SECONDARY_OLED_SCL_GPIO < 0
                     ? SECOND_DISPLAY_SCL_PIN
                     : CONFIG_KYNANGSO_ROBOT_SECONDARY_OLED_SCL_GPIO;
    config.width = SECOND_DISPLAY_WIDTH;
    config.height = SECOND_DISPLAY_HEIGHT;
    return config;
}

bool RobotSettings::ValidOledPins(int sda, int scl) {
    return sda >= 0 && scl >= 0 && sda < SOC_GPIO_PIN_COUNT && scl < SOC_GPIO_PIN_COUNT &&
           sda != scl;
}

bool RobotSettings::ValidateOled(const OledConfig& config) {
    if (config.address[2] != '\0' ||
        std::memchr(config.text, '\0', sizeof(config.text)) == nullptr) {
        return false;
    }
    char* end = nullptr;
    const long address = std::strtol(config.address, &end, 16);
    return end != config.address && *end == '\0' && address >= 0x03 && address <= 0x77 &&
           ValidOledPins(config.sda, config.scl) && config.width >= 64 && config.width <= 256 &&
           config.width % 8 == 0 && config.height >= 16 && config.height <= 64 &&
           config.height % 8 == 0 && (config.rotation == 0 || config.rotation == 180) &&
           OledDisplayController::IsValidMode(config.mode) &&
           OledDisplayController::IsValidSpeed(config.speed) &&
           OledDisplayController::IsValidFontSize(config.font_size) && config.contrast >= 0 &&
           config.contrast <= 255;
}

OledConfig RobotSettings::LoadOled() const {
    std::lock_guard<std::mutex> lock(mutex_);
    OledConfig config = DefaultOled();
    NvsHandle handle("oled_config", NVS_READONLY);
    if (handle.error == ESP_OK) {
        size_t length = sizeof(config.address);
        if (nvs_get_str(handle.value, "addr", config.address, &length) != ESP_OK) {
            std::snprintf(config.address, sizeof(config.address), "%02X",
                          SECOND_DISPLAY_I2C_ADDRESS);
        }
        nvs_get_i32(handle.value, "sda", &config.sda);
        nvs_get_i32(handle.value, "scl", &config.scl);
        nvs_get_i32(handle.value, "width", &config.width);
        nvs_get_i32(handle.value, "height", &config.height);
        nvs_get_i32(handle.value, "rotation", &config.rotation);
        nvs_get_i32(handle.value, "mode", &config.mode);
        nvs_get_i32(handle.value, "speed", &config.speed);
        nvs_get_i32(handle.value, "font_size", &config.font_size);
        nvs_get_i32(handle.value, "contrast", &config.contrast);
        length = sizeof(config.text);
        if (nvs_get_str(handle.value, "text", config.text, &length) != ESP_OK) {
            config.text[0] = '\0';
        }
        config.invert = ReadBool(handle.value, "invert", false);
    }
    // A damaged optional preference must not discard valid custom wiring.
    // Match the field-by-field fallbacks used before the settings extraction.
    if (config.rotation != 0 && config.rotation != 180)
        config.rotation = 0;
    if (!OledDisplayController::IsValidMode(config.mode)) {
        config.mode = static_cast<int32_t>(OledDisplayMode::Clock);
    }
    if (!OledDisplayController::IsValidSpeed(config.speed))
        config.speed = 2;
    if (!OledDisplayController::IsValidFontSize(config.font_size))
        config.font_size = 0;
    if (config.contrast < 0 || config.contrast > 255)
        config.contrast = 255;
    if (config.sda < 0)
        config.sda = DefaultOled().sda;
    if (config.scl < 0)
        config.scl = DefaultOled().scl;
    if (!ValidateOled(config)) {
        ESP_LOGW(kTag, "Invalid saved OLED configuration; using hardware defaults");
        return DefaultOled();
    }
    return config;
}

esp_err_t RobotSettings::SaveOled(const OledConfig& config) {
    if (!ValidateOled(config)) {
        return ESP_ERR_INVALID_ARG;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("oled_config", [&config](nvs_handle_t handle) {
        esp_err_t error = nvs_set_str(handle, "addr", config.address);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "sda", config.sda);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "scl", config.scl);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "width", config.width);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "height", config.height);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "rotation", config.rotation);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "mode", config.mode);
        if (error == ESP_OK)
            error = nvs_set_str(handle, "text", config.text);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "speed", config.speed);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "font_size", config.font_size);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "contrast", config.contrast);
        if (error == ESP_OK)
            error = nvs_set_u8(handle, "invert", config.invert);
        return error;
    });
}

esp_err_t RobotSettings::SetOledMode(int mode) {
    if (!OledDisplayController::IsValidMode(mode)) {
        return ESP_ERR_INVALID_ARG;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace(
        "oled_config", [mode](nvs_handle_t handle) { return nvs_set_i32(handle, "mode", mode); });
}

esp_err_t RobotSettings::SaveMarquee(const std::string& text, int speed, int font_size) {
    if (text.empty() || text.size() > OledDisplayController::kMaxTextLength ||
        text.find('\0') != std::string::npos || !OledDisplayController::IsValidSpeed(speed) ||
        !OledDisplayController::IsValidFontSize(font_size)) {
        return ESP_ERR_INVALID_ARG;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("oled_config", [&](nvs_handle_t handle) {
        esp_err_t error =
            nvs_set_i32(handle, "mode", static_cast<int32_t>(OledDisplayMode::Marquee));
        if (error == ESP_OK)
            error = nvs_set_str(handle, "text", text.c_str());
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "speed", speed);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "font_size", font_size);
        return error;
    });
}

esp_err_t RobotSettings::SaveOledSpeed(int speed) {
    if (!OledDisplayController::IsValidSpeed(speed)) {
        return ESP_ERR_INVALID_ARG;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("oled_config", [speed](nvs_handle_t handle) {
        return nvs_set_i32(handle, "speed", speed);
    });
}

bool RobotSettings::IsValidTftRotation(int rotation) {
    return rotation == 0 || rotation == 90 || rotation == 180 || rotation == 270;
}

int RobotSettings::LoadTftRotation() const {
    std::lock_guard<std::mutex> lock(mutex_);
    int32_t rotation = DISPLAY_DEFAULT_ROTATION;
    int32_t version = 0;
    bool valid = false;
    {
        NvsHandle handle("tft_config", NVS_READONLY);
        if (handle.error == ESP_OK) {
            valid = nvs_get_i32(handle.value, "rotation", &rotation) == ESP_OK &&
                    IsValidTftRotation(rotation);
            nvs_get_i32(handle.value, "rotation_v", &version);
        }
    }
    if (!valid)
        rotation = DISPLAY_DEFAULT_ROTATION;
    if (version < kRotationVersion) {
        // Preserve the existing one-time correction for the old 270-degree default.
        if (valid && rotation == 270)
            rotation = DISPLAY_DEFAULT_ROTATION;
        const esp_err_t error = WriteNamespace("tft_config", [rotation](nvs_handle_t handle) {
            esp_err_t result = nvs_set_i32(handle, "rotation", rotation);
            if (result == ESP_OK)
                result = nvs_set_i32(handle, "rotation_v", kRotationVersion);
            return result;
        });
        if (error != ESP_OK)
            ESP_LOGW(kTag, "TFT migration failed: %s", esp_err_to_name(error));
    }
    return rotation;
}

esp_err_t RobotSettings::SaveTftRotation(int rotation) {
    if (!IsValidTftRotation(rotation))
        return ESP_ERR_INVALID_ARG;
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("tft_config", [rotation](nvs_handle_t handle) {
        esp_err_t error = nvs_set_i32(handle, "rotation", rotation);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "rotation_v", kRotationVersion);
        return error;
    });
}

BootAudioConfig RobotSettings::LoadBootAudio() const {
    std::lock_guard<std::mutex> lock(mutex_);
    BootAudioConfig config{true, kBootVolume};
    int32_t version = 0;
    int32_t volume = kBootVolume;
    {
        NvsHandle handle("boot_sequence", NVS_READONLY);
        if (handle.error == ESP_OK) {
            config.enabled = ReadBool(handle.value, "enabled", true);
            nvs_get_i32(handle.value, "volume", &volume);
            nvs_get_i32(handle.value, "version", &version);
        }
    }
    if (version == 0 && volume == 22) {
        volume = kBootVolume;
        const esp_err_t error = WriteNamespace("boot_sequence", [](nvs_handle_t handle) {
            esp_err_t result = nvs_set_i32(handle, "volume", kBootVolume);
            if (result == ESP_OK)
                result = nvs_set_i32(handle, "version", kBootVersion);
            return result;
        });
        if (error != ESP_OK)
            ESP_LOGW(kTag, "Boot audio migration failed: %s", esp_err_to_name(error));
    }
    config.volume = std::clamp<int32_t>(volume, 0, 100);
    return config;
}

esp_err_t RobotSettings::SaveBootAudio(const BootAudioConfig& config) {
    if (config.volume < 0 || config.volume > 100)
        return ESP_ERR_INVALID_ARG;
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("boot_sequence", [&config](nvs_handle_t handle) {
        esp_err_t error = nvs_set_u8(handle, "enabled", config.enabled);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "volume", config.volume);
        if (error == ESP_OK)
            error = nvs_set_i32(handle, "version", kBootVersion);
        return error;
    });
}

QrConfig RobotSettings::LoadQr() const {
    std::lock_guard<std::mutex> lock(mutex_);
    QrConfig config;
    // One versioned record avoids a new recipient payload with an old caption
    // after a failed/partial multi-key update.
    std::array<uint8_t, 1 + sizeof(config.payload) + sizeof(config.caption)> record{};
    size_t size = record.size();
    NvsHandle handle("qr_config", NVS_READONLY);
    if (handle.error == ESP_ERR_NVS_NOT_FOUND)
        return config;
    const auto error = handle.error == ESP_OK
                           ? nvs_get_blob(handle.value, "record", record.data(), &size)
                           : handle.error;
    if (error == ESP_ERR_NVS_NOT_FOUND)
        return config;
    if (error != ESP_OK || size != record.size() || record[0] != 1) {
        config.valid = false;
        return config;
    }
    std::memcpy(config.payload, record.data() + 1, sizeof(config.payload));
    std::memcpy(config.caption, record.data() + 1 + sizeof(config.payload), sizeof(config.caption));
    if (!RobotQrCode::ValidateConfig(config)) {
        config = {};
        config.valid = false;
    }
    return config;
}

esp_err_t RobotSettings::SaveQr(const QrConfig& config) {
    if (!RobotQrCode::ValidateConfig(config))
        return ESP_ERR_INVALID_ARG;
    std::array<uint8_t, 1 + sizeof(config.payload) + sizeof(config.caption)> record{};
    record[0] = 1;
    std::memcpy(record.data() + 1, config.payload, sizeof(config.payload));
    std::memcpy(record.data() + 1 + sizeof(config.payload), config.caption, sizeof(config.caption));
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("qr_config", [&record](nvs_handle_t handle) {
        return nvs_set_blob(handle, "record", record.data(), record.size());
    });
}

std::string RobotSettings::LoadFaceTheme() const {
    std::lock_guard<std::mutex> lock(mutex_);
    NvsHandle handle("face_theme", NVS_READONLY);
    size_t size = 0;
    if (handle.error != ESP_OK || nvs_get_str(handle.value, "manifest", nullptr, &size) != ESP_OK ||
        size < 2 || size > 2049)
        return {};
    std::string value(size, '\0');
    if (nvs_get_str(handle.value, "manifest", value.data(), &size) != ESP_OK)
        return {};
    value.resize(size - 1);
    return value;
}

esp_err_t RobotSettings::SaveFaceTheme(const std::string& manifest) {
    FaceTheme theme;
    std::string error;
    if (!ParseFaceTheme(manifest, theme, error))
        return ESP_ERR_INVALID_ARG;
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("face_theme", [&manifest](nvs_handle_t handle) {
        return nvs_set_str(handle, "manifest", manifest.c_str());
    });
}

std::vector<std::string> RobotSettings::LoadLocalFaceThemes() const {
    std::vector<std::string> themes;
    std::lock_guard<std::mutex> lock(mutex_);
    NvsHandle handle("face_themes", NVS_READONLY);
    if (handle.error != ESP_OK)
        return themes;

    for (size_t i = 0; i < kLocalFaceThemeSlots; ++i) {
        char key[8];
        std::snprintf(key, sizeof(key), "theme%u", static_cast<unsigned>(i));
        size_t size = 0;
        if (nvs_get_str(handle.value, key, nullptr, &size) != ESP_OK || size < 2 || size > 2049)
            continue;
        std::string manifest(size, '\0');
        if (nvs_get_str(handle.value, key, manifest.data(), &size) != ESP_OK)
            continue;
        manifest.resize(size - 1);
        themes.push_back(std::move(manifest));
    }
    return themes;
}

esp_err_t RobotSettings::SaveLocalFaceTheme(const std::string& manifest) {
    FaceTheme theme;
    std::string parse_error;
    if (!ParseFaceTheme(manifest, theme, parse_error) || theme.HasGifExpressions())
        return ESP_ERR_INVALID_ARG;

    std::lock_guard<std::mutex> lock(mutex_);
    NvsHandle handle("face_themes", NVS_READWRITE);
    if (handle.error != ESP_OK)
        return handle.error;

    int free_slot = -1;
    for (size_t i = 0; i < kLocalFaceThemeSlots; ++i) {
        char key[8];
        std::snprintf(key, sizeof(key), "theme%u", static_cast<unsigned>(i));
        size_t size = 0;
        const auto result = nvs_get_str(handle.value, key, nullptr, &size);
        if (result == ESP_ERR_NVS_NOT_FOUND) {
            if (free_slot < 0)
                free_slot = static_cast<int>(i);
            continue;
        }
        if (result != ESP_OK || size < 2 || size > 2049)
            continue;
        std::string saved(size, '\0');
        if (nvs_get_str(handle.value, key, saved.data(), &size) != ESP_OK)
            continue;
        saved.resize(size - 1);
        FaceTheme existing;
        std::string ignored;
        if (ParseFaceTheme(saved, existing, ignored) && existing.id == theme.id)
            return ESP_ERR_INVALID_STATE;
    }
    if (free_slot < 0)
        return ESP_ERR_NO_MEM;

    char key[8];
    std::snprintf(key, sizeof(key), "theme%u", static_cast<unsigned>(free_slot));
    auto result = nvs_set_str(handle.value, key, manifest.c_str());
    if (result == ESP_ERR_NVS_NOT_ENOUGH_SPACE)
        return ESP_ERR_NO_MEM;
    if (result == ESP_OK)
        result = nvs_commit(handle.value);
    return result;
}

esp_err_t RobotSettings::DeleteLocalFaceTheme(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    NvsHandle handle("face_themes", NVS_READWRITE);
    if (handle.error != ESP_OK)
        return handle.error;

    for (size_t i = 0; i < kLocalFaceThemeSlots; ++i) {
        char key[8];
        std::snprintf(key, sizeof(key), "theme%u", static_cast<unsigned>(i));
        size_t size = 0;
        if (nvs_get_str(handle.value, key, nullptr, &size) != ESP_OK || size < 2 || size > 2049)
            continue;
        std::string saved(size, '\0');
        if (nvs_get_str(handle.value, key, saved.data(), &size) != ESP_OK)
            continue;
        saved.resize(size - 1);
        FaceTheme theme;
        std::string ignored;
        if (!ParseFaceTheme(saved, theme, ignored) || theme.id != id)
            continue;
        const auto result = nvs_erase_key(handle.value, key);
        return result == ESP_OK ? nvs_commit(handle.value) : result;
    }
    return ESP_ERR_NVS_NOT_FOUND;
}

FaceConfig RobotSettings::LoadFace() const {
    std::lock_guard<std::mutex> lock(mutex_);
    FaceConfig config;
    uint8_t record[7] = {};
    size_t length = sizeof(record);
    bool migrate_to_neutral = false;
    {
        NvsHandle handle("face_config", NVS_READONLY);
        if (handle.error == ESP_OK &&
            nvs_get_blob(handle.value, "record", record, &length) == ESP_OK &&
            length == sizeof(record) && (record[0] == 1 || record[0] == kFaceConfigVersion) &&
            record[1] <= 1 && record[2] <= 1 && record[3] <= 1 && record[4] <= 1 &&
            record[5] >= 20 && record[5] <= 100 && record[6] < kFaceEmotionCount) {
            config = {record[1] != 0, record[2] != 0, record[3] != 0,
                      record[4] != 0, record[5],      record[6]};
            migrate_to_neutral = record[0] == 1;
        }
    }

    if (migrate_to_neutral) {
        config.idle_emotion = 0;
        const uint8_t migrated_record[] = {kFaceConfigVersion,
                                           config.eyes,
                                           config.animation,
                                           config.follow_emotion,
                                           config.motion,
                                           static_cast<uint8_t>(config.intensity),
                                           static_cast<uint8_t>(config.idle_emotion)};
        const auto error = WriteNamespace("face_config", [&migrated_record](nvs_handle_t handle) {
            return nvs_set_blob(handle, "record", migrated_record, sizeof(migrated_record));
        });
        if (error != ESP_OK) {
            ESP_LOGW(kTag, "Could not migrate idle face to Neutral: %s", esp_err_to_name(error));
        }
    }
    return config;
}

esp_err_t RobotSettings::SaveFace(const FaceConfig& config) {
    if (config.intensity < 20 || config.intensity > 100 || config.idle_emotion < 0 ||
        config.idle_emotion >= kFaceEmotionCount)
        return ESP_ERR_INVALID_ARG;
    const uint8_t record[] = {kFaceConfigVersion,
                              config.eyes,
                              config.animation,
                              config.follow_emotion,
                              config.motion,
                              static_cast<uint8_t>(config.intensity),
                              static_cast<uint8_t>(config.idle_emotion)};
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("face_config", [&record](nvs_handle_t handle) {
        return nvs_set_blob(handle, "record", record, sizeof(record));
    });
}

InfoShuttleConfig RobotSettings::LoadInfoShuttle() const {
    std::lock_guard<std::mutex> lock(mutex_);
    InfoShuttleConfig config;
    uint8_t record[9] = {};
    size_t length = 0;
    NvsHandle handle("info_shuttle", NVS_READONLY);
    if (handle.error == ESP_OK) {
        const bool record_sized =
            nvs_get_blob(handle.value, "record", nullptr, &length) == ESP_OK &&
            (length == 7 || length == 8 || length == sizeof(record));
        size_t record_length = sizeof(record);
        const bool record_read =
            record_sized &&
            nvs_get_blob(handle.value, "record", record, &record_length) == ESP_OK &&
            record_length == length;
        if (record_read &&
            ((length == 7 && record[0] == 1) || (length == 8 && record[0] == 2) ||
             (length == sizeof(record) && record[0] == 3)) &&
            record[1] <= 1 && record[2] <= 1 && record[3] <= 1 && record[4] <= 1 &&
            record[5] <= 1) {
            config.enabled = record[1] != 0;
            config.random = record[2] != 0;
            config.show_face = record[3] != 0;
            config.show_schedule = record[4] != 0;
            config.show_weather = record[5] != 0;
            config.interval_seconds = record[6];
            if (length >= 8)
                config.color_theme = record[7];
            if (length == sizeof(record))
                config.calendar_theme = record[8];
            if (!ValidateInfoShuttle(config)) {
                config = {};
            }
        }

        char location[97] = {};
        size_t location_length = sizeof(location);
        if (nvs_get_str(handle.value, "wx_location", location, &location_length) == ESP_OK &&
            location_length > 1 && location_length <= sizeof(location)) {
            config.weather_location.assign(location, location_length - 1);
        }
    }
    return config;
}

bool RobotSettings::ValidateInfoShuttle(const InfoShuttleConfig& config) {
    return config.interval_seconds >= 5 && config.interval_seconds <= 120 &&
           config.color_theme >= 0 && config.color_theme <= 3 && config.calendar_theme >= 0 &&
           config.calendar_theme <= 3 && !config.weather_location.empty() &&
           config.weather_location.size() <= 96 &&
           std::none_of(config.weather_location.begin(), config.weather_location.end(),
                        [](unsigned char value) { return value < 0x20 || value == 0x7f; }) &&
           (config.show_face || config.show_schedule || config.show_weather);
}

esp_err_t RobotSettings::SaveInfoShuttle(const InfoShuttleConfig& config) {
    if (!ValidateInfoShuttle(config))
        return ESP_ERR_INVALID_ARG;
    const uint8_t record[] = {3,
                              static_cast<uint8_t>(config.enabled),
                              static_cast<uint8_t>(config.random),
                              static_cast<uint8_t>(config.show_face),
                              static_cast<uint8_t>(config.show_schedule),
                              static_cast<uint8_t>(config.show_weather),
                              static_cast<uint8_t>(config.interval_seconds),
                              static_cast<uint8_t>(config.color_theme),
                              static_cast<uint8_t>(config.calendar_theme)};
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("info_shuttle", [&record, &config](nvs_handle_t handle) {
        esp_err_t error = nvs_set_blob(handle, "record", record, sizeof(record));
        if (error == ESP_OK)
            error = nvs_set_str(handle, "wx_location", config.weather_location.c_str());
        return error;
    });
}

std::string RobotSettings::LoadWaitScreenPackId() const {
    std::lock_guard<std::mutex> lock(mutex_);
    NvsHandle handle("wait_screen", NVS_READONLY);
    if (handle.error != ESP_OK)
        return {};
    char id[33] = {};
    size_t length = sizeof(id);
    if (nvs_get_str(handle.value, "active_pack", id, &length) != ESP_OK || length <= 1 ||
        length > sizeof(id))
        return {};
    return std::string(id, length - 1);
}

esp_err_t RobotSettings::SaveWaitScreenPackId(const std::string& id) {
    if (id.size() > 32 || std::any_of(id.begin(), id.end(), [](unsigned char c) {
            return !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_');
        }))
        return ESP_ERR_INVALID_ARG;
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("wait_screen", [&id](nvs_handle_t handle) {
        return nvs_set_str(handle, "active_pack", id.c_str());
    });
}

bool RobotSettings::LoadOfflineDiagnostics() const {
    std::lock_guard<std::mutex> lock(mutex_);
    NvsHandle handle("robot_diag", NVS_READONLY);
    return handle.error == ESP_OK ? ReadBool(handle.value, "offline", false) : false;
}

esp_err_t RobotSettings::SaveOfflineDiagnostics(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    return WriteNamespace("robot_diag", [enabled](nvs_handle_t handle) {
        return nvs_set_u8(handle, "offline", enabled ? 1 : 0);
    });
}

}  // namespace kynangso
