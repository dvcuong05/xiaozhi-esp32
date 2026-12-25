#ifndef KYNANGSO_ROBOT_CONTROLLER_H_
#define KYNANGSO_ROBOT_CONTROLLER_H_

#include "core/robot_settings.h"
#include "features/bluetooth/bluetooth_service.h"
#include "features/cultural_reading/cultural_reading.h"
#include "features/face/face_theme_service.h"
#include "features/football/football_bulletin.h"
#include "features/lighting/robot_edison.h"
#include "features/lottery/lottery_draw.h"
#include "features/market/market_bulletin.h"
#include "features/motion/robot_drive.h"
#include "features/quick_learning/quick_learning_session.h"
#include "features/sensors/vl53l0x_safety.h"
#include "features/time/lunar_calendar_event.h"
#include "features/time/robot_time_service.h"
#include "features/wait_screen/wait_screen_pack.h"
#include "integration/web_chat_bridge.h"
#include "sdkconfig.h"

#include <functional>
#if CONFIG_KYNANGSO_ROBOT_D1_BLUETOOTH_SUPPORT
#include <esp_timer.h>
#include <atomic>
#endif
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

class KyNangSoRobotDisplay;

struct cJSON;

namespace kynangso {
class SecondaryDisplay;
class SdStorage;

enum class TouchMotionStopResult { NoMotion, StopAndListen, AlreadyStopping };

// Product commands shared by HTTP and MCP. Owns policy and delegates hardware,
// storage and UI to their owners. Application remains the system state owner.
class RobotController {
public:
    RobotController(RobotSettings& settings, RobotDrive& drive, SecondaryDisplay& secondary,
                    KyNangSoRobotDisplay& display, std::function<void(int)> apply_tft_rotation,
                    SdStorage& storage);
    ~RobotController();
    cJSON* DailyBriefing();
    std::string ArrivalPlan(const cJSON* command);
    std::string FocusNote(const cJSON* command, bool show_on_tft);
    RobotTimeService& TimeService() { return *time_service_; }
    BluetoothService& Bluetooth() { return bluetooth_; }
    bool HandleBluetoothButton(int action);  // -1 previous, 1 next, 0 connect, 2 close
    FaceConfig GetFaceConfig() const;
    FaceThemeService& FaceThemes() { return *face_themes_; }
    bool ConfigureFace(const FaceConfig& config);
    InfoShuttleConfig GetInfoShuttleConfig() const;
    bool ConfigureInfoShuttle(const InfoShuttleConfig& config);
    bool AdvanceInfoShuttle();
    bool RefreshInfoShuttleWeather();
    bool SetInfoShuttleWeather(std::string summary, int icon_kind = -1);
    cJSON* WaitScreenPacksSnapshot();
    std::string SelectWaitScreenPack(const std::string& id);
    void ShowLunarCalendarResult(int solar_day, int solar_month, int solar_year,
                                 const VietnameseLunarDate& lunar, LunarCalendarEvents events = {},
                                 size_t event_count = 0, bool events_loaded = false);
    void ShowCulturalReading(CulturalReading reading);
    bool ShowStory(std::string title, std::string category, int duration_seconds);
    bool StopStory();
    bool OfflineDiagnosticsEnabled() const;
    bool ConfigureOfflineDiagnostics(bool enabled);
    bool ShowNews(std::string headline, std::string source);
    bool ShowMarketBulletin(kynangso::MarketBulletin bulletin);
    bool ShowFootballBulletin(kynangso::FootballBulletin bulletin);
    bool ShowLotteryResult(std::string outcome, std::string title, std::string detail);
    bool ShowLotteryDraw(kynangso::LotteryDraw draw);
    bool StartNameWheel(std::vector<std::string> names, std::string winner);
    bool ShowRandomList(std::vector<std::string> items);
    bool PreviewEmotion(int preset);
    bool PreviewFace(int emotion);
    SdStorage& Storage() { return storage_; }
    int GetVolume() const;
    bool SetVolume(int volume);

    MotorConfig GetMotorConfig() const;
    bool ConfigureMotor(const MotorConfig& config);
    DistanceSensorStatus GetDistanceSensorStatus() const;
    TouchMotionStopResult ConsumeTouchStopForActiveMotion();
    void ShowDistanceSensorStatusOnOled();
    bool ConfigureDistanceSafety(const DistanceSafetyConfig& config);
    bool ApplyDistanceSensorExtension();
    bool CalibrateDeskSurface();
    bool Move(RobotDrive::Direction direction, int steps, int delay_ms = 0);
    bool Step(int steps, int delay_ms = 0);
    bool DriveJoystick(int x, int y);
    RobotDrive::SafetyBlockReason GetJoystickSafetyBlockReason(int x, int y) const;
    RobotEdison& Edison() { return edison_; }
    std::expected<std::string, std::string> LearningCommand(std::string_view action,
                                                            std::string_view topic,
                                                            std::string_view difficulty,
                                                            std::string_view result,
                                                            std::string_view text = {});
    bool EndLearning();
    void Stop();
    bool StartRoutine(RobotDrive::Routine routine);
    std::string ScriptCommand(const cJSON* request);
    std::string PlayScript(const std::string& name);
    bool StartExploration(std::string* unavailable_reason = nullptr);
    bool IsRoutineRunning() const;
    void SetDurationUnit(int delay_ms);

    bool IsOledEnabled() const;
    bool IsOledAvailable() const;
    esp_err_t OledLastError() const;
    void ApplyOledExtension();
    OledConfig GetOledConfig() const;
    bool ConfigureOled(const OledConfig& config);
    bool SetOledMode(int mode);
    bool SetOledMarqueeSpeed(int speed);
    bool SaveOledMessage(const std::string& text, int speed, int font_size);
    void ReinitializeOled();
    std::string ShowIp();
    bool ShowOledText(std::string text, int duration_ms, int speed = 2);
    bool ShowPaymentQr(int duration_ms);
    QrConfig GetQrConfig() const;
    bool ConfigureQr(const QrConfig& config);
    bool ShowQr(std::string payload, std::string caption, int duration_ms);
    bool ShowIpQr(int duration_ms);
    void SetEmotion(std::string emotion);

    int GetTftRotation() const;
    bool SetTftRotation(int rotation);
    BootAudioConfig GetBootAudioConfig() const;
    bool SetBootAudioConfig(const BootAudioConfig& config);

    WebPromptQueueResult QueueWebPrompt(std::string prompt);
    bool CancelWebPromptConversation();
    bool WakeWordEnabled() const;
    void ConfigureWakeWord(bool enabled);
    std::string WakeWordModel() const;
    std::vector<std::pair<std::string, std::string>> SupportedWakeWords() const;
    bool IsSupportedWakeWordModel(const std::string& model) const;
    static bool IsInstalledWakeWordModel(const std::string& model);
    static bool HasInstalledWakeWordModels();
    bool ConfigureWakeWordModel(const std::string& model);
    std::string ConversationLanguage() const;
    bool ConfigureConversationLanguage(const std::string& language);
    WebPromptStatus GetWebPromptStatus(uint32_t request_id = 0);
    std::expected<std::string, std::string> ConsumeWebPrompt();

private:
    struct ScriptStep {
        std::string action;
        int value;
        int duration;
    };
    static bool DecodeScript(const cJSON* steps, std::vector<ScriptStep>& decoded);
    std::string StartScript(std::vector<ScriptStep> steps);
    void StopScript();
    std::mutex script_mutex_;
    std::mutex script_launch_mutex_;
    std::condition_variable script_wake_;
    std::thread script_worker_;
    bool script_running_ = false;
    RobotEdison edison_;
    std::mutex learning_command_mutex_;
    QuickLearningSession quick_learning_;
    void UpdateLearningChatDisplay(const char* role, const char* content);
    std::atomic<bool> weather_stop_{false};
    std::atomic<bool> weather_refresh_requested_{false};
    std::atomic<bool> story_active_{false};
    std::thread weather_worker_;
    RobotSettings& settings_;
    RobotDrive& drive_;
    Vl53l0xSafety distance_safety_;
    SecondaryDisplay& secondary_;
    KyNangSoRobotDisplay& display_;
    SdStorage& storage_;
    std::function<void(int)> apply_tft_rotation_;
    WebChatBridge web_chat_;
    std::shared_ptr<RobotTimeService> time_service_;
    std::shared_ptr<std::atomic<bool>> face_theme_alive_ =
        std::make_shared<std::atomic<bool>>(true);
    std::shared_ptr<std::atomic<bool>> wait_screen_alive_ =
        std::make_shared<std::atomic<bool>>(true);
    std::shared_ptr<std::atomic<bool>> story_ui_alive_ = std::make_shared<std::atomic<bool>>(true);
    std::shared_ptr<std::atomic<bool>> exploration_ui_alive_ =
        std::make_shared<std::atomic<bool>>(true);
    std::shared_ptr<std::atomic<bool>> safety_ui_alive_ = std::make_shared<std::atomic<bool>>(true);
    std::shared_ptr<std::atomic<uint32_t>> exploration_ui_generation_ =
        std::make_shared<std::atomic<uint32_t>>(0);
    std::unique_ptr<FaceThemeService> face_themes_;
    mutable std::mutex wait_screen_mutex_;
    std::shared_ptr<const WaitScreenPack> wait_screen_pack_;
    BluetoothService bluetooth_;
#if CONFIG_KYNANGSO_ROBOT_D1_BLUETOOTH_SUPPORT
    struct BluetoothUiLifetime {
        std::atomic<bool> alive{true};
        std::atomic<bool> pending{false};
    };
    std::shared_ptr<BluetoothUiLifetime> bluetooth_ui_lifetime_ =
        std::make_shared<BluetoothUiLifetime>();
    esp_timer_handle_t bluetooth_ui_timer_ = nullptr;
    std::atomic<bool> bluetooth_ui_active_{false};
    uint32_t bluetooth_operation_id_ = 0;
    int64_t bluetooth_started_us_ = 0;
    int64_t bluetooth_deadline_us_ = 0;
    int64_t bluetooth_finished_us_ = 0;
    size_t bluetooth_selected_ = 0;
    std::string bluetooth_error_;
    int64_t bluetooth_error_until_us_ = 0;
    std::string bluetooth_view_key_;
    std::string bluetooth_oled_key_;
    void UpdateBluetoothUi();
    void CloseBluetoothUi();
#endif
    std::atomic<bool> touch_stop_doubletap_consumed_{false};
    std::mutex config_mutex_;
};

}  // namespace kynangso

#endif  // KYNANGSO_ROBOT_CONTROLLER_H_
