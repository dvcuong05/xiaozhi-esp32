#ifndef KYNANGSO_ROBOT_SECONDARY_DISPLAY_H_
#define KYNANGSO_ROBOT_SECONDARY_DISPLAY_H_

#include "boot_sequence.h"
#include "display/oled/oled_display_controller.h"

#include <driver/i2c_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <atomic>
#include <string>

#include "features/quick_learning/quick_learning_session.h"

namespace kynangso {
class RobotSettings;
struct OledConfig;

// Public operations run on the application task; the render task shares the mutex.
class SecondaryDisplay {
public:
    void SetLearning(const LearningDisplay& state);
    explicit SecondaryDisplay(RobotSettings& settings);
    ~SecondaryDisplay();

    SecondaryDisplay(const SecondaryDisplay&) = delete;
    SecondaryDisplay& operator=(const SecondaryDisplay&) = delete;

    void Initialize();
    void SetEnabled(bool enabled);
    bool IsEnabled() const { return enabled_.load(); }
    esp_err_t LastError() const { return last_error_.load(); }
    void Reinitialize();
    void ApplySettings();
    bool IsAvailable() const { return available_.load(); }
    void ShowIp(const std::string& address);
    void ShowText(const std::string& text, int duration_ms, int speed);
    void ShowInfo(const char* title, const char* value, const char* status, const char* detail,
                  int duration_ms, int scroll_step = 2, int scroll_interval_ms = 1000);
    void ClearInfo();
    void ShowSafetyAlert(const char* reason, const char* detail);
    void ClearSafetyAlert();
    void SetBluetoothStatus(const std::string& text, int phase);
    void OnBootEvent(const BootEvent& event);

private:
    LearningDisplay learning_;
    RobotSettings& settings_;
    std::atomic<bool> available_{false};
    std::atomic<bool> stopping_{false};
    SemaphoreHandle_t render_task_stopped_ = nullptr;
    i2c_master_bus_handle_t second_display_i2c_bus_ = nullptr;
    esp_lcd_panel_io_handle_t second_panel_io_ = nullptr;
    esp_lcd_panel_handle_t second_panel_ = nullptr;
    uint8_t* second_display_framebuffer_ = nullptr;
    size_t second_display_framebuffer_size_ = 0;
    int second_display_width_ = 0;
    int second_display_height_ = 0;
    int second_display_rotation_ = 0;
    TaskHandle_t time_display_task_handle_ = nullptr;
    SemaphoreHandle_t second_display_mutex_ = nullptr;
    kynangso::OledDisplayController oled_display_controller_;
    kynangso::OledDisplaySettings second_display_settings_;
    int32_t second_display_contrast_ = 255;
    bool second_display_invert_ = false;
    std::string bluetooth_text_;
    int bluetooth_phase_ = 0;
    bool boot_display_active_ = true;
    bool oled_ip_display_active_ = false;
    int64_t oled_ip_display_until_us_ = 0;
    char oled_ip_address_[16] = {};
    bool oled_text_display_active_ = false;
    int64_t oled_text_display_until_us_ = 0;
    int oled_text_display_speed_ = 2;
    char oled_text_display_[sizeof(kynangso::OledDisplaySettings::text)] = {};
    bool oled_info_display_active_ = false;
    int64_t oled_info_display_until_us_ = 0;
    char oled_info_title_[48] = {};
    char oled_info_value_[160] = {};
    char oled_info_status_[48] = {};
    char oled_info_detail_[48] = {};
    int oled_info_scroll_step_ = 2;
    int oled_info_scroll_interval_ms_ = 1000;
    bool oled_safety_alert_active_ = false;
    char oled_safety_reason_[48] = {};
    char oled_safety_detail_[48] = {};
    BootStage boot_stage_ = BootStage::SystemInitializing;
    char boot_stage_detail_[kBootEventDetailSize] = {};

    std::atomic<bool> enabled_{false};
    std::atomic<esp_err_t> last_error_{ESP_OK};
    void StartRenderTask();
    void DestroySecondDisplayPanel();
    void SetActiveOledConfig(const kynangso::OledConfig& config);
    esp_err_t ApplyOledPanelSettings();
    const char* GetOledDeviceStateLabel() const;
    bool RenderSecondOledLocked();
    bool InitializeSecondDisplayI2c(const kynangso::OledConfig& config);
    bool InitializeSecondOledDisplay(const kynangso::OledConfig& config);
    static void TimeDisplayTask(void* context);
};

}  // namespace kynangso

#endif  // KYNANGSO_ROBOT_SECONDARY_DISPLAY_H_
