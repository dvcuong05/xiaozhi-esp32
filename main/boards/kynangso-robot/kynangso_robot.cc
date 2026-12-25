#include "application.h"
#include "assets/lang_config.h"
#include "button.h"
#include "codecs/no_audio_codec.h"
#include "config.h"
#include "core/robot_controller.h"
#include "core/robot_settings.h"
#include "display/oled/secondary_display.h"
#include "display/tft/kynangso_robot_display.h"
#include "features/firmware/robot_ota.h"
#include "features/live_tv/robot_live_tv.h"
#include "features/live_tv/robot_tv_controller.h"
#include "features/motion/robot_drive.h"
#include "features/sepay/credit_voice.h"
#include "features/storage/sd_storage.h"
#include "features/time/vietnamese_lunar_calendar.h"
#include "features/traffic_camera/robot_traffic_camera.h"
#include "integration/robot_bridge_provisioning.h"
#include "integration/robot_mcp_tools.h"
#include "led/single_led.h"
#include "web/server/web_server.h"
#include "wifi_board.h"

#include <driver/spi_common.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_log.h>
#include <esp_lvgl_port.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <cJSON.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#define TAG "KYNANGSO_ROBOT"

namespace {
using SdMusicTrack = kynangso::SdStorage::MusicTrack;

class SdMusicPlaylistSession : public std::enable_shared_from_this<SdMusicPlaylistSession> {
public:
    SdMusicPlaylistSession(kynangso::SdStorage& storage, Application& application,
                           std::vector<SdMusicTrack> tracks)
        : storage_(storage), application_(application), tracks_(std::move(tracks)) {}

    kynangso::SdStorage::Result Start() {
        uint32_t generation;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (tracks_.empty())
                return {kynangso::SdStorage::Code::NotFound, "Danh sách phát đang trống."};
            active_ = true;
            current_index_ = 0;
            generation = ++generation_;
        }
        return QueueTrack(generation, 0);
    }

    size_t TrackCount() const { return tracks_.size(); }

    void Cancel() {
        std::lock_guard<std::mutex> lock(mutex_);
        active_ = false;
        ++generation_;
    }

    bool SkipNext(const std::string& current_path) {
        size_t next_index;
        uint32_t generation;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!active_ || current_index_ + 1 >= tracks_.size() ||
                tracks_[current_index_].path != current_path) {
                return false;
            }
            next_index = ++current_index_;
            generation = ++generation_;
        }

        if (auto result = QueueTrack(generation, next_index); !result) {
            ESP_LOGE(TAG, "Could not skip to SD track: %s", result.message.c_str());
            return false;
        }
        return true;
    }

private:
    kynangso::SdStorage& storage_;
    Application& application_;
    std::vector<SdMusicTrack> tracks_;
    std::mutex mutex_;
    size_t current_index_ = 0;
    uint32_t generation_ = 0;
    bool active_ = false;

    kynangso::SdStorage::Result QueueTrack(uint32_t generation, size_t index) {
        SdMusicTrack track;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!active_ || generation_ != generation || current_index_ != index ||
                index >= tracks_.size()) {
                return {kynangso::SdStorage::Code::Busy, "Danh sách phát đã thay đổi."};
            }
            track = tracks_[index];
        }

        NotifyPlayer::InputFactory input;
        if (auto result = storage_.CreateAudioInput(track.path, input); !result) {
            std::lock_guard<std::mutex> lock(mutex_);
            if (generation_ == generation)
                active_ = false;
            ESP_LOGE(TAG, "SD sequence stopped at %s: %s", track.path.c_str(),
                     result.message.c_str());
            return result;
        }

        MediaPlaybackMetadata metadata;
        storage_.GetMusicMetadata(track.path, metadata);
        auto self = shared_from_this();
        auto finished = [self, generation, index](uint32_t, bool success) {
            self->OnTrackFinished(generation, index, success);
        };
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!active_ || generation_ != generation || current_index_ != index)
                return {kynangso::SdStorage::Code::Busy, "Danh sách phát đã bị thay thế."};
            application_.RequestLocalMedia(std::move(metadata), std::move(input),
                                           std::move(finished));
        }
        return {};
    }

    void OnTrackFinished(uint32_t generation, size_t index, bool success) {
        size_t next_index;
        uint32_t next_generation;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!active_ || generation_ != generation || current_index_ != index)
                return;
            if (!success || index + 1 >= tracks_.size()) {
                active_ = false;
                return;
            }
            next_index = ++current_index_;
            next_generation = ++generation_;
        }

        if (auto result = QueueTrack(next_generation, next_index); !result)
            ESP_LOGE(TAG, "SD playlist ended: %s", result.message.c_str());
    }
};
}  // namespace

class KyNangSoRobot : public WifiBoard {
private:
    Button boot_button_;
    Button volume_up_button_;
    Button volume_down_button_;
    std::unique_ptr<Button> touch_button_;
    bool touch_speaking_preview_ = false;
    KyNangSoRobotDisplay* display_ = nullptr;
    RobotDrive* drive_ = nullptr;
    kynangso::RobotSettings settings_;
    kynangso::SecondaryDisplay secondary_display_{settings_};
    kynangso::SdStorage sd_storage_;
    std::unique_ptr<kynangso::RobotLiveTv> live_tv_;
    std::unique_ptr<kynangso::RobotTvController> tv_controller_;
    std::unique_ptr<kynangso::RobotTrafficCamera> traffic_camera_;
    std::mutex sd_playlist_mutex_;
    std::weak_ptr<SdMusicPlaylistSession> sd_playlist_;
    std::unique_ptr<kynangso::RobotController> controller_;
    WebServer* web_server_ = nullptr;
    std::mutex wifi_power_mutex_;
    PowerSaveLevel requested_wifi_power_ = PowerSaveLevel::BALANCED;
    unsigned joystick_wifi_sessions_ = 0;

    void SetJoystickWifiActive(bool active) {
        std::lock_guard<std::mutex> lock(wifi_power_mutex_);
        if (active) {
            if (++joystick_wifi_sessions_ == 1)
                WifiBoard::SetPowerSaveLevel(PowerSaveLevel::PERFORMANCE);
        } else if (joystick_wifi_sessions_ && --joystick_wifi_sessions_ == 0) {
            WifiBoard::SetPowerSaveLevel(requested_wifi_power_);
        }
    }
    bool web_server_started_ = false;
    esp_timer_handle_t ip_display_timer_ = nullptr;

    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = DISPLAY_MOSI_PIN;
        buscfg.miso_io_num = GPIO_NUM_NC;
        buscfg.sclk_io_num = DISPLAY_CLK_PIN;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeSt7789Display() {
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_handle_t panel = nullptr;

        ESP_LOGD(TAG, "Thiết lập LCD");
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS_PIN;
        io_config.dc_gpio_num = DISPLAY_DC_PIN;
        io_config.spi_mode = DISPLAY_SPI_MODE;
        io_config.pclk_hz = 40 * 1000 * 1000;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

        ESP_LOGD(TAG, "Cài đặt LCD driver");
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST_PIN;
        panel_config.rgb_ele_order = DISPLAY_RGB_ORDER;
        panel_config.bits_per_pixel = 16;
        ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));

        esp_lcd_panel_reset(panel);
        esp_lcd_panel_init(panel);
        esp_lcd_panel_invert_color(panel, DISPLAY_INVERT_COLOR);
        ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel, DISPLAY_PANEL_GAP_X, DISPLAY_PANEL_GAP_Y));
        esp_lcd_panel_swap_xy(panel, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);

        ESP_LOGI(TAG, "TFT panel geometry %dx%d, RAM gap (%d,%d)", DISPLAY_WIDTH, DISPLAY_HEIGHT,
                 DISPLAY_PANEL_GAP_X, DISPLAY_PANEL_GAP_Y);

        display_ = new KyNangSoRobotDisplay(panel_io, panel, DISPLAY_WIDTH, DISPLAY_HEIGHT,
                                            DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y, DISPLAY_MIRROR_X,
                                            DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            if (controller_ && controller_->HandleBluetoothButton(0))
                return;
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });

        volume_up_button_.OnClick([this]() {
            if (controller_ && controller_->HandleBluetoothButton(-1))
                return;
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() + 10;
            if (volume > 100) {
                volume = 100;
            }
            codec->SetOutputVolume(volume);
            GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume));
        });

        volume_up_button_.OnLongPress([this]() {
            if (controller_ && controller_->HandleBluetoothButton(-1))
                return;
            GetAudioCodec()->SetOutputVolume(100);
            GetDisplay()->ShowNotification(Lang::Strings::MAX_VOLUME);
        });

        volume_down_button_.OnClick([this]() {
            if (controller_ && controller_->HandleBluetoothButton(1))
                return;
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() - 10;
            if (volume < 0) {
                volume = 0;
            }
            codec->SetOutputVolume(volume);
            GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume));
        });

        volume_down_button_.OnLongPress([this]() {
            if (controller_ && controller_->HandleBluetoothButton(2))
                return;
            GetAudioCodec()->SetOutputVolume(0);
            GetDisplay()->ShowNotification(Lang::Strings::MUTED);
        });

        if (kynangso::RobotSettings().LoadExtensions().touch) {
            touch_button_ = std::make_unique<Button>(
                static_cast<gpio_num_t>(
                    CONFIG_KYNANGSO_ROBOT_TOUCH_GPIO < 0 ? 20 : CONFIG_KYNANGSO_ROBOT_TOUCH_GPIO),
                true, 1200, 350);
            // The button component waits for the double-click window before emitting
            // a single click. Keep playlist/player changes on the application task.
            touch_button_->OnClick([this]() { HandleTouchTap(); });

            touch_button_->OnDoubleClick([this]() { HandleTouchDoubleTap(); });

            touch_button_->OnLongPress([this]() { HandleTouchHold(); });
        }
    }

    void HandleTouchTap() {
        if (traffic_camera_ && traffic_camera_->HandleSelectionTap())
            return;
        if (controller_ && controller_->HandleBluetoothButton(1))
            return;
        Application::GetInstance().Schedule([this]() {
            if (controller_ && controller_->TimeService().DismissAlert())
                return;
            if (controller_)
                controller_->Edison().Play(kynangso::RobotEdison::Effect::Celebrate);
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateNotifying) {
                if (app.SkipOnlinePlaylistTrack())
                    return;
                const auto playback = app.GetLocalMediaPlaybackStatus();
                if (!playback.active)
                    return;
                std::shared_ptr<SdMusicPlaylistSession> playlist;
                {
                    std::lock_guard<std::mutex> lock(sd_playlist_mutex_);
                    playlist = sd_playlist_.lock();
                }
                if (playlist && playlist->SkipNext(playback.metadata.source_path))
                    ESP_LOGI(TAG, "Touch skipped to the next SD playlist track");
                return;
            }
            if (app.GetDeviceState() != kDeviceStateIdle || controller_ == nullptr) {
                return;
            }
            auto config = controller_->GetFaceConfig();
            const char* expression;
            if (config.idle_emotion == kynangso::kFaceEmotionCount - 1 &&
                !touch_speaking_preview_) {
                touch_speaking_preview_ = true;
                expression = "speaking";
                display_->PreviewFaceEmotion(expression, 5000);
            } else {
                touch_speaking_preview_ = false;
                config.idle_emotion = (config.idle_emotion + 1) % kynangso::kFaceEmotionCount;
                if (!controller_->ConfigureFace(config)) {
                    ESP_LOGW(TAG, "Khong the luu bieu cam mac dinh tu cam bien cham");
                    return;
                }
                expression = kynangso::kFaceEmotions[config.idle_emotion];
            }
            const std::string path = std::string("/robot/sounds/touch/") + expression + ".mp3";
            NotifyPlayer::InputFactory input;
            if (!sd_storage_.CreateAudioInput(path, input)) {
                app.PlaySound(Lang::Sounds::OGG_POPUP);
                return;
            }
            MediaPlaybackMetadata metadata;
            metadata.title = "Âm báo chạm";
            metadata.source_path = path;
            metadata.preserve_display = true;
            app.RequestLocalMedia(std::move(metadata), std::move(input));
        });
    }

    void HandleTouchDoubleTap() {
        auto& app = Application::GetInstance();
        if (traffic_camera_ && traffic_camera_->HandleSelectionConfirm())
            return;
        if (traffic_camera_ && traffic_camera_->IsActive()) {
            traffic_camera_->Stop(true);
            return;
        }
        if (controller_) {
            const auto motion_stop = controller_->ConsumeTouchStopForActiveMotion();
            if (motion_stop == kynangso::TouchMotionStopResult::StopAndListen) {
                controller_->Stop();
                app.Schedule([]() {
                    auto& app = Application::GetInstance();
                    if (app.GetDeviceState() != kDeviceStateIdle)
                        app.SetDeviceState(kDeviceStateIdle);
                    // Controller::Stop restores the OLED first. The normal chat
                    // toggle then opens listening using the existing audio path.
                    app.ToggleChatState();
                });
                ESP_LOGI(TAG, "Touch double-tap stopped motion, restored OLED, then started chat");
                return;
            }
            if (motion_stop == kynangso::TouchMotionStopResult::AlreadyStopping)
                return;
        }
        if (controller_ && controller_->HandleBluetoothButton(0))
            return;
        if (controller_ && controller_->TimeService().DismissAlert())
            return;
        const auto state = app.GetDeviceState();
        if (live_tv_ && live_tv_->IsActive()) {
            live_tv_->Stop();
            return;
        }
        if (state == kDeviceStateRadio) {
            ClearSdPlaylist();
            app.RequestStopRadio();
            return;
        }
        if (state == kDeviceStateNotifying) {
            // Stops online or local media only; RequestStopMedia leaves
            // unrelated notification sounds alone.
            ClearSdPlaylist();
            app.RequestStopMedia();
            return;
        }
        if (controller_ && controller_->StopStory()) {
            app.Schedule([state]() {
                auto& app = Application::GetInstance();
                if (state == kDeviceStateSpeaking)
                    app.StartListening();
                else if (state == kDeviceStateListening)
                    app.StopListening();
            });
            ESP_LOGI(TAG, "Touch double-tap interrupted the active story");
            return;
        }
        if (controller_ && controller_->CancelWebPromptConversation()) {
            ESP_LOGI(TAG, "Touch double-tap canceled the web chat and returned the robot to idle");
            return;
        }
        app.Schedule([this]() {
            auto& app = Application::GetInstance();
            const auto state = app.GetDeviceState();
            if (controller_ && controller_->EndLearning()) {
                if (state == kDeviceStateSpeaking || state == kDeviceStateListening)
                    app.ToggleChatState();
                return;
            }
            if (state == kDeviceStateIdle) {
                app.ToggleChatState();
            } else if (state == kDeviceStateListening) {
                app.StopListening();
            } else if (state == kDeviceStateSpeaking) {
                app.StartListening();
            }
        });
    }

    void HandleTouchHold() {
        if (traffic_camera_ && traffic_camera_->HandleSelectionCancel())
            return;
        // Stop the wheels immediately, including an active routine or an
        // emotion pulse. Do not route this safety action through the UI queue.
        if (controller_) {
            controller_->Stop();
        } else if (drive_ != nullptr) {
            drive_->Stop();
        }
        if (controller_) {
            controller_->HandleBluetoothButton(2);
        }
    }

    void SetSdPlaylist(const std::shared_ptr<SdMusicPlaylistSession>& playlist) {
        std::lock_guard<std::mutex> lock(sd_playlist_mutex_);
        if (auto previous = sd_playlist_.lock(); previous && previous != playlist)
            previous->Cancel();
        sd_playlist_ = playlist;
    }

    void ClearSdPlaylist(const std::shared_ptr<SdMusicPlaylistSession>& expected = nullptr) {
        std::lock_guard<std::mutex> lock(sd_playlist_mutex_);
        auto current = sd_playlist_.lock();
        if (!expected || current == expected) {
            if (current)
                current->Cancel();
            sd_playlist_.reset();
        }
    }

    void ShowIpAddress() {
        const std::string address = controller_->ShowIp();
        if (!address.empty()) {
            ESP_LOGI(TAG, "IP Webserver: %s", address.c_str());
            Application::GetInstance().ReportBootEvent(BootStage::IpAcquired, address);
        } else {
            ESP_LOGW(TAG, "WiFi chua ket noi trong ShowIpAddress");
        }
    }

    void ScheduleIpAddressDisplay() {
        if (ip_display_timer_ == nullptr) {
            return;
        }

        // Show it once more after activation has normally finished. This is
        // intentionally delayed because HandleActivationDoneEvent replaces
        // the notification while the protocol is being initialized.
        esp_timer_stop(ip_display_timer_);
        ESP_ERROR_CHECK(esp_timer_start_once(ip_display_timer_, 5000000));
    }

    void SetNetworkEventCallback(NetworkEventCallback callback) override {
        ESP_LOGI(TAG, "SetNetworkEventCallback duoc goi");
        // Chain the callbacks: first call the passed callback, then our own
        WifiBoard::SetNetworkEventCallback(
            [this, callback](NetworkEvent event, const std::string& data) {
                ESP_LOGI(TAG, "Su kien mang: %d", static_cast<int>(event));

                // Call the original callback (from Application)
                if (callback) {
                    callback(event, data);
                }

                // Handle web server start on connection
                if (event == NetworkEvent::Connected) {
                    ESP_LOGI(TAG, "WiFi da ket noi, dang khoi dong web server");
                    Application::GetInstance().Schedule([this]() {
                        if (web_server_ != nullptr) {
                            if (!web_server_started_) {
                                ESP_LOGI(TAG, "Dang khoi dong web server tren cong 80");
                                web_server_started_ = web_server_->Start(80);
                            }
                            ShowIpAddress();
                            ScheduleIpAddressDisplay();
                        }
                    });
                }
            });
    }

    void SetTftRotation(int degrees) {
        if (degrees != 0 && degrees != 90 && degrees != 180 && degrees != 270) {
            return;
        }
        if (!lvgl_port_lock(1000)) {
            ESP_LOGE(TAG, "Khong the khoa LVGL de xoay TFT");
            return;
        }
        lv_display_t* lcd = lv_display_get_default();
        if (lcd != nullptr) {
            lv_display_set_rotation(lcd, static_cast<lv_display_rotation_t>(degrees / 90));
            // LVGL's resolution update invalidates the system layer, but the
            // ST7789 retains old pixels outside the next partial refresh.
            // Redraw the entire active screen after changing MADCTL.
            lv_obj_invalidate(lv_display_get_screen_active(lcd));
            lv_obj_invalidate(lv_display_get_layer_top(lcd));
            lv_obj_invalidate(lv_display_get_layer_sys(lcd));
            // Runtime changes happen while the display is using partial
            // refresh. Flush the invalidated frame immediately so pixels
            // rendered with the previous MADCTL orientation are not left on
            // the panel beside the newly rotated content.
            lv_refr_now(lcd);
            ESP_LOGI(TAG, "TFT rotation applied: %d degrees", degrees);
        }
        lvgl_port_unlock();
    }

protected:
    const char* GetWifiConfigSsidPrefix() const override { return "KyNangSo-Robot"; }

public:
    void SetPowerSaveLevel(PowerSaveLevel level) override {
        std::lock_guard<std::mutex> lock(wifi_power_mutex_);
        // Keep discovery and the first joystick handshake responsive at idle.
        requested_wifi_power_ =
            level == PowerSaveLevel::LOW_POWER ? PowerSaveLevel::BALANCED : level;
        if (joystick_wifi_sessions_ == 0)
            WifiBoard::SetPowerSaveLevel(requested_wifi_power_);
    }

    bool HandleDeviceBridgeCommand(const std::string& payload_json, std::string* result_json,
                                   std::string* error) override {
        auto reject = [error](const char* message) {
            if (error)
                *error = message;
            return false;
        };
        cJSON* root = cJSON_ParseWithLength(payload_json.data(), payload_json.size());
        const cJSON* type = cJSON_GetObjectItemCaseSensitive(root, "type");
        const bool sd_command = cJSON_IsString(type) && type->valuestring &&
                                std::strncmp(type->valuestring, "sd.", 3) == 0;
        const bool tv_command = cJSON_IsString(type) && type->valuestring &&
                                std::strncmp(type->valuestring, "tv.", 3) == 0;
        const bool camera_command = cJSON_IsString(type) && type->valuestring &&
                                    std::strncmp(type->valuestring, "camera.", 7) == 0;
        const bool display_command = cJSON_IsString(type) && type->valuestring &&
                                     std::strncmp(type->valuestring, "display.", 8) == 0;
        const bool wheel_command = cJSON_IsString(type) && type->valuestring &&
                                   std::strncmp(type->valuestring, "wheel.", 6) == 0;
        const bool calendar_command = cJSON_IsString(type) && type->valuestring &&
                                      std::strcmp(type->valuestring, "calendar.lunar.events") == 0;
        const bool numerology_command = cJSON_IsString(type) && type->valuestring &&
                                        std::strcmp(type->valuestring, "numerology.reading") == 0;
        const bool feng_shui_command = cJSON_IsString(type) && type->valuestring &&
                                       std::strcmp(type->valuestring, "feng_shui.reading") == 0;
        if (cJSON_IsString(type) && std::strcmp(type->valuestring, "bank.credit") == 0) {
            const auto* sound = cJSON_GetObjectItemCaseSensitive(root, "sound");
            const auto* voice = cJSON_GetObjectItemCaseSensitive(root, "voice");
            const auto* demo = cJSON_GetObjectItemCaseSensitive(root, "demo");
            const auto* amount = cJSON_GetObjectItemCaseSensitive(root, "amount");
            const char* digits = cJSON_GetStringValue(amount);
            if (!cJSON_IsBool(sound) || (voice && !cJSON_IsBool(voice)) || !cJSON_IsBool(demo) ||
                (amount && (!digits || !*digits || *digits == '0' || std::strlen(digits) > 15 ||
                            std::strspn(digits, "0123456789") != std::strlen(digits)))) {
                cJSON_Delete(root);
                return reject("Invalid credit notification");
            }
            std::string label = digits ? digits : "Có tiền vào";
            if (digits) {
                for (int i = static_cast<int>(label.size()) - 3; i > 0; i -= 3)
                    label.insert(i, ".");
                label = "+" + label;
            }
            const bool speak = cJSON_IsTrue(voice);
            const std::string spoken_amount = digits ? digits : "";
            const bool ring = cJSON_IsTrue(sound);
            const bool sample = cJSON_IsTrue(demo);
            cJSON_Delete(root);
            Application::GetInstance().Schedule([this, label, ring, sample, speak,
                                                 spoken_amount]() {
                kynangso::UpcomingScheduleList view;
                view.clock_ready = true;
                view.events.push_back({{}, {}, label, {}});
                auto& app = Application::GetInstance();
                const char* heading = sample ? "Mẫu thử" : "Tiền vào";
                if (display_ &&
                    display_->StartDailyBriefing(std::move(view), true, heading, false, "SePay") &&
                    ring && app.GetDeviceState() == kDeviceStateIdle &&
                    (!speak || !kynangso::SpeakCredit(sd_storage_, spoken_amount, sample)))
                    app.PlaySound(Lang::Sounds::OGG_POPUP);
            });
            if (result_json)
                *result_json = R"({"status":"queued"})";
            return true;
        }
        if (tv_command) {
            cJSON_Delete(root);
            return tv_controller_ &&
                   tv_controller_->HandleCommand(payload_json, result_json, error);
        }
        if (camera_command) {
            cJSON_Delete(root);
            return traffic_camera_ &&
                   traffic_camera_->HandleCommand(payload_json, result_json, error);
        }
        if (!cJSON_IsObject(root) ||
            (!sd_command && !tv_command && !camera_command && !display_command && !wheel_command &&
             !calendar_command && !numerology_command && !feng_shui_command)) {
            cJSON_Delete(root);
            return reject("unsupported board command");
        }
        const std::string command(type->valuestring);
        cJSON* response = cJSON_CreateObject();
        bool accepted = false;
        if (numerology_command || feng_shui_command) {
            const auto is_integer = [](const cJSON* value) {
                return cJSON_IsNumber(value) && value->valuedouble == value->valueint;
            };
            const auto is_bounded_text = [](const cJSON* value, size_t maximum_bytes) {
                if (!cJSON_IsString(value) || value->valuestring == nullptr ||
                    value->valuestring[0] == '\0' ||
                    std::strlen(value->valuestring) > maximum_bytes)
                    return false;
                return std::none_of(
                    value->valuestring, value->valuestring + std::strlen(value->valuestring),
                    [](unsigned char character) { return character < 0x20 || character == 0x7f; });
            };
            kynangso::CulturalReading reading;
            if (numerology_command) {
                const cJSON* life_path_json = cJSON_GetObjectItemCaseSensitive(root, "life_path");
                const cJSON* personal_day_json =
                    cJSON_GetObjectItemCaseSensitive(root, "personal_day");
                const cJSON* headline_json = cJSON_GetObjectItemCaseSensitive(root, "headline");
                const cJSON* profile_json = cJSON_GetObjectItemCaseSensitive(root, "profile");
                const cJSON* suggestion_json = cJSON_GetObjectItemCaseSensitive(root, "suggestion");
                const cJSON* color_json = cJSON_GetObjectItemCaseSensitive(root, "lucky_color");
                const cJSON* disclaimer_json = cJSON_GetObjectItemCaseSensitive(root, "disclaimer");
                reading.primary_number = is_integer(life_path_json) ? life_path_json->valueint : 0;
                const int personal_day =
                    is_integer(personal_day_json) ? personal_day_json->valueint : 0;
                const bool supported_number =
                    (reading.primary_number >= 1 && reading.primary_number <= 9) ||
                    reading.primary_number == 11 || reading.primary_number == 22 ||
                    reading.primary_number == 33;
                const bool valid =
                    supported_number && personal_day >= 1 && personal_day <= 9 &&
                    is_bounded_text(headline_json, 64) && is_bounded_text(profile_json, 96) &&
                    is_bounded_text(suggestion_json, 160) && is_bounded_text(color_json, 32) &&
                    is_bounded_text(disclaimer_json, 64) && controller_;
                if (!valid) {
                    cJSON_Delete(response);
                    cJSON_Delete(root);
                    return reject("numerology.reading contains invalid or oversized fields");
                }
                reading.title = "THẦN SỐ HỌC VUI";
                reading.profile = profile_json->valuestring;
                reading.section_title = "CHỦ ĐỀ HÔM NAY · " + std::to_string(personal_day);
                reading.headline = headline_json->valuestring;
                reading.suggestion = suggestion_json->valuestring;
                reading.accent = std::string("MÀU GỢI Ý VUI · ") + color_json->valuestring;
                reading.disclaimer = disclaimer_json->valuestring;
                cJSON_AddNumberToObject(response, "life_path", reading.primary_number);
                cJSON_AddNumberToObject(response, "personal_day", personal_day);
            } else {
                const cJSON* kua_json = cJSON_GetObjectItemCaseSensitive(root, "kua");
                const cJSON* profile_json = cJSON_GetObjectItemCaseSensitive(root, "profile");
                const cJSON* section_json = cJSON_GetObjectItemCaseSensitive(root, "section_title");
                const cJSON* headline_json = cJSON_GetObjectItemCaseSensitive(root, "headline");
                const cJSON* suggestion_json = cJSON_GetObjectItemCaseSensitive(root, "suggestion");
                const cJSON* accent_json = cJSON_GetObjectItemCaseSensitive(root, "accent");
                const cJSON* disclaimer_json = cJSON_GetObjectItemCaseSensitive(root, "disclaimer");
                reading.primary_number = is_integer(kua_json) ? kua_json->valueint : 0;
                const bool valid =
                    reading.primary_number >= 1 && reading.primary_number <= 9 &&
                    reading.primary_number != 5 && is_bounded_text(profile_json, 96) &&
                    is_bounded_text(section_json, 48) && is_bounded_text(headline_json, 80) &&
                    is_bounded_text(suggestion_json, 160) && is_bounded_text(accent_json, 32) &&
                    is_bounded_text(disclaimer_json, 64) && controller_;
                if (!valid) {
                    cJSON_Delete(response);
                    cJSON_Delete(root);
                    return reject("feng_shui.reading contains invalid or oversized fields");
                }
                reading.title = "PHONG THỦY BÁT TRẠCH";
                reading.profile = profile_json->valuestring;
                reading.section_title = section_json->valuestring;
                reading.headline = headline_json->valuestring;
                reading.suggestion = suggestion_json->valuestring;
                reading.accent = accent_json->valuestring;
                reading.disclaimer = disclaimer_json->valuestring;
                cJSON_AddNumberToObject(response, "kua", reading.primary_number);
            }
            controller_->ShowCulturalReading(std::move(reading));
            cJSON_AddStringToObject(response, "status", "queued");
            cJSON_AddNumberToObject(response, "duration_ms", 30000);
            accepted = true;
        } else if (command == "calendar.lunar.events") {
            const cJSON* day_json = cJSON_GetObjectItemCaseSensitive(root, "day");
            const cJSON* month_json = cJSON_GetObjectItemCaseSensitive(root, "month");
            const cJSON* year_json = cJSON_GetObjectItemCaseSensitive(root, "year");
            const cJSON* events_json = cJSON_GetObjectItemCaseSensitive(root, "events");
            const auto is_integer = [](const cJSON* value) {
                return cJSON_IsNumber(value) && value->valuedouble == value->valueint;
            };
            const int day = is_integer(day_json) ? day_json->valueint : 0;
            const int month = is_integer(month_json) ? month_json->valueint : 0;
            const int year = is_integer(year_json) ? year_json->valueint : 0;
            kynangso::LunarCalendarEvents events{};
            size_t event_count = 0;
            if (cJSON_IsArray(events_json) &&
                cJSON_GetArraySize(events_json) <= kynangso::kMaxLunarCalendarEvents) {
                const cJSON* item = nullptr;
                cJSON_ArrayForEach (item, events_json) {
                    if (!cJSON_IsObject(item)) {
                        event_count = kynangso::kMaxLunarCalendarEvents + 1;
                        break;
                    }
                    const cJSON* title_json = cJSON_GetObjectItemCaseSensitive(item, "title");
                    const cJSON* icon_json = cJSON_GetObjectItemCaseSensitive(item, "icon");
                    if (!cJSON_IsString(title_json) || !title_json->valuestring ||
                        title_json->valuestring[0] == '\0' ||
                        std::strlen(title_json->valuestring) >=
                            kynangso::kLunarCalendarEventTitleBytes ||
                        !is_integer(icon_json) || icon_json->valueint < 0 ||
                        icon_json->valueint > 3) {
                        event_count = kynangso::kMaxLunarCalendarEvents + 1;
                        break;
                    }
                    auto& event = events[event_count++];
                    std::snprintf(event.title.data(), event.title.size(), "%s",
                                  title_json->valuestring);
                    event.icon = static_cast<uint8_t>(icon_json->valueint);
                }
            } else {
                event_count = kynangso::kMaxLunarCalendarEvents + 1;
            }

            kynangso::VietnameseLunarDate lunar{};
            if (!controller_ || event_count > kynangso::kMaxLunarCalendarEvents ||
                !kynangso::SolarToVietnameseLunarDate(day, month, year, &lunar)) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("calendar.lunar.events requires a valid date and event list");
            }
            controller_->ShowLunarCalendarResult(day, month, year, lunar, events, event_count,
                                                 true);
            cJSON_AddStringToObject(response, "status", "queued");
            cJSON_AddNumberToObject(response, "lunar_day", lunar.day);
            cJSON_AddNumberToObject(response, "lunar_month", lunar.month);
            cJSON_AddNumberToObject(response, "lunar_year", lunar.year);
            cJSON_AddBoolToObject(response, "leap_month", lunar.leap_month);
            accepted = true;
        } else if (command == "display.weather") {
            const cJSON* summary_json = cJSON_GetObjectItemCaseSensitive(root, "summary");
            if (!cJSON_IsString(summary_json) || !summary_json->valuestring ||
                std::strlen(summary_json->valuestring) > 192 || !controller_ ||
                !controller_->SetInfoShuttleWeather(summary_json->valuestring)) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("display.weather requires a summary of at most 192 bytes");
            }
            cJSON_AddStringToObject(response, "status", "queued");
            accepted = true;
        } else if (command == "display.news") {
            const cJSON* headline_json = cJSON_GetObjectItemCaseSensitive(root, "headline");
            const cJSON* source_json = cJSON_GetObjectItemCaseSensitive(root, "source");
            if (!cJSON_IsString(headline_json) || !headline_json->valuestring ||
                !cJSON_IsString(source_json) || !source_json->valuestring || !controller_ ||
                !controller_->ShowNews(headline_json->valuestring, source_json->valuestring)) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("display.news requires a short headline and source");
            }
            cJSON_AddStringToObject(response, "status", "queued");
            cJSON_AddBoolToObject(response, "oled_available", controller_->IsOledAvailable());
            accepted = true;
        } else if (command == "display.story") {
            const cJSON* action_json = cJSON_GetObjectItemCaseSensitive(root, "action");
            if (!cJSON_IsString(action_json) || !action_json->valuestring || !controller_) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("display.story requires an action and an available controller");
            }
            if (std::strcmp(action_json->valuestring, "stop") == 0) {
                controller_->StopStory();
                cJSON_AddStringToObject(response, "status", "stopped");
                accepted = true;
            } else if (std::strcmp(action_json->valuestring, "start") == 0) {
                const cJSON* title_json = cJSON_GetObjectItemCaseSensitive(root, "title");
                const cJSON* category_json = cJSON_GetObjectItemCaseSensitive(root, "category");
                const cJSON* duration_json =
                    cJSON_GetObjectItemCaseSensitive(root, "duration_seconds");
                if (!cJSON_IsString(title_json) || !title_json->valuestring ||
                    !cJSON_IsString(category_json) || !category_json->valuestring ||
                    !cJSON_IsNumber(duration_json) ||
                    duration_json->valuedouble != duration_json->valueint ||
                    !controller_->ShowStory(title_json->valuestring, category_json->valuestring,
                                            duration_json->valueint)) {
                    cJSON_Delete(response);
                    cJSON_Delete(root);
                    return reject(
                        "display.story start requires a valid title, category and duration");
                }
                cJSON_AddStringToObject(response, "status", "queued");
                cJSON_AddNumberToObject(response, "duration_seconds", duration_json->valueint);
                cJSON_AddBoolToObject(response, "oled_available", controller_->IsOledAvailable());
                accepted = true;
            } else {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("display.story action must be start or stop");
            }
        } else if (command == "display.market_bulletin") {
            const cJSON* tiles_json = cJSON_GetObjectItemCaseSensitive(root, "tiles");
            kynangso::MarketBulletin bulletin{};
            bool valid = cJSON_IsArray(tiles_json) && cJSON_GetArraySize(tiles_json) >= 1 &&
                         cJSON_GetArraySize(tiles_json) <= kynangso::kMarketBulletinMaxTiles;
            if (valid) {
                const cJSON* tile_json = nullptr;
                cJSON_ArrayForEach (tile_json, tiles_json) {
                    if (!cJSON_IsObject(tile_json)) {
                        valid = false;
                        break;
                    }
                    const cJSON* category_json =
                        cJSON_GetObjectItemCaseSensitive(tile_json, "category");
                    const cJSON* updated_json =
                        cJSON_GetObjectItemCaseSensitive(tile_json, "updated_at");
                    const cJSON* available_json =
                        cJSON_GetObjectItemCaseSensitive(tile_json, "available");
                    const cJSON* stale_json = cJSON_GetObjectItemCaseSensitive(tile_json, "stale");
                    const cJSON* rows_json = cJSON_GetObjectItemCaseSensitive(tile_json, "rows");
                    if (!cJSON_IsString(category_json) || !category_json->valuestring ||
                        !cJSON_IsString(updated_json) || !updated_json->valuestring ||
                        !cJSON_IsBool(available_json) || !cJSON_IsBool(stale_json) ||
                        !cJSON_IsArray(rows_json) ||
                        cJSON_GetArraySize(rows_json) > kynangso::kMarketBulletinMaxRows ||
                        std::strlen(category_json->valuestring) > 24 ||
                        std::strlen(updated_json->valuestring) > 32) {
                        valid = false;
                        break;
                    }

                    auto& tile = bulletin.tiles[bulletin.tile_count++];
                    tile.category = category_json->valuestring;
                    tile.updated_at = updated_json->valuestring;
                    tile.available = cJSON_IsTrue(available_json);
                    tile.stale = cJSON_IsTrue(stale_json);
                    const cJSON* row_json = nullptr;
                    cJSON_ArrayForEach (row_json, rows_json) {
                        if (!cJSON_IsObject(row_json)) {
                            valid = false;
                            break;
                        }
                        const cJSON* label_json =
                            cJSON_GetObjectItemCaseSensitive(row_json, "label");
                        const cJSON* value_json =
                            cJSON_GetObjectItemCaseSensitive(row_json, "value");
                        if (!cJSON_IsString(label_json) || !label_json->valuestring ||
                            !cJSON_IsString(value_json) || !value_json->valuestring ||
                            std::strlen(label_json->valuestring) > 48 ||
                            std::strlen(value_json->valuestring) > 40) {
                            valid = false;
                            break;
                        }
                        auto& row = tile.rows[tile.row_count++];
                        row.label = label_json->valuestring;
                        row.value = value_json->valuestring;
                    }
                    if (!valid)
                        break;
                }
            }
            if (!valid || !controller_ || !controller_->ShowMarketBulletin(std::move(bulletin))) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("display.market_bulletin requires 1-4 bounded market tiles");
            }
            cJSON_AddStringToObject(response, "status", "queued");
            cJSON_AddNumberToObject(response, "tile_count",
                                    static_cast<double>(cJSON_GetArraySize(tiles_json)));
            cJSON_AddNumberToObject(response, "tile_duration_ms", 7000);
            accepted = true;
        } else if (command == "display.football_bulletin") {
            const cJSON* title_json = cJSON_GetObjectItemCaseSensitive(root, "title");
            const cJSON* subtitle_json = cJSON_GetObjectItemCaseSensitive(root, "subtitle");
            const cJSON* layout_json = cJSON_GetObjectItemCaseSensitive(root, "layout");
            const cJSON* rows_json = cJSON_GetObjectItemCaseSensitive(root, "rows");
            const cJSON* dates_json = cJSON_GetObjectItemCaseSensitive(root, "dates");
            kynangso::FootballBulletin bulletin{};
            bool valid_layout = true;
            if (layout_json != nullptr) {
                if (!cJSON_IsString(layout_json) || layout_json->valuestring == nullptr) {
                    valid_layout = false;
                } else if (std::strcmp(layout_json->valuestring, "standings") == 0) {
                    bulletin.layout = kynangso::FootballBulletinLayout::Standings;
                } else if (std::strcmp(layout_json->valuestring, "results") == 0) {
                    bulletin.layout = kynangso::FootballBulletinLayout::Results;
                } else if (std::strcmp(layout_json->valuestring, "fixtures") == 0) {
                    bulletin.layout = kynangso::FootballBulletinLayout::Fixtures;
                } else if (std::strcmp(layout_json->valuestring, "legacy") != 0) {
                    valid_layout = false;
                }
            }
            bool valid =
                cJSON_IsString(title_json) && title_json->valuestring &&
                std::strlen(title_json->valuestring) <= 48 && cJSON_IsString(subtitle_json) &&
                subtitle_json->valuestring && std::strlen(subtitle_json->valuestring) <= 32 &&
                cJSON_IsArray(rows_json) && cJSON_GetArraySize(rows_json) >= 1 &&
                cJSON_GetArraySize(rows_json) <= kynangso::kFootballBulletinMaxRows && valid_layout;
            if (dates_json != nullptr) {
                if (!cJSON_IsArray(dates_json) ||
                    cJSON_GetArraySize(dates_json) > kynangso::kFootballBulletinMaxDates) {
                    valid = false;
                } else {
                    const cJSON* date_json = nullptr;
                    cJSON_ArrayForEach (date_json, dates_json) {
                        if (!cJSON_IsString(date_json) || !date_json->valuestring ||
                            std::strlen(date_json->valuestring) > 5) {
                            valid = false;
                            break;
                        }
                        bulletin.dates[bulletin.date_count++] = date_json->valuestring;
                    }
                }
            }
            if (valid) {
                bulletin.title = title_json->valuestring;
                bulletin.subtitle = subtitle_json->valuestring;
                const cJSON* row_json = nullptr;
                cJSON_ArrayForEach (row_json, rows_json) {
                    if (!cJSON_IsObject(row_json)) {
                        valid = false;
                        break;
                    }
                    const cJSON* label_json = cJSON_GetObjectItemCaseSensitive(row_json, "label");
                    const cJSON* value_json = cJSON_GetObjectItemCaseSensitive(row_json, "value");
                    if (!cJSON_IsString(label_json) || !label_json->valuestring ||
                        !cJSON_IsString(value_json) || !value_json->valuestring ||
                        std::strlen(label_json->valuestring) > 48 ||
                        std::strlen(value_json->valuestring) > 40) {
                        valid = false;
                        break;
                    }
                    auto& row = bulletin.rows[bulletin.row_count++];
                    if (bulletin.layout == kynangso::FootballBulletinLayout::Legacy) {
                        row.left = label_json->valuestring;
                        row.right = value_json->valuestring;
                        continue;
                    }
                    const cJSON* full_left_json =
                        cJSON_GetObjectItemCaseSensitive(row_json, "left");
                    const cJSON* center_json = cJSON_GetObjectItemCaseSensitive(row_json, "center");
                    const cJSON* right_json = cJSON_GetObjectItemCaseSensitive(row_json, "right");
                    const cJSON* left_winner_json =
                        cJSON_GetObjectItemCaseSensitive(row_json, "left_winner");
                    const cJSON* right_winner_json =
                        cJSON_GetObjectItemCaseSensitive(row_json, "right_winner");
                    const cJSON* date_index_json =
                        cJSON_GetObjectItemCaseSensitive(row_json, "date_index");
                    if ((full_left_json != nullptr &&
                         (!cJSON_IsString(full_left_json) || !full_left_json->valuestring ||
                          std::strlen(full_left_json->valuestring) > 72)) ||
                        !cJSON_IsString(center_json) || !center_json->valuestring ||
                        !cJSON_IsString(right_json) || !right_json->valuestring ||
                        std::strlen(center_json->valuestring) > 32 ||
                        std::strlen(right_json->valuestring) > 72 ||
                        (left_winner_json != nullptr && !cJSON_IsBool(left_winner_json)) ||
                        (right_winner_json != nullptr && !cJSON_IsBool(right_winner_json)) ||
                        (date_index_json != nullptr &&
                         (!cJSON_IsNumber(date_index_json) || date_index_json->valueint < 0 ||
                          date_index_json->valueint >= kynangso::kFootballBulletinMaxDates ||
                          (bulletin.date_count > 0 &&
                           static_cast<size_t>(date_index_json->valueint) >=
                               bulletin.date_count)))) {
                        valid = false;
                        break;
                    }
                    row.left = full_left_json != nullptr ? full_left_json->valuestring
                                                         : label_json->valuestring;
                    row.center = center_json->valuestring;
                    row.right = right_json->valuestring;
                    row.left_winner = cJSON_IsTrue(left_winner_json);
                    row.right_winner = cJSON_IsTrue(right_winner_json);
                    if (cJSON_IsNumber(date_index_json))
                        row.date_index = static_cast<size_t>(date_index_json->valueint);
                }
            }
            const size_t accepted_rows = bulletin.row_count;
            if (!valid || !controller_ || !controller_->ShowFootballBulletin(std::move(bulletin))) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject(
                    "display.football_bulletin requires bounded layout, title, subtitle and rows");
            }
            cJSON_AddStringToObject(response, "status", "queued");
            cJSON_AddNumberToObject(response, "row_count", static_cast<double>(accepted_rows));
            cJSON_AddNumberToObject(response, "duration_ms", 30000);
            accepted = true;
        } else if (command == "display.lottery_result") {
            const cJSON* outcome_json = cJSON_GetObjectItemCaseSensitive(root, "outcome");
            const cJSON* title_json = cJSON_GetObjectItemCaseSensitive(root, "title");
            const cJSON* detail_json = cJSON_GetObjectItemCaseSensitive(root, "detail");
            if (!cJSON_IsString(outcome_json) || !outcome_json->valuestring ||
                std::strlen(outcome_json->valuestring) > 12 || !cJSON_IsString(title_json) ||
                !title_json->valuestring || std::strlen(title_json->valuestring) > 72 ||
                !cJSON_IsString(detail_json) || !detail_json->valuestring ||
                std::strlen(detail_json->valuestring) > 128 || !controller_ ||
                !controller_->ShowLotteryResult(outcome_json->valuestring, title_json->valuestring,
                                                detail_json->valuestring)) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject(
                    "display.lottery_result requires a bounded outcome, title and detail");
            }
            cJSON_AddStringToObject(response, "status", "queued");
            cJSON_AddBoolToObject(response, "oled_available", controller_->IsOledAvailable());
            accepted = true;
        } else if (command == "display.lottery_tables") {
            kynangso::LotteryDraw draw;
            draw.title = "Xổ số kiến thiết";
            draw.game = kynangso::LotteryDrawGame::Province;
            auto pages = cJSON_GetObjectItemCaseSensitive(root, "pages");
            bool valid = cJSON_IsArray(pages) && cJSON_GetArraySize(pages) >= 1 &&
                         cJSON_GetArraySize(pages) <= 24;
            const cJSON* page;
            cJSON_ArrayForEach (page, pages) {
                if (!valid)
                    break;
                auto name = cJSON_GetStringValue(cJSON_GetObjectItem(page, "name"));
                auto date = cJSON_GetStringValue(cJSON_GetObjectItem(page, "date"));
                auto prizes = cJSON_GetObjectItem(page, "prizes");
                auto effect = cJSON_GetObjectItem(page, "effect");
                valid = name && date && strlen(name) <= 64 && strlen(date) <= 16 &&
                        cJSON_IsArray(prizes) && cJSON_GetArraySize(prizes) >= 1 &&
                        cJSON_GetArraySize(prizes) <= 12 && cJSON_IsNumber(effect) &&
                        effect->valueint >= 0 && effect->valueint <= 2;
                if (!valid)
                    break;
                kynangso::LotteryPage lottery_page;
                lottery_page.name = name;
                lottery_page.date = date;
                lottery_page.effect = effect->valueint;
                const cJSON* prize;
                cJSON_ArrayForEach (prize, prizes) {
                    auto label = cJSON_GetStringValue(cJSON_GetObjectItem(prize, "label"));
                    auto numbers = cJSON_GetObjectItem(prize, "numbers");
                    if (!label || strlen(label) > 24 || !cJSON_IsArray(numbers) ||
                        cJSON_GetArraySize(numbers) < 1 || cJSON_GetArraySize(numbers) > 12) {
                        valid = false;
                        break;
                    }
                    kynangso::LotteryPrizeRow row;
                    row.label = label;
                    const cJSON* number;
                    cJSON_ArrayForEach (number, numbers) {
                        const char* value = cJSON_GetStringValue(number);
                        if (!value || strlen(value) < 1 || strlen(value) > 6 ||
                            !std::all_of(value, value + strlen(value), [](unsigned char digit) {
                                return digit >= '0' && digit <= '9';
                            })) {
                            valid = false;
                            break;
                        }
                        row.numbers.emplace_back(value);
                    }
                    if (!valid)
                        break;
                    lottery_page.prizes.push_back(std::move(row));
                }
                if (valid)
                    draw.pages.push_back(std::move(lottery_page));
            }
            if (!valid || !controller_ || !controller_->ShowLotteryDraw(std::move(draw))) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("Invalid lottery table");
            }
            cJSON_AddStringToObject(response, "status", "queued");
            accepted = true;
        } else if (command == "display.lottery_draw") {
            const cJSON* mode_json = cJSON_GetObjectItemCaseSensitive(root, "mode");
            const cJSON* game_json = cJSON_GetObjectItemCaseSensitive(root, "game");
            const cJSON* outcome_json = cJSON_GetObjectItemCaseSensitive(root, "outcome");
            const cJSON* title_json = cJSON_GetObjectItemCaseSensitive(root, "title");
            const cJSON* subtitle_json = cJSON_GetObjectItemCaseSensitive(root, "subtitle");
            const cJSON* status_json = cJSON_GetObjectItemCaseSensitive(root, "status_text");
            const cJSON* numbers_json = cJSON_GetObjectItemCaseSensitive(root, "numbers");
            const cJSON* special_json = cJSON_GetObjectItemCaseSensitive(root, "special_number");
            kynangso::LotteryDraw draw{};
            bool valid =
                cJSON_IsString(mode_json) && mode_json->valuestring && cJSON_IsString(game_json) &&
                game_json->valuestring && cJSON_IsString(outcome_json) &&
                outcome_json->valuestring && cJSON_IsString(title_json) &&
                title_json->valuestring && std::strlen(title_json->valuestring) > 0 &&
                std::strlen(title_json->valuestring) <= 48 && cJSON_IsString(subtitle_json) &&
                subtitle_json->valuestring && std::strlen(subtitle_json->valuestring) <= 40 &&
                cJSON_IsString(status_json) && status_json->valuestring &&
                std::strlen(status_json->valuestring) <= 48 && cJSON_IsArray(numbers_json) &&
                cJSON_GetArraySize(numbers_json) >= 1 && cJSON_GetArraySize(numbers_json) <= 6;
            if (valid) {
                if (std::strcmp(mode_json->valuestring, "result") == 0) {
                    draw.mode = kynangso::LotteryDrawMode::Result;
                } else if (std::strcmp(mode_json->valuestring, "lucky") == 0) {
                    draw.mode = kynangso::LotteryDrawMode::Lucky;
                } else {
                    valid = false;
                }
                if (std::strcmp(game_json->valuestring, "province") == 0) {
                    draw.game = kynangso::LotteryDrawGame::Province;
                } else if (std::strcmp(game_json->valuestring, "mega645") == 0) {
                    draw.game = kynangso::LotteryDrawGame::Mega645;
                } else if (std::strcmp(game_json->valuestring, "power655") == 0) {
                    draw.game = kynangso::LotteryDrawGame::Power655;
                } else {
                    valid = false;
                }
                if (std::strcmp(outcome_json->valuestring, "results") == 0) {
                    draw.outcome = kynangso::LotteryDrawOutcome::Results;
                } else if (std::strcmp(outcome_json->valuestring, "win") == 0) {
                    draw.outcome = kynangso::LotteryDrawOutcome::Win;
                } else if (std::strcmp(outcome_json->valuestring, "no_win") == 0) {
                    draw.outcome = kynangso::LotteryDrawOutcome::NoWin;
                } else {
                    valid = false;
                }
                draw.title = title_json->valuestring;
                draw.subtitle = subtitle_json->valuestring;
                draw.status_text = status_json->valuestring;
                const int expected_count = draw.game == kynangso::LotteryDrawGame::Province ? 1 : 6;
                const int max_number = draw.game == kynangso::LotteryDrawGame::Mega645    ? 45
                                       : draw.game == kynangso::LotteryDrawGame::Power655 ? 55
                                                                                          : 99;
                if (cJSON_GetArraySize(numbers_json) != expected_count ||
                    (draw.mode == kynangso::LotteryDrawMode::Result &&
                     draw.game == kynangso::LotteryDrawGame::Province))
                    valid = false;
                draw.number_count = static_cast<size_t>(cJSON_GetArraySize(numbers_json));
                for (size_t index = 0; valid && index < draw.number_count; ++index) {
                    const cJSON* number_json =
                        cJSON_GetArrayItem(numbers_json, static_cast<int>(index));
                    if (!cJSON_IsNumber(number_json) || number_json->valuedouble < 0 ||
                        number_json->valuedouble > max_number ||
                        number_json->valuedouble != number_json->valueint ||
                        (draw.game != kynangso::LotteryDrawGame::Province &&
                         number_json->valueint == 0)) {
                        valid = false;
                        break;
                    }
                    draw.numbers[index] = static_cast<uint8_t>(number_json->valueint);
                }
                if (special_json != nullptr) {
                    if (!cJSON_IsNumber(special_json) ||
                        draw.game != kynangso::LotteryDrawGame::Power655 ||
                        special_json->valuedouble < 1 || special_json->valuedouble > 55 ||
                        special_json->valuedouble != special_json->valueint) {
                        valid = false;
                    } else {
                        draw.has_special_number = true;
                        draw.special_number = static_cast<uint8_t>(special_json->valueint);
                    }
                }
                if (draw.mode == kynangso::LotteryDrawMode::Lucky &&
                    draw.outcome != kynangso::LotteryDrawOutcome::Results)
                    valid = false;
            }
            if (!valid || !controller_ || !controller_->ShowLotteryDraw(std::move(draw))) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("display.lottery_draw requires valid bounded lottery numbers");
            }
            cJSON_AddStringToObject(response, "status", "queued");
            cJSON_AddBoolToObject(response, "oled_available", controller_->IsOledAvailable());
            accepted = true;
        } else if (command == "wheel.start") {
            const cJSON* names_json = cJSON_GetObjectItemCaseSensitive(root, "names");
            const cJSON* winner_json = cJSON_GetObjectItemCaseSensitive(root, "winner");
            const char* winner = cJSON_IsString(winner_json) ? winner_json->valuestring : nullptr;
            std::vector<std::string> names;
            if (cJSON_IsArray(names_json) && cJSON_GetArraySize(names_json) >= 2 &&
                cJSON_GetArraySize(names_json) <= 16 && winner != nullptr) {
                const cJSON* item = nullptr;
                cJSON_ArrayForEach (item, names_json) {
                    if (!cJSON_IsString(item) || !item->valuestring ||
                        std::strlen(item->valuestring) > 48) {
                        names.clear();
                        break;
                    }
                    names.emplace_back(item->valuestring);
                }
            }
            if (!controller_ || names.size() < 2 || winner == nullptr ||
                !controller_->StartNameWheel(std::move(names), winner)) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("wheel.start requires 2-16 names and an available TFT");
            }
            cJSON_AddStringToObject(response, "status", "spinning");
            cJSON_AddStringToObject(response, "winner", winner_json->valuestring);
            accepted = true;
        } else if (command == "sd.status") {
            const auto status = sd_storage_.GetStatus();
            cJSON_AddStringToObject(response, "state", status.state.c_str());
            cJSON_AddStringToObject(response, "message", status.message.c_str());
            cJSON_AddNumberToObject(response, "free_bytes", static_cast<double>(status.free_bytes));
            cJSON_AddBoolToObject(response, "space_valid", status.space_valid);
            cJSON_AddStringToObject(response, "music_root", kynangso::SdStorage::kMusicRoot);
            cJSON_AddStringToObject(response, "music_index_state",
                                    status.music_index_state.c_str());
            cJSON_AddStringToObject(response, "music_index_message",
                                    status.music_index_message.c_str());
            cJSON_AddNumberToObject(response, "music_tracks", status.music_tracks);
            cJSON_AddBoolToObject(response, "music_truncated", status.music_truncated);
            cJSON_AddNumberToObject(response, "music_generation", status.music_generation);
            accepted = true;
        } else if (command == "sd.search") {
            auto get_text = [&](const char* key, size_t max, std::string& value) {
                const cJSON* item = cJSON_GetObjectItemCaseSensitive(root, key);
                if (!item)
                    return true;
                if (!cJSON_IsString(item) || !item->valuestring ||
                    std::strlen(item->valuestring) > max)
                    return false;
                value = item->valuestring;
                return true;
            };
            std::string query, artist, album, genre;
            const cJSON* limit_json = cJSON_GetObjectItemCaseSensitive(root, "limit");
            int limit = cJSON_IsNumber(limit_json) ? limit_json->valueint : 5;
            if (!get_text("query", 96, query) || !get_text("artist", 96, artist) ||
                !get_text("album", 96, album) || !get_text("genre", 96, genre) || limit < 1 ||
                limit > 10) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("invalid SD search filters or limit");
            }
            std::vector<kynangso::SdStorage::MusicTrack> tracks;
            bool truncated = false;
            auto search = sd_storage_.SearchMusic(query, artist, album, genre,
                                                  static_cast<size_t>(limit), tracks, truncated);
            if (!search) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject(search.message.c_str());
            }
            cJSON_AddBoolToObject(response, "truncated", truncated);
            cJSON* results = cJSON_AddArrayToObject(response, "results");
            if (!results) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("out of memory creating SD search results");
            }
            for (const auto& track : tracks) {
                cJSON* item = cJSON_CreateObject();
                if (!item)
                    continue;
                cJSON_AddStringToObject(item, "path", track.path.c_str());
                cJSON_AddStringToObject(item, "title", track.title.c_str());
                cJSON_AddStringToObject(item, "artist", track.artist.c_str());
                cJSON_AddStringToObject(item, "album", track.album.c_str());
                cJSON_AddStringToObject(item, "genre", track.genre.c_str());
                cJSON_AddNumberToObject(item, "duration_ms", track.duration_ms);
                cJSON_AddNumberToObject(item, "size", static_cast<double>(track.size));
                cJSON_AddItemToArray(results, item);
            }
            accepted = true;
        } else if (command == "sd.photo.search") {
            auto get_text = [&](const char* key, size_t max, std::string& value) {
                const cJSON* item = cJSON_GetObjectItemCaseSensitive(root, key);
                if (!item)
                    return true;
                if (!cJSON_IsString(item) || !item->valuestring ||
                    std::strlen(item->valuestring) > max)
                    return false;
                value = item->valuestring;
                return true;
            };
            std::string query, album;
            const cJSON* limit_json = cJSON_GetObjectItemCaseSensitive(root, "limit");
            int limit = cJSON_IsNumber(limit_json) ? limit_json->valueint : 5;
            if (!get_text("query", 96, query) || !get_text("album", 96, album) || limit < 1 ||
                limit > 10) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("invalid photo search filters or limit");
            }
            std::vector<kynangso::SdStorage::Photo> photos;
            bool truncated = false;
            auto search = sd_storage_.SearchPhotos(query, album, static_cast<size_t>(limit), photos,
                                                   truncated);
            if (!search) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject(search.message.c_str());
            }
            cJSON_AddBoolToObject(response, "truncated", truncated);
            cJSON_AddNumberToObject(response, "count", photos.size());
            cJSON* results = cJSON_AddArrayToObject(response, "results");
            if (!results) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("out of memory creating photo search results");
            }
            for (const auto& photo : photos) {
                cJSON* item = cJSON_CreateObject();
                if (!item)
                    continue;
                cJSON_AddStringToObject(item, "path", photo.path.c_str());
                cJSON_AddStringToObject(item, "name", photo.name.c_str());
                cJSON_AddStringToObject(item, "album", photo.album.c_str());
                cJSON_AddNumberToObject(item, "size", static_cast<double>(photo.size));
                cJSON_AddItemToArray(results, item);
            }
            accepted = true;
        } else if (command == "sd.photo.show") {
            const cJSON* path_json = cJSON_GetObjectItemCaseSensitive(root, "path");
            const cJSON* duration_json = cJSON_GetObjectItemCaseSensitive(root, "duration_seconds");
            const int duration_seconds =
                cJSON_IsNumber(duration_json) ? duration_json->valueint : 30;
            if (!cJSON_IsString(path_json) || !path_json->valuestring ||
                std::strlen(path_json->valuestring) > 192 || duration_seconds < 5 ||
                duration_seconds > 120) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("sd.photo.show requires a photo path and duration 5..120 seconds");
            }
            std::string error_message;
            if (!web_server_ || !web_server_->ShowSdPhoto(path_json->valuestring,
                                                          duration_seconds * 1000, error_message)) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject(error_message.empty() ? "HTTP/photo service unavailable"
                                                    : error_message.c_str());
            }
            cJSON_AddStringToObject(response, "status", "queued");
            cJSON_AddNumberToObject(response, "duration_seconds", duration_seconds);
            accepted = true;
        } else if (command == "sd.album.random") {
            const cJSON* album_json = cJSON_GetObjectItemCaseSensitive(root, "album");
            const cJSON* interval_json = cJSON_GetObjectItemCaseSensitive(root, "interval_seconds");
            const cJSON* count_json = cJSON_GetObjectItemCaseSensitive(root, "max_photos");
            const std::string album = cJSON_IsString(album_json) && album_json->valuestring
                                          ? album_json->valuestring
                                          : "";
            const int interval_seconds =
                cJSON_IsNumber(interval_json) ? interval_json->valueint : 15;
            const int max_photos = cJSON_IsNumber(count_json) ? count_json->valueint : 10;
            if (album.size() > 96 || interval_seconds < 5 || interval_seconds > 60 ||
                max_photos < 1 || max_photos > 50) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("album slideshow limits: interval 5..60, max_photos 1..50");
            }
            std::string error_message;
            if (!web_server_ ||
                !web_server_->StartSdSlideshow(album, interval_seconds * 1000,
                                               static_cast<size_t>(max_photos), error_message)) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject(error_message.empty() ? "HTTP/photo service unavailable"
                                                    : error_message.c_str());
            }
            cJSON_AddStringToObject(response, "status", "started");
            cJSON_AddNumberToObject(response, "interval_seconds", interval_seconds);
            cJSON_AddNumberToObject(response, "max_photos", max_photos);
            accepted = true;
        } else if (command == "sd.album.stop") {
            if (!web_server_) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("photo service unavailable");
            }
            web_server_->StopSdSlideshow();
            cJSON_AddStringToObject(response, "status", "stopped");
            accepted = true;
        } else if (command == "sd.album.play") {
            const cJSON* album_json = cJSON_GetObjectItemCaseSensitive(root, "album");
            if (!cJSON_IsString(album_json) || !album_json->valuestring ||
                std::strlen(album_json->valuestring) == 0 ||
                std::strlen(album_json->valuestring) > 96) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("sd.album.play requires an album name");
            }
            std::vector<kynangso::SdStorage::MusicTrack> album_tracks;
            auto search = sd_storage_.GetAlbumMusicTracks(album_json->valuestring, album_tracks);
            if (!search) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject(search.message.c_str());
            }
            auto playlist = std::make_shared<SdMusicPlaylistSession>(
                sd_storage_, Application::GetInstance(), std::move(album_tracks));
            SetSdPlaylist(playlist);
            auto play = playlist->Start();
            if (!play) {
                ClearSdPlaylist(playlist);
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject(play.message.c_str());
            }
            cJSON_AddStringToObject(response, "status", "queued");
            cJSON_AddStringToObject(response, "album", album_json->valuestring);
            cJSON_AddNumberToObject(response, "tracks", playlist->TrackCount());
            accepted = true;
        } else if (command == "sd.artist.play") {
            const cJSON* artist_json = cJSON_GetObjectItemCaseSensitive(root, "artist");
            if (!cJSON_IsString(artist_json) || !artist_json->valuestring ||
                std::strlen(artist_json->valuestring) == 0 ||
                std::strlen(artist_json->valuestring) > 96) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("sd.artist.play requires an artist name");
            }
            std::vector<kynangso::SdStorage::MusicTrack> artist_tracks;
            auto search = sd_storage_.GetArtistMusicTracks(artist_json->valuestring, artist_tracks);
            if (!search) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject(search.message.c_str());
            }
            auto playlist = std::make_shared<SdMusicPlaylistSession>(
                sd_storage_, Application::GetInstance(), std::move(artist_tracks));
            SetSdPlaylist(playlist);
            auto play = playlist->Start();
            if (!play) {
                ClearSdPlaylist(playlist);
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject(play.message.c_str());
            }
            cJSON_AddStringToObject(response, "status", "queued");
            cJSON_AddStringToObject(response, "artist", artist_json->valuestring);
            cJSON_AddNumberToObject(response, "tracks", playlist->TrackCount());
            accepted = true;
        } else if (command == "sd.play") {
            const cJSON* path_json = cJSON_GetObjectItemCaseSensitive(root, "path");
            if (!cJSON_IsString(path_json) || !path_json->valuestring ||
                std::strlen(path_json->valuestring) > 192) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("sd.play requires a valid path from sd.search");
            }
            const std::string path(path_json->valuestring);
            NotifyPlayer::InputFactory input;
            auto play = sd_storage_.CreateAudioInput(path, input);
            if (!play) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject(play.message.c_str());
            }
            MediaPlaybackMetadata metadata;
            const cJSON* title = cJSON_GetObjectItemCaseSensitive(root, "title");
            const cJSON* artist = cJSON_GetObjectItemCaseSensitive(root, "artist");
            if ((title && (!cJSON_IsString(title) || !title->valuestring ||
                           std::strlen(title->valuestring) > 192)) ||
                (artist && (!cJSON_IsString(artist) || !artist->valuestring ||
                            std::strlen(artist->valuestring) > 128))) {
                cJSON_Delete(response);
                cJSON_Delete(root);
                return reject("sd.play metadata is invalid or too long");
            }
            sd_storage_.GetMusicMetadata(path, metadata);
            ClearSdPlaylist();
            if (cJSON_IsString(title) && title->valuestring && title->valuestring[0])
                metadata.title = title->valuestring;
            if (cJSON_IsString(artist) && artist->valuestring && artist->valuestring[0])
                metadata.artist = artist->valuestring;
            Application::GetInstance().RequestLocalMedia(std::move(metadata), std::move(input));
            cJSON_AddStringToObject(response, "status", "queued");
            cJSON_AddStringToObject(response, "path", path.c_str());
            accepted = true;
        } else if (command == "sd.stop") {
            ClearSdPlaylist();
            Application::GetInstance().RequestStopMedia();
            cJSON_AddStringToObject(response, "status", "queued");
            accepted = true;
        }

        if (accepted && result_json) {
            char* encoded = cJSON_PrintUnformatted(response);
            if (encoded) {
                *result_json = encoded;
                cJSON_free(encoded);
            }
        } else if (!accepted && error) {
            *error = "unsupported SD command";
        }
        ESP_LOGI(TAG, "Device bridge %s: %s", command.c_str(), accepted ? "accepted" : "rejected");
        cJSON_Delete(response);
        cJSON_Delete(root);
        return accepted;
    }

    KyNangSoRobot()
        : boot_button_(BOOT_BUTTON_GPIO),
          volume_up_button_(VOLUME_UP_BUTTON_GPIO),
          volume_down_button_(VOLUME_DOWN_BUTTON_GPIO) {
        ESP_LOGI(TAG, "Ham tao KyNangSoRobot bat dau");
        kynangso::StartBridgeProvisioning();
        esp_timer_create_args_t ip_display_timer_args = {
            .callback =
                [](void* arg) {
                    auto* board = static_cast<KyNangSoRobot*>(arg);
                    Application::GetInstance().Schedule([board]() { board->ShowIpAddress(); });
                },
            .arg = this,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "show_ip_address",
            .skip_unhandled_events = true,
        };
        ESP_ERROR_CHECK(esp_timer_create(&ip_display_timer_args, &ip_display_timer_));
        InitializeSpi();
        InitializeSt7789Display();
        live_tv_ = std::make_unique<kynangso::RobotLiveTv>(Application::GetInstance(), *display_);
        display_->SetLiveTvInterruptedCallback([this](bool stop_audio) {
            if (live_tv_) {
                if (stop_audio)
                    live_tv_->Stop();
                else
                    live_tv_->StopVideoOnly();
            }
        });
        // SpiLcdDisplay creates the LVGL display before Application::Initialize
        // creates any widgets. Apply the saved rotation at this point so the
        // first frame is rendered in one coordinate system; changing it after
        // SetupUI() leaves partial-refresh regions from the old orientation.
        SetTftRotation(settings_.LoadTftRotation());
        secondary_display_.Initialize();
        traffic_camera_ = std::make_unique<kynangso::RobotTrafficCamera>(
            Application::GetInstance(), *display_, secondary_display_);
        display_->SetTrafficCameraInterruptedCallback([this]() {
            if (traffic_camera_)
                traffic_camera_->StopFromDisplay();
        });
        InitializeButtons();
        ESP_LOGI(TAG, "Dang khoi tao hai dong co DC");
        drive_ = new RobotDrive(STEPPER_INT1_GPIO, STEPPER_INT2_GPIO, STEPPER_INT3_GPIO,
                                STEPPER_INT4_GPIO);
        tv_controller_ = std::make_unique<kynangso::RobotTvController>(*live_tv_);
        controller_ = std::make_unique<kynangso::RobotController>(
            settings_, *drive_, secondary_display_, *display_,
            [this](int rotation) { SetTftRotation(rotation); }, sd_storage_);
        RegisterRobotMcpTools(*controller_);
        // Set default volume (0-100)
        GetAudioCodec()->SetOutputVolume(60);
        if (DISPLAY_BACKLIGHT_PIN != GPIO_NUM_NC) {
            GetBacklight()->RestoreBrightness();
        }

        // Create web server (start it when WiFi connects)
        ESP_LOGI(TAG, "Dang tao web server");
        web_server_ = new WebServer(
            *controller_, *tv_controller_,
            [this](WebServer::TouchGesture gesture) {
                switch (gesture) {
                    case WebServer::TouchGesture::Tap:
                        HandleTouchTap();
                        break;
                    case WebServer::TouchGesture::DoubleTap:
                        HandleTouchDoubleTap();
                        break;
                    case WebServer::TouchGesture::Hold:
                        HandleTouchHold();
                        break;
                }
            },
            [this](bool active) { SetJoystickWifiActive(active); });
        tv_controller_->SetBeforePlay([this]() {
            web_server_->StopSdSlideshow();
            ClearSdPlaylist();
            if (traffic_camera_) {
                traffic_camera_->Stop(true);
                display_->ClearTrafficCameraSelection();
                display_->SetTrafficCameraActive(false, {});
            }
        });
#if CONFIG_KYNANGSO_MANAGED_OTA
        kynangso::StartRobotOta(
            [this]() {
                drive_->SetInhibited(true);
                controller_->Stop();
                web_server_->StopSdSlideshow();
            },
            [this](const char* status, int progress) {
                if (progress < 0)
                    drive_->SetInhibited(false);
                display_->ShowOtaProgress(status, progress);
            });
#endif

        ESP_LOGI(TAG, "Ham tao KyNangSoRobot hoan tat");
    }

    ~KyNangSoRobot() override {
        if (display_ != nullptr) {
            display_->SetLiveTvInterruptedCallback({});
            display_->SetTrafficCameraInterruptedCallback({});
        }

        if (ip_display_timer_ != nullptr) {
            esp_timer_stop(ip_display_timer_);
            esp_timer_delete(ip_display_timer_);
            ip_display_timer_ = nullptr;
        }
        // Adapters/controllers must release their references before hardware is destroyed.
        delete web_server_;
        web_server_ = nullptr;
        traffic_camera_.reset();
        tv_controller_.reset();
        live_tv_.reset();
        controller_.reset();
        delete drive_;
        drive_ = nullptr;
        delete display_;
        display_ = nullptr;
    }

    virtual Led* GetLed() override {
        static SingleLed led(BUILTIN_LED_GPIO);
        return &led;
    }

    bool AllowAutomaticFirmwareUpgrade() const override { return false; }

    virtual AudioCodec* GetAudioCodec() override {
        static NoAudioCodecSimplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
                                               AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK,
                                               AUDIO_I2S_SPK_GPIO_DOUT, I2S_STD_SLOT_LEFT,
                                               AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS,
                                               AUDIO_I2S_MIC_GPIO_DIN, AUDIO_I2S_MIC_SLOT_MASK);
        return &audio_codec;
    }

    virtual Display* GetDisplay() override { return display_; }

    virtual void OnApplicationReady() override {
        sd_storage_.Start(settings_.LoadOfflineDiagnostics());
        sd_storage_.RecordDiagnostic(kynangso::SdStorage::DiagnosticEvent::Boot,
                                     static_cast<int32_t>(esp_reset_reason()));
    }

    void OnAudioChannelClosed() override {
        if (controller_ && controller_->EndLearning()) {
            ESP_LOGI(TAG, "Conversation ended; cleared the learning session from TFT and OLED");
        }
    }

    void OnMediaPlaybackRequested() override {
        if (live_tv_)
            live_tv_->StopForMediaHandoff();
        if (traffic_camera_)
            traffic_camera_->Stop(true);
    }

    void OnBootEvent(const BootEvent& event) override { secondary_display_.OnBootEvent(event); }

    BootAudioConfig GetBootAudioConfig() override { return settings_.LoadBootAudio(); }

    virtual std::string_view GetBootSound(BootStage stage) override {
        switch (stage) {
            case BootStage::SystemInitializing:
                return Lang::Sounds::OGG_ROBOT_STARTING;
            case BootStage::WifiScanning:
                return Lang::Sounds::OGG_VIBRATION;
            case BootStage::WifiConnecting:
                return Lang::Sounds::OGG_POPUP;
            case BootStage::IpAcquired:
                return Lang::Sounds::OGG_SUCCESS;
            case BootStage::Ready:
                return Lang::Sounds::OGG_ROBOT_EYES_WAKE;
            case BootStage::Error:
                return Lang::Sounds::OGG_EXCLAMATION;
            case BootStage::WifiConnected:
            case BootStage::CheckingVersion:
            case BootStage::LoggingIn:
                return {};
        }
        return {};
    }

    virtual Backlight* GetBacklight() override {
        if (DISPLAY_BACKLIGHT_PIN != GPIO_NUM_NC) {
            static PwmBacklight backlight(DISPLAY_BACKLIGHT_PIN, DISPLAY_BACKLIGHT_OUTPUT_INVERT);
            return &backlight;
        }
        return nullptr;
    }
};

DECLARE_BOARD(KyNangSoRobot);
