#include "core/robot_controller.h"

#include "application.h"
#include "assets/lang_config.h"
#include "board.h"
#include "display/oled/secondary_display.h"
#include "display/tft/kynangso_robot_display.h"
#include "features/storage/sd_storage.h"
#include "settings.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_random.h>
#include <cJSON.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <iterator>
#include <utility>
#include <model_path.h>
#if CONFIG_KYNANGSO_ROBOT_D1_BLUETOOTH_SUPPORT
#include <freertos/FreeRTOS.h>
#endif

#include <wifi_manager.h>

namespace kynangso {
namespace {
constexpr char kTag[] = "RobotController";
}

std::expected<std::string, std::string> RobotController::LearningCommand(
    std::string_view action, std::string_view topic, std::string_view difficulty,
    std::string_view result, std::string_view text) {
    // Keep concurrent MCP callbacks from publishing snapshots out of order.
    std::lock_guard<std::mutex> guard(learning_command_mutex_);
    auto response = quick_learning_.Command(action, topic, difficulty, result, text);
    if (response) {
        ESP_LOGI(kTag, "Learning MCP action '%.*s' accepted", static_cast<int>(action.size()),
                 action.data());
        const auto state = quick_learning_.DisplayState();
        secondary_.SetLearning(state);
        display_.SetLearning(state);
    } else {
        ESP_LOGW(kTag, "Learning MCP action '%.*s' rejected", static_cast<int>(action.size()),
                 action.data());
    }
    return response;
}

bool RobotController::EndLearning() {
    std::lock_guard<std::mutex> guard(learning_command_mutex_);
    if (quick_learning_.DisplayState().topic.empty())
        return false;
    quick_learning_.Command("stop", {}, {}, {});
    secondary_.SetLearning({});
    display_.SetLearning({});
    return true;
}

void RobotController::UpdateLearningChatDisplay(const char* role, const char* content) {
    if (role == nullptr || content == nullptr)
        return;
    std::lock_guard<std::mutex> guard(learning_command_mutex_);
    if (quick_learning_.UpdateDisplayContent(role, content))
        secondary_.SetLearning(quick_learning_.DisplayState());
}

namespace {
struct WakeWordProfile {
    std::string model;
    std::string label;
    std::array<std::string, 5> aliases;
};

const std::vector<WakeWordProfile>& WakeWordProfiles() {
    static std::mutex mutex;
    static std::vector<WakeWordProfile> profiles;
    std::lock_guard<std::mutex> guard(mutex);
    if (!profiles.empty())
        return profiles;

    // The AFE owns the singleton model mapping while audio is active. Reuse it
    // when present and only acquire/release a temporary reference during early
    // startup. Calling esp_srmodel_deinit() here would unmap models under AFE.
    srmodel_list_t* models = get_static_srmodels();
    const bool acquired_models = models == nullptr;
    if (acquired_models)
        models = esp_srmodel_init("model");
    if (models == nullptr || models->num <= 0) {
        if (acquired_models && models != nullptr)
            esp_srmodel_deinit_with_refcount(models);
        return profiles;
    }

    profiles.reserve(models->num);
    for (int index = 0; index < models->num; ++index) {
        char* model = models->model_name[index];
        if (model == nullptr || std::strncmp(model, "wn", 2) != 0)
            continue;

        char* wake_words = esp_srmodel_get_wake_words(models, model);
        std::string label = wake_words != nullptr ? wake_words : model;
        std::free(wake_words);
        if (const auto delimiter = label.find(';'); delimiter != std::string::npos)
            label.resize(delimiter);

        WakeWordProfile profile{model, std::move(label), {}};
        if (profile.model == "wn9_hilili_tts") {
            profile.label = "Hi Lily";
            profile.aliases = {"hi lily", "hilily", "lily", "hi,莉莉", ""};
        } else if (profile.model == "wn9_jarvis_tts") {
            profile.label = "Jarvis";
            profile.aliases = {"jarvis", "", "", "", ""};
        } else if (profile.model == "wn9_heyivy_tts2") {
            profile.label = "Ivy (Hey Ivy)";
            profile.aliases = {"hey ivy", "hi ivy", "ivy", "", ""};
        }
        profiles.push_back(std::move(profile));
    }
    if (acquired_models)
        esp_srmodel_deinit_with_refcount(models);
    return profiles;
}

std::string NormalizeWakeWordName(std::string value) {
    value.erase(std::remove_if(value.begin(), value.end(),
                               [](unsigned char ch) {
                                   return std::isspace(ch) || ch == ',' || ch == '-' || ch == '_';
                               }),
                value.end());
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

const WakeWordProfile* FindWakeWordProfile(const std::string& value) {
    const auto normalized = NormalizeWakeWordName(value);
    for (const auto& profile : WakeWordProfiles()) {
        if (normalized == NormalizeWakeWordName(profile.model) ||
            normalized == NormalizeWakeWordName(profile.label)) {
            return &profile;
        }
        for (const auto& alias : profile.aliases) {
            if (!alias.empty() && normalized == NormalizeWakeWordName(alias))
                return &profile;
        }
    }
    return nullptr;
}
}  // namespace

RobotController::RobotController(RobotSettings& settings, RobotDrive& drive,
                                 SecondaryDisplay& secondary, KyNangSoRobotDisplay& display,
                                 std::function<void(int)> apply_tft_rotation, SdStorage& storage)
    : settings_(settings),
      drive_(drive),
      distance_safety_(settings, drive),
      secondary_(secondary),
      display_(display),
      storage_(storage),
      apply_tft_rotation_(std::move(apply_tft_rotation)) {
    display_.SetLearningChatCallback([this](const char* role, const char* content) {
        UpdateLearningChatDisplay(role, content);
    });
#if CONFIG_KYNANGSO_ROBOT_VL53L0X_SUPPORT
    if (settings_.LoadExtensions().vl53l0x && !distance_safety_.Start())
        ESP_LOGW(kTag, "VL53L0X monitoring task could not be started");
#endif
    auto& audio_service = Application::GetInstance().GetAudioService();
    audio_service.SetWakeWordAllowed(WakeWordEnabled());
    const auto selected_wake_word = WakeWordModel();
    if (!audio_service.SetPreferredWakeWordModel(selected_wake_word)) {
        ESP_LOGW(kTag, "Wake word '%s' will be selected after reboot", selected_wake_word.c_str());
    }
    face_themes_ = std::make_unique<FaceThemeService>(
        settings_, storage_, [alive = face_theme_alive_, view = &display_](const FaceTheme& theme) {
            Application::GetInstance().Schedule([alive, view, theme]() {
                if (alive->load())
                    view->SetFaceTheme(theme);
            });
        });
    face_themes_->Start();
    storage_.SetMountedCallback([alive = wait_screen_alive_, controller = this]() {
        if (!alive->load())
            return;
        const auto id = controller->settings_.LoadWaitScreenPackId();
        if (id.empty())
            return;
        Application::GetInstance().Schedule([alive, controller, id]() {
            if (!alive->load())
                return;
            {
                std::lock_guard<std::mutex> lock(controller->wait_screen_mutex_);
                if (controller->wait_screen_pack_ && controller->wait_screen_pack_->id == id)
                    return;
            }
            const auto error = controller->SelectWaitScreenPack(id);
            if (!error.empty())
                ESP_LOGW(kTag, "Saved wait-screen pack '%s' is unavailable: %s", id.c_str(),
                         error.c_str());
        });
    });
    drive_.SetExplorationObserver([alive = exploration_ui_alive_,
                                   generation = exploration_ui_generation_,
                                   view = &display_](ExplorationCue cue, int range_mm) {
        const uint32_t request_generation = generation->load();
        Application::GetInstance().Schedule(
            [alive, generation, view, request_generation, cue, range_mm]() {
                if (alive->load() && generation->load() == request_generation)
                    view->SetExplorationCue(cue, range_mm);
            });
    });
    drive_.SetSafetyObserver(
        [alive = safety_ui_alive_, oled = &secondary_, lights = &edison_](
            bool active, RobotDrive::SafetyBlockReason reason, int range_mm, bool table_edge) {
            Application::GetInstance().Schedule([alive, oled, lights, active, reason, range_mm,
                                                 table_edge]() {
                if (!alive->load())
                    return;
                if (!active) {
                    oled->ClearSafetyAlert();
                    return;
                }

                const char* message = "CÓ VẬT CẢN PHÍA TRƯỚC";
                const char* detail_prefix = "Đã chặn di chuyển";
                if (reason == RobotDrive::SafetyBlockReason::SensorUnavailable) {
                    message = "LỖI CẢM BIẾN";
                    detail_prefix = "Kiểm tra VL53L0X";
                } else if (table_edge) {
                    message = "MÉP BÀN PHÍA TRƯỚC";
                    detail_prefix = "Lùi thẳng để an toàn";
                }
                char detail[48] = {};
                if (reason == RobotDrive::SafetyBlockReason::Hazard && range_mm > 0) {
                    std::snprintf(detail, sizeof(detail), "%s · %d mm", detail_prefix, range_mm);
                } else {
                    std::snprintf(detail, sizeof(detail), "%s", detail_prefix);
                }
                oled->ShowSafetyAlert(message, detail);
                lights->PlaySafetyWarning();
            });
        });
    time_service_ = std::make_shared<RobotTimeService>(
        [this](const TimeView& view, TimeRingtone ringtone) {
            using FocusPhase = RobotEdison::FocusPhase;
            switch (view.focus_light) {
                case TimeView::FocusLight::None:
                    edison_.SetFocusPhase(FocusPhase::None);
                    break;
                case TimeView::FocusLight::Focus:
                    edison_.SetFocusPhase(FocusPhase::Focus);
                    break;
                case TimeView::FocusLight::Break:
                    edison_.SetFocusPhase(FocusPhase::Break);
                    break;
                case TimeView::FocusLight::Complete:
                    edison_.SetFocusPhase(FocusPhase::Complete);
                    break;
            }
            display_.SetTimeView(view);
            if (ringtone == TimeRingtone::None)
                return;

            static constexpr const char* kPaths[] = {
                nullptr,
                "/robot/sounds/ringtones/alarm.mp3",
                "/robot/sounds/ringtones/reminder.mp3",
                "/robot/sounds/ringtones/countdown.mp3",
                "/robot/sounds/ringtones/pomodoro_focus.mp3",
                "/robot/sounds/ringtones/pomodoro_break.mp3",
                "/robot/sounds/ringtones/pomodoro_complete.mp3",
            };
            static constexpr const char* kLegacyPaths[] = {
                nullptr,
                "/robot/ringtones/alarm.mp3",
                "/robot/ringtones/reminder.mp3",
                "/robot/ringtones/countdown.mp3",
                "/robot/ringtones/pomodoro_focus.mp3",
                "/robot/ringtones/pomodoro_break.mp3",
                "/robot/ringtones/pomodoro_complete.mp3",
            };
            const auto index = static_cast<size_t>(ringtone);
            if (index >= sizeof(kPaths) / sizeof(kPaths[0]) || kPaths[index] == nullptr)
                return;

            NotifyPlayer::InputFactory input;
            std::string ringtone_path = kPaths[index];
            auto result = storage_.CreateAudioInput(ringtone_path, input);
            if (!result && kLegacyPaths[index] != nullptr) {
                ringtone_path = kLegacyPaths[index];
                result = storage_.CreateAudioInput(ringtone_path, input);
            }
            if (!result) {
                // The SD card is optional. Keep clock alerts audible with the
                // built-in sound when a custom ringtone cannot be opened.
                Application::GetInstance().PlaySound(Lang::Sounds::OGG_POPUP);
                return;
            }
            MediaPlaybackMetadata metadata;
            metadata.title = ringtone_path.substr(ringtone_path.find_last_of('/') + 1);
            metadata.source_path = ringtone_path;
            Application::GetInstance().RequestLocalMedia(std::move(metadata), std::move(input));
        },
        [this](const std::string& kind, const std::string& media_id, const std::string& draw_date,
               std::string* error) {
            const bool lottery = kind == "lottery";
            cJSON* request = cJSON_CreateObject();
            if (!request) {
                if (error)
                    *error = "Không đủ bộ nhớ để gửi lịch.";
                return lottery ? RobotTimeService::MediaActionResult::Retry
                               : RobotTimeService::MediaActionResult::Failed;
            }
            const bool radio = kind == "radio";
            if (lottery) {
                cJSON_AddStringToObject(request, "op", "lottery.schedule.query");
                cJSON_AddStringToObject(request, "selection", media_id.c_str());
                cJSON_AddStringToObject(request, "draw_date", draw_date.c_str());
            } else {
                cJSON_AddStringToObject(request, "op", radio ? "radio.schedule.play" : "tv.play");
                cJSON_AddStringToObject(request, radio ? "station_id" : "id", media_id.c_str());
            }
            char* encoded = cJSON_PrintUnformatted(request);
            cJSON_Delete(request);
            if (!encoded) {
                if (error)
                    *error = "Không tạo được yêu cầu lịch.";
                return lottery ? RobotTimeService::MediaActionResult::Retry
                               : RobotTimeService::MediaActionResult::Failed;
            }
            std::string payload(encoded), response;
            cJSON_free(encoded);
            if (!Application::GetInstance().RequestService(payload, &response, error))
                return lottery ? RobotTimeService::MediaActionResult::Retry
                               : RobotTimeService::MediaActionResult::Failed;
            cJSON* result = cJSON_Parse(response.c_str());
            if (lottery) {
                std::string().swap(response);
                const char* status =
                    result
                        ? cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(result, "status"))
                        : nullptr;
                if (status && std::strcmp(status, "pending") == 0) {
                    cJSON_Delete(result);
                    if (error)
                        *error = "Nguồn chưa có kết quả xổ số đầy đủ.";
                    return RobotTimeService::MediaActionResult::Retry;
                }
                kynangso::LotteryDraw draw{};
                draw.mode = kynangso::LotteryDrawMode::Result;
                draw.outcome = kynangso::LotteryDrawOutcome::Results;
                const char* date = result ? cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(
                                                result, "draw_date"))
                                          : nullptr;
                const auto parse_number = [](const cJSON* item, uint8_t* number) {
                    const char* value = cJSON_GetStringValue(item);
                    if (!value || !*value || std::strlen(value) > 2)
                        return false;
                    int parsed = 0;
                    for (const char* digit = value; *digit; ++digit) {
                        if (*digit < '0' || *digit > '9')
                            return false;
                        parsed = parsed * 10 + (*digit - '0');
                    }
                    if (parsed < 1 || parsed > 99)
                        return false;
                    *number = static_cast<uint8_t>(parsed);
                    return true;
                };
                bool valid = status && std::strcmp(status, "complete") == 0 && date &&
                             std::strlen(date) <= 16 && draw_date == date;
                if (media_id == "mega645" || media_id == "power655") {
                    draw.game = media_id == "mega645" ? kynangso::LotteryDrawGame::Mega645
                                                      : kynangso::LotteryDrawGame::Power655;
                    const auto* item =
                        result ? cJSON_GetObjectItemCaseSensitive(result, "draw") : nullptr;
                    const auto* numbers = cJSON_GetObjectItemCaseSensitive(item, "numbers");
                    valid = valid && cJSON_IsArray(numbers) && cJSON_GetArraySize(numbers) == 6;
                    if (valid) {
                        for (int index = 0; index < 6; ++index) {
                            if (!parse_number(cJSON_GetArrayItem(numbers, index),
                                              &draw.numbers[index])) {
                                valid = false;
                                break;
                            }
                        }
                    }
                    draw.number_count = valid ? 6 : 0;
                    const auto* special = cJSON_GetObjectItemCaseSensitive(item, "special_number");
                    const char* special_text = cJSON_GetStringValue(special);
                    if (media_id == "power655" && special_text && *special_text) {
                        valid = valid && parse_number(special, &draw.special_number);
                        draw.has_special_number = valid;
                    }
                    draw.title =
                        media_id == "mega645" ? "Vietlott · Mega 6/45" : "Vietlott · Power 6/55";
                    draw.subtitle = std::string("Kỳ ") + (date ? date : "");
                } else {
                    draw.game = kynangso::LotteryDrawGame::Province;
                    const char* region =
                        result ? cJSON_GetStringValue(
                                     cJSON_GetObjectItemCaseSensitive(result, "region"))
                               : nullptr;
                    const auto* draws =
                        result ? cJSON_GetObjectItemCaseSensitive(result, "draws") : nullptr;
                    valid = valid && region && cJSON_IsArray(draws) &&
                            cJSON_GetArraySize(draws) >= 1 && cJSON_GetArraySize(draws) <= 24;
                    if (valid) {
                        const char* region_name = std::strcmp(region, "MB") == 0   ? "Miền Bắc"
                                                  : std::strcmp(region, "MT") == 0 ? "Miền Trung"
                                                  : std::strcmp(region, "MN") == 0 ? "Miền Nam"
                                                                                   : nullptr;
                        valid = region_name != nullptr;
                        if (valid) {
                            draw.title = std::string("Xổ số ") + region_name;
                            draw.subtitle = std::string("Kỳ ") + date;
                        }
                    }
                    const cJSON* station;
                    cJSON_ArrayForEach (station, draws) {
                        const char* name = cJSON_GetStringValue(
                            cJSON_GetObjectItemCaseSensitive(station, "station"));
                        const char* station_date = cJSON_GetStringValue(
                            cJSON_GetObjectItemCaseSensitive(station, "draw_date"));
                        const auto* prizes = cJSON_GetObjectItemCaseSensitive(station, "prizes");
                        if (!valid || !name || std::strlen(name) > 64 || !station_date ||
                            std::strlen(station_date) > 16 || draw_date != station_date ||
                            !cJSON_IsObject(prizes)) {
                            valid = false;
                            break;
                        }
                        kynangso::LotteryPage page;
                        page.name = name;
                        page.date = station_date;
                        const cJSON* prize;
                        cJSON_ArrayForEach (prize, prizes) {
                            if (page.prizes.size() >= 12 || !prize->string ||
                                std::strlen(prize->string) > 24 || !cJSON_IsArray(prize) ||
                                cJSON_GetArraySize(prize) < 1 || cJSON_GetArraySize(prize) > 7) {
                                valid = false;
                                break;
                            }
                            kynangso::LotteryPrizeRow row;
                            row.label = prize->string;
                            const cJSON* value;
                            cJSON_ArrayForEach (value, prize) {
                                const char* text = cJSON_GetStringValue(value);
                                if (!text || !*text || std::strlen(text) > 6 ||
                                    !std::all_of(text, text + std::strlen(text),
                                                 [](unsigned char digit) {
                                                     return digit >= '0' && digit <= '9';
                                                 })) {
                                    valid = false;
                                    break;
                                }
                                row.numbers.emplace_back(text);
                            }
                            if (!valid)
                                break;
                            page.prizes.push_back(std::move(row));
                        }
                        if (!valid || page.prizes.empty()) {
                            valid = false;
                            break;
                        }
                        draw.pages.push_back(std::move(page));
                    }
                    valid = valid && !draw.pages.empty();
                }
                cJSON_Delete(result);
                if (valid) {
                    draw.status_text = "Kết quả đã công bố";
                    valid = ShowLotteryDraw(std::move(draw));
                }
                if (!valid && error)
                    *error = "Dữ liệu kết quả xổ số không hợp lệ.";
                return valid ? RobotTimeService::MediaActionResult::Complete
                             : RobotTimeService::MediaActionResult::Failed;
            }
            const auto* ok = result ? cJSON_GetObjectItemCaseSensitive(result, "ok") : nullptr;
            const auto* detail =
                result ? cJSON_GetObjectItemCaseSensitive(result, "error") : nullptr;
            const bool has_error =
                cJSON_IsString(detail) && detail->valuestring && detail->valuestring[0];
            const bool accepted = result && !cJSON_IsFalse(ok) && !has_error;
            if (!accepted && error && cJSON_IsString(detail) && detail->valuestring)
                *error = detail->valuestring;
            cJSON_Delete(result);
            return accepted ? RobotTimeService::MediaActionResult::Complete
                            : RobotTimeService::MediaActionResult::Failed;
        });
    time_service_->Start();
    std::weak_ptr<RobotTimeService> schedule_service = time_service_;
    display_.SetUpcomingScheduleProvider([schedule_service]() -> UpcomingScheduleList {
        if (const auto service = schedule_service.lock())
            return service->UpcomingSchedules();
        return {};
    });
    display_.ConfigureInfoShuttle(settings_.LoadInfoShuttle());
    weather_worker_ = std::thread([this]() {
        std::string previous_location;
        auto next = std::chrono::steady_clock::now();
        unsigned weather_ticks = 0;
        while (!weather_stop_.load()) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            auto config = settings_.LoadInfoShuttle();
            const bool refresh_requested = weather_refresh_requested_.load();
            if ((!config.enabled || !config.show_weather) && !refresh_requested)
                continue;
            auto now = std::chrono::steady_clock::now();
            if (config.weather_location != previous_location) {
                previous_location = config.weather_location;
                next = now;
                display_.SetInfoShuttleWeather("");
            }
            if (!refresh_requested && ++weather_ticks % 10 != 0)
                continue;
            if (!refresh_requested && now < next)
                continue;
            if (!Application::GetInstance().IsDeviceBridgeConnected())
                continue;
            weather_refresh_requested_.exchange(false);
            next = now + std::chrono::seconds(120 + esp_random() % 31);
            cJSON* payload = cJSON_CreateObject();
            if (!payload)
                continue;
            cJSON_AddStringToObject(payload, "op", "weather.current");
            cJSON_AddStringToObject(payload, "location", config.weather_location.c_str());
            char* encoded = cJSON_PrintUnformatted(payload);
            cJSON_Delete(payload);
            if (!encoded)
                continue;
            std::string request(encoded), result, error;
            cJSON_free(encoded);
            if (!Application::GetInstance().RequestService(request, &result, &error)) {
                ESP_LOGW(kTag, "Weather service request failed: %s", error.c_str());
                continue;
            }
            cJSON* response = cJSON_Parse(result.c_str());
            const auto* summary = cJSON_GetObjectItemCaseSensitive(response, "summary");
            const auto* icon = cJSON_GetObjectItemCaseSensitive(response, "icon_kind");
            // Discard responses for a location changed while the RPC was in flight.
            if (!weather_stop_.load() && cJSON_IsString(summary) && summary->valuestring &&
                std::strlen(summary->valuestring) <= 192 &&
                settings_.LoadInfoShuttle().weather_location == config.weather_location) {
                const auto read_metric = [response](const char* name, int maximum) {
                    const auto* value = cJSON_GetObjectItemCaseSensitive(response, name);
                    if (!cJSON_IsNumber(value) || !(value->valuedouble >= 0 &&
                                                    value->valuedouble <= maximum))
                        return -1;
                    return static_cast<int>(value->valuedouble + 0.5);
                };
                display_.SetInfoShuttleWeather(summary->valuestring,
                                               cJSON_IsNumber(icon) ? icon->valueint : -1,
                                               read_metric("humidity_percent", 100),
                                               read_metric("wind_speed_kmh", 500));
                next = std::chrono::steady_clock::now() +
                       std::chrono::seconds(900 + esp_random() % 61);
            } else if (!weather_stop_.load() &&
                       settings_.LoadInfoShuttle().weather_location == config.weather_location) {
                ESP_LOGW(kTag,
                         "Weather service returned no usable summary for the configured location");
            }
            cJSON_Delete(response);
        }
    });

#if CONFIG_KYNANGSO_ROBOT_D1_BLUETOOTH_SUPPORT
    if (bluetooth_.GetStatus().enabled) {
        esp_timer_create_args_t args = {};
        args.name = "bluetooth_ui";
        args.arg = this;
        args.callback = [](void* arg) {
            auto* self = static_cast<RobotController*>(arg);
            auto life = self->bluetooth_ui_lifetime_;
            if (!life->alive.load() || life->pending.exchange(true))
                return;
            Application::GetInstance().Schedule([self, life]() {
                if (life->alive.load())
                    self->UpdateBluetoothUi();
                life->pending.store(false);
            });
        };
        if (esp_timer_create(&args, &bluetooth_ui_timer_) == ESP_OK) {
            if (esp_timer_start_periodic(bluetooth_ui_timer_, 500000) != ESP_OK) {
                esp_timer_delete(bluetooth_ui_timer_);
                bluetooth_ui_timer_ = nullptr;
            }
        }
    }
#endif
    const auto config = settings_.LoadMotor();
    if (!drive_.SetCalibration(config.left_inverted, config.right_inverted, config.left_power,
                               config.right_power, config.swap_motor_channels)) {
        drive_.SetCalibration(config.left_inverted, config.right_inverted, 100, 100,
                              config.swap_motor_channels);
    }
    drive_.SetSpeed(config.delay_ms);
    const auto face = settings_.LoadFace();
    display_.ConfigureFace(face);
    drive_.ConfigureEmotionMotion(face.motion, face.intensity);
    edison_.Init(drive_, [this]() { return display_.IsExploring(); });
    display_.SetMusicFrameCallback([this](const AudioPlaybackFrame& frame, int bass, int treble) {
        edison_.OnMusicFrame(frame, bass, treble);
    });
    display_.SetBehaviorCallbacks(
        [this](bool speaking) { drive_.SetSpeaking(speaking); },
        [this](const char* emotion) {
            const std::string name(emotion);
            int preset = 0;
            if (name == "laugh" || name == "joy")
                preset = 1;
            else if (name == "angry" || name == "anger")
                preset = 2;
            else if (name == "surprised" || name == "astonished" || name == "wow" ||
                     name == "panic")
                preset = 3;
            else if (name == "sad" || name == "cry" || name == "disappointed")
                preset = 4;
            else if (name == "thinking" || name == "confused")
                preset = 5;
            else if (name == "sleepy" || name == "sleep")
                preset = 6;
            else if (name == "confident" || name == "cool")
                preset = 7;
            drive_.PlayEmotion(preset);
            if (preset != 0 || name == "happy" || name == "love") {
                edison_.Play(preset == 4 || preset == 5 || preset == 6 ? RobotEdison::Effect::Cool
                             : preset == 2 ? RobotEdison::Effect::Warm
                                           : RobotEdison::Effect::Celebrate);
            }
        });
    display_.SetFaceGifRequestCallback([this](const char* expression) {
        if (face_themes_)
            face_themes_->RequestEmotion(expression);
    });
    display_.SetStoryFinishedCallback([this, life = story_ui_alive_, secondary = &secondary_]() {
        story_active_.store(false);
        Application::GetInstance().Schedule([this, life, secondary]() {
            if (!life->load() || story_active_.load())
                return;
            secondary->ClearInfo();
        });
    });
    display_.SetStoryStandbyCallback([this, life = story_ui_alive_]() {
        if (!life->load() || !story_active_.load())
            return;
        Application::GetInstance().Schedule([this, life]() {
            if (!life->load() || !story_active_.load())
                return;
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateIdle) {
                ESP_LOGI(kTag, "Rearming listening for story continuation");
                app.StartListening();
            }
        });
    });
    display_.SetStoryTimeoutCallback([this, life = story_ui_alive_]() {
        Application::GetInstance().Schedule([this, life]() {
            if (!life->load() || story_active_.load())
                return;
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateListening)
                app.StopListening();
        });
    });
}

RobotController::~RobotController() {
    display_.SetLearningChatCallback({});
    story_ui_alive_->store(false);
    display_.SetStoryFinishedCallback({});
    display_.SetStoryStandbyCallback({});
    display_.SetStoryTimeoutCallback({});
    display_.StopStory();
    story_active_.store(false);
    secondary_.ClearInfo();
    StopScript();
    if (script_worker_.joinable())
        script_worker_.join();
    exploration_ui_alive_->store(false);
    safety_ui_alive_->store(false);
    exploration_ui_generation_->fetch_add(1);
    drive_.SetExplorationObserver({});
    drive_.SetSafetyObserver({});
    secondary_.ClearSafetyAlert();
    drive_.Stop();
    display_.StopExploration();
    face_theme_alive_->store(false);
    wait_screen_alive_->store(false);
    storage_.SetMountedCallback({});
    display_.SetFaceGifRequestCallback({});
    face_themes_.reset();
    weather_stop_.store(true);
    if (weather_worker_.joinable())
        weather_worker_.join();
#if CONFIG_KYNANGSO_ROBOT_D1_BLUETOOTH_SUPPORT
    bluetooth_ui_lifetime_->alive.store(false);
    if (bluetooth_ui_timer_) {
        esp_timer_stop_blocking(bluetooth_ui_timer_, portMAX_DELAY);
        esp_timer_delete(bluetooth_ui_timer_);
    }
    CloseBluetoothUi();
#endif
    time_service_->Stop();
    display_.SetUpcomingScheduleProvider({});
    display_.SetBehaviorCallbacks({}, {});
    display_.SetMusicFrameCallback({});
    drive_.ConfigureEmotionMotion(false, 60);
}

FaceConfig RobotController::GetFaceConfig() const { return settings_.LoadFace(); }

int RobotController::GetVolume() const {
    return Board::GetInstance().GetAudioCodec()->output_volume();
}

bool RobotController::SetVolume(int volume) {
    if (volume < 0 || volume > 100)
        return false;
    Application::GetInstance().Schedule(
        [volume]() { Board::GetInstance().GetAudioCodec()->SetOutputVolume(volume); });
    return true;
}

bool RobotController::ConfigureFace(const FaceConfig& config) {
    std::lock_guard<std::mutex> lock(config_mutex_);
    if (settings_.SaveFace(config) != ESP_OK)
        return false;
    drive_.ConfigureEmotionMotion(config.motion, config.intensity);
    Application::GetInstance().Schedule([this, config]() { display_.ConfigureFace(config); });
    return true;
}

InfoShuttleConfig RobotController::GetInfoShuttleConfig() const {
    return settings_.LoadInfoShuttle();
}

bool RobotController::ConfigureInfoShuttle(const InfoShuttleConfig& config) {
    if (!RobotSettings::ValidateInfoShuttle(config))
        return false;
    std::lock_guard<std::mutex> lock(config_mutex_);
    if (settings_.SaveInfoShuttle(config) != ESP_OK)
        return false;
    Application::GetInstance().Schedule(
        [this, config]() { display_.ConfigureInfoShuttle(config); });
    return true;
}

bool RobotController::OfflineDiagnosticsEnabled() const {
    return settings_.LoadOfflineDiagnostics();
}

bool RobotController::ConfigureOfflineDiagnostics(bool enabled) {
    if (settings_.SaveOfflineDiagnostics(enabled) != ESP_OK)
        return false;
    storage_.SetDiagnosticsEnabled(enabled);
    if (enabled)
        storage_.RecordDiagnostic(SdStorage::DiagnosticEvent::DiagnosticsEnabled);
    return true;
}

std::string RobotController::ArrivalPlan(const cJSON* command) {
    auto result = time_service_->Command(command);
    const auto* op = cJSON_GetObjectItemCaseSensitive(command, "op");
    if (!cJSON_IsString(op) || std::strcmp(op->valuestring, "arrival_preview") != 0)
        return result;

    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> parsed(cJSON_Parse(result.c_str()),
                                                           cJSON_Delete);
    if (!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(parsed.get(), "ok")))
        return result;
    UpcomingScheduleList view;
    view.clock_ready = true;
    const auto* items = cJSON_GetObjectItemCaseSensitive(parsed.get(), "milestones");
    const cJSON* item = nullptr;
    cJSON_ArrayForEach (item, items) {
        const char* local = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(item, "local"));
        const char* label = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(item, "label"));
        if (!local || std::strlen(local) < 16 || !label)
            continue;
        std::string date(local, 10);
        std::string title(label);
        if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "past")))
            title += " · Đã qua";
        view.events.push_back({date.substr(8, 2) + "/" + date.substr(5, 2),
                               std::string(local + 11, 5),
                               std::move(title),
                               {}});
    }
    display_.StartDailyBriefing(std::move(view), true);
    return result;
}

std::string RobotController::FocusNote(const cJSON* command, bool show_on_tft) {
    auto result = time_service_->Command(command);
    if (!show_on_tft)
        return result;
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> parsed(cJSON_Parse(result.c_str()),
                                                           cJSON_Delete);
    if (!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(parsed.get(), "ok")))
        return result;
    UpcomingScheduleList view;
    view.clock_ready = true;
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(parsed.get(), "active"))) {
        for (const auto& field :
             {std::pair{"next_step", "Bước tiếp theo"}, std::pair{"progress", "Đã làm đến đâu"},
              std::pair{"title", "Tên việc"}}) {
            const char* value =
                cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(parsed.get(), field.first));
            if (value && value[0])
                view.events.push_back({{}, field.second, value, {}});
        }
    } else {
        view.events.push_back({{}, {}, "Chưa có dự án đang theo dõi", {}});
    }
    display_.StartDailyBriefing(std::move(view), true, "Ghi chú tiến độ", true);
    return result;
}

cJSON* RobotController::DailyBriefing() {
    auto schedules = time_service_->UpcomingSchedules(true);
    const auto weather = display_.BriefingWeather();
    if (weather.empty() && Application::GetInstance().IsDeviceBridgeConnected())
        weather_refresh_requested_.store(true);
    auto* response = cJSON_CreateObject();
    if (!response)
        return nullptr;
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddBoolToObject(response, "clock_ready", schedules.clock_ready);
    cJSON_AddStringToObject(response, "weather", weather.c_str());
    auto* entries = cJSON_AddArrayToObject(response, "entries");
    if (entries) {
        for (const auto& event : schedules.events) {
            auto* item = cJSON_CreateObject();
            if (!item)
                break;
            cJSON_AddStringToObject(item, "title", event.title.c_str());
            cJSON_AddStringToObject(item, "time", event.time.c_str());
            cJSON_AddItemToArray(entries, item);
        }
    }
    if (!schedules.events.empty() && !schedules.events.front().prepare_at.empty()) {
        const auto& next = schedules.events.front();
        if (auto* prep = cJSON_AddObjectToObject(response, "preparation")) {
            cJSON_AddStringToObject(prep, "title", next.title.c_str());
            cJSON_AddStringToObject(prep, "at", next.prepare_at.c_str());
            cJSON_AddNumberToObject(prep, "minutes_before", 15);
        }
    }
    cJSON_AddBoolToObject(response, "display_queued",
                          display_.StartDailyBriefing(std::move(schedules)));
    return response;
}

bool RobotController::AdvanceInfoShuttle() {
    if (!settings_.LoadInfoShuttle().enabled)
        return false;
    Application::GetInstance().Schedule([this]() { display_.ShowNextInfoShuttleCard(); });
    return true;
}

bool RobotController::RefreshInfoShuttleWeather() {
    const auto config = settings_.LoadInfoShuttle();
    if (!config.enabled || !config.show_weather ||
        !Application::GetInstance().IsDeviceBridgeConnected())
        return false;
    weather_refresh_requested_.store(true);
    return true;
}

bool RobotController::SetInfoShuttleWeather(std::string summary, int icon_kind) {
    if (summary.size() > 192 ||
        std::any_of(summary.begin(), summary.end(), [](unsigned char value) {
            return value < 0x20 && value != '\n' && value != '\t';
        }))
        return false;
    if (icon_kind < -1 || icon_kind > 6)
        return false;
    Application::GetInstance().Schedule([this, summary = std::move(summary), icon_kind]() {
        display_.SetInfoShuttleWeather(summary, icon_kind);
    });
    return true;
}

cJSON* RobotController::WaitScreenPacksSnapshot() {
    const auto storage_status = storage_.GetStatus();
    cJSON* response = cJSON_CreateObject();
    if (!response)
        return nullptr;
    cJSON_AddStringToObject(response, "storage_state", storage_status.state.c_str());
    cJSON_AddBoolToObject(response, "available", storage_status.state == "mounted");
    bool truncated = false;
    {
        std::lock_guard<std::mutex> lock(wait_screen_mutex_);
        cJSON_AddStringToObject(response, "active_id",
                                wait_screen_pack_ ? wait_screen_pack_->id.c_str() : "");
        cJSON_AddStringToObject(response, "active_name",
                                wait_screen_pack_ ? wait_screen_pack_->name.c_str() : "");
    }
    cJSON* packs = cJSON_AddArrayToObject(response, "packs");
    std::string message;
    if (storage_status.state != "mounted") {
        message = storage_status.message;
    } else if (packs != nullptr) {
        constexpr size_t kMaxListedEntries = 240;
        size_t offset = 0;
        while (offset < kMaxListedEntries) {
            SdStorage::Listing listing;
            const auto listed = storage_.List("/robot/wait-screens", offset, listing);
            if (!listed) {
                message = listed.code == SdStorage::Code::NotFound
                              ? "Chưa có thư mục /robot/wait-screens trên thẻ nhớ."
                              : listed.message;
                break;
            }
            for (const auto& file : listing.entries) {
                if (file.directory || file.name.size() < 7 ||
                    file.name.substr(file.name.size() - 6) != ".packl" || file.size == 0 ||
                    file.size > kWaitScreenPackMaxBytes)
                    continue;
                const std::string id = file.name.substr(0, file.name.size() - 6);
                bool valid_id = !id.empty() && id.size() <= 32;
                for (const unsigned char c : id)
                    valid_id = valid_id && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                                            c == '-' || c == '_');
                if (!valid_id)
                    continue;
                cJSON* item = cJSON_CreateObject();
                if (!item)
                    continue;
                cJSON_AddStringToObject(item, "id", id.c_str());
                cJSON_AddStringToObject(item, "name", id.c_str());
                cJSON_AddNumberToObject(item, "size", static_cast<double>(file.size));
                cJSON_AddItemToArray(packs, item);
            }
            if (!listing.more)
                break;
            if (listing.next_offset <= offset || listing.next_offset >= kMaxListedEntries) {
                truncated = true;
                break;
            }
            offset = listing.next_offset;
        }
    }
    cJSON_AddBoolToObject(response, "truncated", truncated);
    if (message.empty())
        message = "Đã đọc kho pack trên microSD.";
    cJSON_AddStringToObject(response, "message", message.c_str());
    return response;
}

std::string RobotController::SelectWaitScreenPack(const std::string& id) {
    if (id.empty()) {
        if (settings_.SaveWaitScreenPackId("") != ESP_OK)
            return "Không lưu được lựa chọn trong bộ nhớ robot.";
        {
            std::lock_guard<std::mutex> lock(wait_screen_mutex_);
            wait_screen_pack_.reset();
        }
        auto alive = wait_screen_alive_;
        auto* view = &display_;
        Application::GetInstance().Schedule([alive, view]() {
            if (alive->load())
                view->SetWaitScreenPack(nullptr);
        });
        return {};
    }
    if (id.size() > 32)
        return "Mã pack không hợp lệ.";
    for (const unsigned char c : id)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
            return "Mã pack không hợp lệ.";
    if (storage_.GetStatus().state != "mounted")
        return "Hãy gắn microSD và mở thư mục /robot/wait-screens trước.";

    const std::string filename = id + ".packl";
    SdStorage::Entry found;
    bool pack_found = false;
    size_t offset = 0;
    for (; offset < 240;) {
        SdStorage::Listing listing;
        const auto listed = storage_.List("/robot/wait-screens", offset, listing);
        if (!listed)
            return listed.code == SdStorage::Code::NotFound
                       ? "Chưa có thư mục /robot/wait-screens trên thẻ nhớ."
                       : listed.message;
        const auto match = std::find_if(
            listing.entries.begin(), listing.entries.end(),
            [&](const SdStorage::Entry& file) { return !file.directory && file.name == filename; });
        if (match != listing.entries.end()) {
            found = *match;
            pack_found = true;
            break;
        }
        if (!listing.more || listing.next_offset <= offset)
            break;
        offset = listing.next_offset;
    }
    if (!pack_found)
        return "Không tìm thấy pack .packl trong /robot/wait-screens.";
    if (found.size == 0 || found.size > kWaitScreenPackMaxBytes)
        return "Pack phải có dung lượng từ 1 byte đến 1 MiB.";

    auto* memory = static_cast<uint8_t*>(
        heap_caps_malloc(static_cast<size_t>(found.size), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!memory)
        memory = static_cast<uint8_t*>(
            heap_caps_malloc(static_cast<size_t>(found.size), MALLOC_CAP_8BIT));
    if (!memory)
        return "Không đủ bộ nhớ để đọc pack.";
    size_t used = 0;
    const auto downloaded =
        storage_.Download("/robot/wait-screens/" + filename, [&](const char* data, size_t size) {
            if (size > found.size - used)
                return false;
            std::memcpy(memory + used, data, size);
            used += size;
            return true;
        });
    if (!downloaded || used != found.size) {
        heap_caps_free(memory);
        return downloaded ? "Không đọc đủ dữ liệu của pack từ thẻ nhớ." : downloaded.message;
    }
    std::shared_ptr<const uint8_t> archive(
        memory, [](const uint8_t* pointer) { heap_caps_free(const_cast<uint8_t*>(pointer)); });
    WaitScreenPack parsed;
    std::string error;
    if (!ParseWaitScreenPack(std::move(archive), used, id, parsed, error))
        return error;
    if (settings_.SaveWaitScreenPackId(id) != ESP_OK)
        return "Pack hợp lệ nhưng không lưu được lựa chọn vào bộ nhớ robot.";
    auto active = std::make_shared<WaitScreenPack>(std::move(parsed));
    {
        std::lock_guard<std::mutex> lock(wait_screen_mutex_);
        wait_screen_pack_ = active;
    }
    auto alive = wait_screen_alive_;
    auto* view = &display_;
    Application::GetInstance().Schedule([alive, view, active]() {
        if (alive->load())
            view->SetWaitScreenPack(active);
    });
    return {};
}

void RobotController::ShowLunarCalendarResult(int solar_day, int solar_month, int solar_year,
                                              const VietnameseLunarDate& lunar,
                                              LunarCalendarEvents events, size_t event_count,
                                              bool events_loaded) {
    Application::GetInstance().Schedule(
        [this, solar_day, solar_month, solar_year, lunar, events, event_count, events_loaded]() {
            display_.ShowLunarCalendarResult(solar_day, solar_month, solar_year, lunar, events,
                                             event_count, events_loaded);
        });
}

void RobotController::ShowCulturalReading(CulturalReading reading) {
    Application::GetInstance().Schedule(
        [this, reading = std::move(reading)]() { display_.ShowCulturalReading(reading); });
}

bool RobotController::ShowStory(std::string title, std::string category, int duration_seconds) {
    const auto has_control = [](const std::string& text) {
        return std::any_of(text.begin(), text.end(),
                           [](unsigned char value) { return value < 0x20 || value == 0x7f; });
    };
    if (title.empty() || title.size() > 120 || category.empty() || category.size() > 48 ||
        duration_seconds < 30 || duration_seconds > 210 || has_control(title) ||
        has_control(category))
        return false;

    const int display_duration_ms = std::min((duration_seconds + 15) * 1000, 240000);
    story_active_.store(true);
    Application::GetInstance().Schedule(
        [this, title = std::move(title), category = std::move(category), display_duration_ms]() {
            if (!display_.ShowStory(title, category, display_duration_ms)) {
                story_active_.store(false);
                return;
            }
            if (secondary_.IsAvailable()) {
                secondary_.ShowInfo(title.c_str(), category.c_str(), "ĐANG KỂ", "Chạm đôi để ngắt",
                                    display_duration_ms, 2, 900);
            }
        });
    return true;
}

bool RobotController::StopStory() {
    if (!story_active_.exchange(false))
        return false;
    Application::GetInstance().Schedule([this]() {
        if (!display_.StopStory())
            secondary_.ClearInfo();
    });
    return true;
}

bool RobotController::ShowNews(std::string headline, std::string source) {
    const auto has_control = [](const std::string& text) {
        return std::any_of(text.begin(), text.end(),
                           [](unsigned char value) { return value < 0x20 || value == 0x7f; });
    };
    if (headline.empty() || headline.size() > 160 || source.empty() || source.size() > 48 ||
        has_control(headline) || has_control(source))
        return false;

    const std::string tft_message = headline + " · " + source;
    const std::string oled_message = headline + " · " + source;
    Application::GetInstance().Schedule([this, tft_message, oled_message]() {
        display_.ShowNotification(tft_message.c_str(), 12000);
        if (secondary_.IsAvailable())
            secondary_.ShowText(oled_message, 12000, 2);
    });
    return true;
}

bool RobotController::ShowMarketBulletin(kynangso::MarketBulletin bulletin) {
    if (bulletin.tile_count == 0 || bulletin.tile_count > bulletin.tiles.size())
        return false;

    for (size_t i = 0; i < bulletin.tile_count; ++i) {
        const auto& tile = bulletin.tiles[i];
        if ((tile.category != "agriculture" && tile.category != "gold_silver" &&
             tile.category != "fuel" && tile.category != "fx") ||
            tile.updated_at.size() > 32 || tile.row_count > tile.rows.size())
            return false;
        for (size_t previous = 0; previous < i; ++previous) {
            if (bulletin.tiles[previous].category == tile.category)
                return false;
        }
        const auto valid_text = [](const std::string& value, size_t max_bytes) {
            return value.size() <= max_bytes &&
                   std::none_of(value.begin(), value.end(),
                                [](unsigned char byte) { return byte < 0x20 || byte == 0x7f; });
        };
        if (!valid_text(tile.updated_at, 32))
            return false;
        if (tile.available != (tile.row_count > 0))
            return false;
        for (size_t row = 0; row < tile.row_count; ++row) {
            if (tile.rows[row].label.empty() || tile.rows[row].value.empty() ||
                !valid_text(tile.rows[row].label, 48) || !valid_text(tile.rows[row].value, 40))
                return false;
        }
    }

    Application::GetInstance().Schedule([this, bulletin = std::move(bulletin)]() mutable {
        display_.ShowMarketBulletin(std::move(bulletin));
    });
    return true;
}

bool RobotController::ShowFootballBulletin(kynangso::FootballBulletin bulletin) {
    const auto valid_text = [](const std::string& value, size_t max_bytes,
                               bool allow_newline = false) {
        return value.size() <= max_bytes &&
               std::none_of(value.begin(), value.end(), [allow_newline](unsigned char byte) {
                   return (byte < 0x20 && !(allow_newline && byte == '\n')) || byte == 0x7f;
               });
    };
    if (bulletin.title.empty() || !valid_text(bulletin.title, 48) ||
        !valid_text(bulletin.subtitle, 32) || bulletin.row_count == 0 ||
        bulletin.row_count > bulletin.rows.size())
        return false;
    for (size_t i = 0; i < bulletin.row_count; ++i) {
        const auto& row = bulletin.rows[i];
        if (row.left.empty() || !valid_text(row.left, 72))
            return false;
        if (bulletin.layout == kynangso::FootballBulletinLayout::Legacy) {
            if (row.right.empty() || !valid_text(row.right, 40))
                return false;
        } else if (row.center.empty() || row.right.empty() ||
                   !valid_text(row.center, 32,
                               bulletin.layout == kynangso::FootballBulletinLayout::Fixtures) ||
                   !valid_text(row.right, 72)) {
            return false;
        }
    }

    Application::GetInstance().Schedule([this, bulletin = std::move(bulletin)]() mutable {
        display_.ShowFootballBulletin(std::move(bulletin));
    });
    return true;
}

bool RobotController::ShowLotteryResult(std::string outcome, std::string title,
                                        std::string detail) {
    const auto has_control = [](const std::string& text) {
        return std::any_of(text.begin(), text.end(),
                           [](unsigned char value) { return value < 0x20 || value == 0x7f; });
    };
    if ((outcome != "win" && outcome != "no_win" && outcome != "results") || title.empty() ||
        title.size() > 72 || detail.size() > 128 || has_control(title) || has_control(detail))
        return false;

    const char* emotion = outcome == "win" ? "happy" : outcome == "no_win" ? "sad" : "neutral";
    const std::string tft_message = title + "\n" + detail;
    const std::string oled_message = title + " · " + detail;
    Application::GetInstance().Schedule([this, emotion, tft_message, oled_message]() {
        display_.PreviewFaceEmotion(emotion, 5000);
        display_.ShowNotification(tft_message.c_str(), 15000);
        if (secondary_.IsAvailable())
            secondary_.ShowText(oled_message, 15000, 2);
    });
    return true;
}

bool RobotController::ShowLotteryDraw(kynangso::LotteryDraw draw) {
    if (draw.title.empty() || draw.title.size() > 48 || draw.subtitle.size() > 40 ||
        draw.status_text.size() > 48 || draw.number_count > draw.numbers.size())
        return false;
    const auto has_control = [](const std::string& text) {
        return std::any_of(text.begin(), text.end(),
                           [](unsigned char value) { return value < 0x20 || value == 0x7f; });
    };
    if (has_control(draw.title) || has_control(draw.subtitle) || has_control(draw.status_text))
        return false;

    uint8_t upper_bound = 99;
    if (draw.game == kynangso::LotteryDrawGame::Mega645)
        upper_bound = 45;
    else if (draw.game == kynangso::LotteryDrawGame::Power655)
        upper_bound = 55;

    const size_t expected_count = draw.game == kynangso::LotteryDrawGame::Province ? 1 : 6;
    if (draw.pages.empty() &&
        (draw.number_count != expected_count ||
         (draw.mode == kynangso::LotteryDrawMode::Result &&
          draw.game == kynangso::LotteryDrawGame::Province) ||
         (draw.mode == kynangso::LotteryDrawMode::Lucky &&
          draw.outcome != kynangso::LotteryDrawOutcome::Results) ||
         (draw.has_special_number && draw.game != kynangso::LotteryDrawGame::Power655)))
        return false;

    for (size_t index = 0; index < draw.number_count; ++index) {
        const uint8_t number = draw.numbers[index];
        if ((draw.game == kynangso::LotteryDrawGame::Province && number > upper_bound) ||
            (draw.game != kynangso::LotteryDrawGame::Province &&
             (number == 0 || number > upper_bound)))
            return false;
        for (size_t previous = 0; previous < index; ++previous) {
            if (draw.numbers[previous] == number)
                return false;
        }
    }
    if (draw.has_special_number &&
        (draw.special_number == 0 || draw.special_number > upper_bound ||
         std::find(draw.numbers.begin(), draw.numbers.begin() + draw.number_count,
                   draw.special_number) != draw.numbers.begin() + draw.number_count))
        return false;

    std::string oled_message = draw.title + "\n";
    for (size_t index = 0; index < draw.number_count; ++index) {
        if (index > 0)
            oled_message += " · ";
        if (draw.numbers[index] < 10)
            oled_message += "0";
        oled_message += std::to_string(draw.numbers[index]);
    }
    if (draw.has_special_number) {
        oled_message += " · ĐB ";
        if (draw.special_number < 10)
            oled_message += "0";
        oled_message += std::to_string(draw.special_number);
    }

    Application::GetInstance().Schedule(
        [this, draw = std::move(draw), oled_message = std::move(oled_message)]() mutable {
            display_.ShowLotteryDraw(std::move(draw));
            if (secondary_.IsAvailable())
                secondary_.ShowText(oled_message, 6500, 2);
        });
    return true;
}

bool RobotController::StartNameWheel(std::vector<std::string> names, std::string winner) {
    if (names.size() < 2 || names.size() > 16 || winner.empty() ||
        std::find(names.begin(), names.end(), winner) == names.end())
        return false;
    for (const auto& name : names) {
        if (name.empty() || name.size() > 48 ||
            std::any_of(name.begin(), name.end(),
                        [](unsigned char value) { return value < 0x20 || value == 0x7F; }))
            return false;
    }
    if (!display_.CanStartNameWheel())
        return false;
    Application::GetInstance().Schedule(
        [this, names = std::move(names), winner = std::move(winner)]() mutable {
            display_.StartNameWheel(std::move(names), std::move(winner));
        });
    return true;
}

bool RobotController::ShowRandomList(std::vector<std::string> items) {
    if (items.size() < 2 || items.size() > 16)
        return false;
    for (const auto& item : items) {
        if (item.empty() || item.size() > 64 ||
            std::any_of(item.begin(), item.end(),
                        [](unsigned char value) { return value < 0x20 || value == 0x7F; }))
            return false;
    }
    if (!display_.CanStartRandomList())
        return false;
    Application::GetInstance().Schedule(
        [this, items = std::move(items)]() mutable { display_.ShowRandomList(std::move(items)); });
    return true;
}

bool RobotController::PreviewFace(int emotion) {
    if (emotion < 0 || emotion >= kFaceEmotionCount)
        return false;
    Application::GetInstance().Schedule(
        [this, emotion]() { display_.PreviewFaceEmotion(kFaceEmotions[emotion], 5000); });
    return true;
}

bool RobotController::PreviewEmotion(int preset) {
    if (!drive_.PlayEmotion(preset, true))
        return false;
    static constexpr const char* emotions[] = {"happy", "laugh",    "angry",  "surprised",
                                               "sad",   "confused", "sleepy", "confident"};
    const std::string emotion = emotions[preset];
    Application::GetInstance().Schedule(
        [this, emotion]() { display_.PreviewFaceEmotion(emotion.c_str()); });
    return true;
}

MotorConfig RobotController::GetMotorConfig() const { return settings_.LoadMotor(); }

DistanceSensorStatus RobotController::GetDistanceSensorStatus() const {
    return distance_safety_.GetStatus();
}

TouchMotionStopResult RobotController::ConsumeTouchStopForActiveMotion() {
    bool motion_active;
    {
        std::lock_guard<std::mutex> lock(script_mutex_);
        motion_active = script_running_;
    }
    motion_active = motion_active || drive_.IsRoutineRunning() || display_.IsExploring() ||
                    drive_.IsSafetyAlertActive();
    if (!motion_active) {
        touch_stop_doubletap_consumed_.store(false);
        return TouchMotionStopResult::NoMotion;
    }
    bool not_acknowledged = false;
    return touch_stop_doubletap_consumed_.compare_exchange_strong(not_acknowledged, true)
               ? TouchMotionStopResult::StopAndListen
               : TouchMotionStopResult::AlreadyStopping;
}

void RobotController::ShowDistanceSensorStatusOnOled() {
    const auto status = GetDistanceSensorStatus();
    char title[48] = {};
    char value[32] = {};
    char state[48] = {};
    char detail[48] = {};

    std::snprintf(title, sizeof(title), "%s / %s",
                  status.config.mode == DistanceMountMode::Desk ? "VL53 MÉP BÀN" : "VL53 TRƯỚC",
                  status.config.enabled ? "BẬT" : "TẮT");
    if (status.sensor_ready && status.reading_valid) {
        std::snprintf(value, sizeof(value), "%d mm", status.range_mm);
    } else {
        std::snprintf(value, sizeof(value), "-- mm");
    }

    const char* state_text = status.config.enabled ? "ĐANG ĐO" : "TIẾT KIỆM";
    if (!status.supported) {
        state_text = "CHƯA HỖ TRỢ";
    } else if (!status.extension_enabled) {
        state_text = "CẢM BIẾN ĐÃ TẮT";
    } else if (!status.sensor_ready) {
        state_text = "LỖI CẢM BIẾN";
    } else if (status.state == "calibrating") {
        state_text = "ĐANG HIỆU CHUẨN";
    } else if (status.state == "baseline_mismatch") {
        state_text = "LỆCH MỐC BÀN";
    } else if (status.state == "calibration_required") {
        state_text = "CHƯA HIỆU CHUẨN";
    } else if (status.table_edge) {
        state_text = "PHÁT HIỆN MÉP BÀN";
    } else if (status.obstacle) {
        state_text = "CÓ VẬT CẢN";
    } else if (!status.reading_valid) {
        state_text = "ĐANG CHỜ SỐ ĐO";
    } else if (status.config.enabled) {
        state_text = "AN TOÀN";
    }
    std::snprintf(state, sizeof(state), "%s", state_text);

    if (status.age_ms >= 0) {
        std::snprintf(detail, sizeof(detail), "%s %d ms",
                      status.reading_valid ? "ĐỘ MỚI" : "MẪU CŨ", status.age_ms);
    } else if (status.config.mode == DistanceMountMode::Desk && status.calibrated) {
        std::snprintf(detail, sizeof(detail), "MẶT BÀN ĐÃ HIỆU CHUẨN");
    } else {
        std::snprintf(detail, sizeof(detail), "I2C GPIO42 / GPIO41");
    }

    Application::GetInstance().Schedule([this, title = std::string(title),
                                         value = std::string(value), state = std::string(state),
                                         detail = std::string(detail)]() {
        secondary_.ShowInfo(title.c_str(), value.c_str(), state.c_str(), detail.c_str(), 15000);
    });
}

bool RobotController::ConfigureDistanceSafety(const DistanceSafetyConfig& config) {
    return distance_safety_.Configure(config);
}

bool RobotController::CalibrateDeskSurface() { return distance_safety_.CalibrateDeskSurface(); }

bool RobotController::ApplyDistanceSensorExtension() {
    const bool enabled = settings_.LoadExtensions().vl53l0x;
#if CONFIG_KYNANGSO_ROBOT_VL53L0X_SUPPORT
    if (enabled)
        return distance_safety_.Start();

    StopScript();
    exploration_ui_generation_->fetch_add(1);
    drive_.Stop();
    display_.StopExploration();
    edison_.SetTurnSignal(0, 0);
    return distance_safety_.Stop();
#else
    return !enabled;
#endif
}

bool RobotController::ConfigureMotor(const MotorConfig& config) {
    std::lock_guard<std::mutex> lock(config_mutex_);
    if (!RobotSettings::ValidateMotor(config) ||
        !drive_.SetCalibration(config.left_inverted, config.right_inverted, config.left_power,
                               config.right_power, config.swap_motor_channels))
        return false;
    if (settings_.SaveMotor(config) != ESP_OK) {
        const auto previous = settings_.LoadMotor();
        drive_.SetCalibration(previous.left_inverted, previous.right_inverted, previous.left_power,
                              previous.right_power, previous.swap_motor_channels);
        return false;
    }
    drive_.SetSpeed(config.delay_ms);
    return true;
}

bool RobotController::Move(RobotDrive::Direction direction, int steps, int delay_ms) {
    StopScript();
    if (drive_.IsRoutineRunning() || display_.IsExploring()) {
        exploration_ui_generation_->fetch_add(1);
        drive_.CancelRoutineForManualControl();
        edison_.SetTurnSignal(0, 0);
    }
    display_.StopExploration();
    return drive_.Move(direction, steps, delay_ms);
}
bool RobotController::Step(int steps, int delay_ms) {
    StopScript();
    if (steps != 0) {
        if (drive_.IsRoutineRunning() || display_.IsExploring()) {
            exploration_ui_generation_->fetch_add(1);
            drive_.CancelRoutineForManualControl();
            edison_.SetTurnSignal(0, 0);
        }
        display_.StopExploration();
    }
    return drive_.Step(steps, delay_ms);
}
bool RobotController::DriveJoystick(int x, int y) {
    const bool manual_input = x < -15 || x > 15 || y < -15 || y > 15;
    if (manual_input) {
        StopScript();
        if (drive_.IsRoutineRunning() || display_.IsExploring()) {
            exploration_ui_generation_->fetch_add(1);
            drive_.CancelRoutineForManualControl();
            edison_.SetTurnSignal(0, 0);
        }
    }
    if (manual_input)
        display_.StopExploration();
    int turn;
    const bool accepted = drive_.DriveJoystick(x, y, turn);
    edison_.SetTurnSignal(accepted ? turn : 0, RobotDrive::kJoystickLeaseMs);
    return accepted;
}
RobotDrive::SafetyBlockReason RobotController::GetJoystickSafetyBlockReason(int x, int y) const {
    return drive_.GetJoystickSafetyBlockReason(x, y);
}

void RobotController::Stop() {
    exploration_ui_generation_->fetch_add(1);
    StopScript();
    drive_.Stop();
    display_.StopExploration();
    edison_.SetTurnSignal(0, 0);
    edison_.Play(RobotEdison::Effect::Stop);
}
bool RobotController::StartRoutine(RobotDrive::Routine routine) {
    if (routine == RobotDrive::Routine::Explore)
        return StartExploration();
    StopScript();
    drive_.Stop();
    exploration_ui_generation_->fetch_add(1);
    display_.StopExploration();
    edison_.SetTurnSignal(0, 0);
    touch_stop_doubletap_consumed_.store(false);
    return drive_.StartRoutine(routine);
}
bool RobotController::StartExploration(std::string* unavailable_reason) {
    if (unavailable_reason != nullptr)
        unavailable_reason->clear();
    StopScript();
    const auto sensor = distance_safety_.GetStatus();
    if (!sensor.supported) {
        if (unavailable_reason != nullptr)
            *unavailable_reason = "Firmware hiện tại chưa biên dịch hỗ trợ VL53L0X.";
        return false;
    }
    if (!sensor.extension_enabled) {
        if (unavailable_reason != nullptr)
            *unavailable_reason = "Cảm biến VL53L0X đang tắt trong Phần mở rộng tùy chọn.";
        return false;
    }
    if (!sensor.config.enabled) {
        if (unavailable_reason != nullptr)
            *unavailable_reason = "Chưa bật bảo vệ VL53L0X. Bật bảo vệ khoảng cách trước.";
        return false;
    }
    if (!sensor.sensor_ready) {
        if (unavailable_reason != nullptr)
            *unavailable_reason = "VL53L0X chưa sẵn sàng: " + sensor.message;
        return false;
    }
    if (sensor.calibration_state == "running") {
        if (unavailable_reason != nullptr)
            *unavailable_reason = "Đang hiệu chuẩn mặt bàn; đợi hiệu chuẩn hoàn tất rồi thử lại.";
        return false;
    }
    if (sensor.config.mode == DistanceMountMode::Desk && !sensor.calibrated) {
        if (unavailable_reason != nullptr)
            *unavailable_reason = "Hiệu chuẩn mặt bàn trước khi tự khám phá ở chế độ mép bàn.";
        return false;
    }
    if (sensor.state == "baseline_mismatch") {
        if (unavailable_reason != nullptr)
            *unavailable_reason = sensor.message;
        return false;
    }
    if (!drive_.IsRoutineRunning() && display_.IsExploring())
        display_.StopExploration();
    if (!display_.StartExploration(unavailable_reason))
        return false;
    drive_.Stop();
    exploration_ui_generation_->fetch_add(1);
    touch_stop_doubletap_consumed_.store(false);
    if (!drive_.StartRoutine(RobotDrive::Routine::Explore)) {
        display_.StopExploration();
        if (unavailable_reason != nullptr)
            *unavailable_reason =
                "Cảm biến chưa xác nhận vùng an toàn hoặc robot vừa bận; hãy kiểm tra trạng thái "
                "rồi thử lại.";
        return false;
    }
    edison_.SetTurnSignal(0, 0);
    return true;
}
bool RobotController::IsRoutineRunning() const {
    return drive_.IsRoutineRunning() || display_.IsExploring();
}
void RobotController::SetDurationUnit(int delay_ms) { drive_.SetSpeed(delay_ms); }

bool RobotController::IsOledEnabled() const { return secondary_.IsEnabled(); }
bool RobotController::IsOledAvailable() const { return secondary_.IsAvailable(); }
esp_err_t RobotController::OledLastError() const { return secondary_.LastError(); }
void RobotController::ApplyOledExtension() {
    Application::GetInstance().Schedule(
        [this]() { secondary_.SetEnabled(settings_.LoadExtensions().oled); });
}

OledConfig RobotController::GetOledConfig() const { return settings_.LoadOled(); }

bool RobotController::ConfigureOled(const OledConfig& config) {
    std::lock_guard<std::mutex> lock(config_mutex_);
    if (settings_.SaveOled(config) != ESP_OK)
        return false;
    ReinitializeOled();
    return true;
}

bool RobotController::SetOledMode(int mode) {
    std::lock_guard<std::mutex> lock(config_mutex_);
    if (settings_.SetOledMode(mode) != ESP_OK)
        return false;
    Application::GetInstance().Schedule([this]() { secondary_.ApplySettings(); });
    return true;
}

bool RobotController::SetOledMarqueeSpeed(int speed) {
    std::lock_guard<std::mutex> lock(config_mutex_);
    if (settings_.SaveOledSpeed(speed) != ESP_OK)
        return false;
    Application::GetInstance().Schedule([this]() { secondary_.ApplySettings(); });
    return true;
}

bool RobotController::SaveOledMessage(const std::string& text, int speed, int font_size) {
    std::lock_guard<std::mutex> lock(config_mutex_);
    if (settings_.SaveMarquee(text, speed, font_size) != ESP_OK)
        return false;
    Application::GetInstance().Schedule([this]() { secondary_.ApplySettings(); });
    return true;
}

void RobotController::ReinitializeOled() {
    Application::GetInstance().Schedule([this]() { secondary_.Reinitialize(); });
}

std::string RobotController::ShowIp() {
    auto& wifi = WifiManager::GetInstance();
    if (!wifi.IsConnected())
        return {};
    const auto address = wifi.GetIpAddress();
    Application::GetInstance().Schedule([this, address]() {
        secondary_.ShowIp(address);
        const std::string message = "IP: " + address;
        display_.ShowNotification(message.c_str(), 10000);
    });
    return address;
}

bool RobotController::ShowOledText(std::string text, int duration_ms, int speed) {
    if (text.empty() || text.size() > OledDisplayController::kMaxTextLength ||
        text.find('\0') != std::string::npos || duration_ms < 1000 || duration_ms > 30000 ||
        !OledDisplayController::IsValidSpeed(speed) || !secondary_.IsAvailable())
        return false;
    Application::GetInstance().Schedule([this, text = std::move(text), duration_ms, speed]() {
        secondary_.ShowText(text, duration_ms, speed);
    });
    return true;
}

bool RobotController::ShowPaymentQr(int duration_ms) {
    if (duration_ms < 5000 || duration_ms > 120000)
        return false;
    const auto config = settings_.LoadQr();
    if (!config.valid)
        return false;
    if (config.payload[0] != '\0')
        return ShowQr(config.payload, config.caption, duration_ms);
    Application::GetInstance().Schedule(
        [this, duration_ms]() { display_.ShowPaymentQr(duration_ms); });
    return true;
}

QrConfig RobotController::GetQrConfig() const { return settings_.LoadQr(); }

bool RobotController::ConfigureQr(const QrConfig& config) {
    std::lock_guard<std::mutex> lock(config_mutex_);
    return settings_.SaveQr(config) == ESP_OK;
}

bool RobotController::ShowQr(std::string payload, std::string caption, int duration_ms) {
    if (duration_ms < 5000 || duration_ms > 120000 || !RobotQrCode::ValidText(caption, 96))
        return false;
    auto code = std::make_shared<RobotQrCode>();
    if (!RobotQrCode::Generate(payload, *code))
        return false;
    Application::GetInstance().Schedule(
        [this, code = std::move(code), caption = std::move(caption), duration_ms]() {
            display_.ShowPaymentQr(duration_ms, code, caption);
        });
    return true;
}

bool RobotController::ShowIpQr(int duration_ms) {
    const auto& wifi = WifiManager::GetInstance();
    if (!wifi.IsConnected())
        return false;
    const auto url = "http://" + wifi.GetIpAddress() + "/";
    return ShowQr(url, url, duration_ms);
}

void RobotController::SetEmotion(std::string emotion) {
    Application::GetInstance().Schedule(
        [this, emotion = std::move(emotion)]() { display_.SetEmotion(emotion.c_str()); });
}

int RobotController::GetTftRotation() const { return settings_.LoadTftRotation(); }

bool RobotController::SetTftRotation(int rotation) {
    std::lock_guard<std::mutex> lock(config_mutex_);
    if (!apply_tft_rotation_ || settings_.SaveTftRotation(rotation) != ESP_OK)
        return false;
    Application::GetInstance().Schedule([this, rotation]() { apply_tft_rotation_(rotation); });
    return true;
}

BootAudioConfig RobotController::GetBootAudioConfig() const { return settings_.LoadBootAudio(); }

bool RobotController::SetBootAudioConfig(const BootAudioConfig& config) {
    std::lock_guard<std::mutex> lock(config_mutex_);
    if (settings_.SaveBootAudio(config) != ESP_OK)
        return false;
    Application::GetInstance().Schedule([config]() {
        Application::GetInstance().SetBootAudioConfig(config.enabled, config.volume);
    });
    return true;
}

WebPromptQueueResult RobotController::QueueWebPrompt(std::string prompt) {
    return web_chat_.Queue(std::move(prompt));
}
bool RobotController::CancelWebPromptConversation() { return web_chat_.Cancel(); }
bool RobotController::WakeWordEnabled() const {
    return Settings("robot_voice").GetBool("wake_enabled", true);
}
std::string RobotController::WakeWordModel() const {
#ifndef CONFIG_KYNANGSO_ROBOT_DEFAULT_WAKE_WORD
#define CONFIG_KYNANGSO_ROBOT_DEFAULT_WAKE_WORD "wn9_hilili_tts"
#endif
    const auto configured =
        Settings("robot_voice").GetString("wake_model", CONFIG_KYNANGSO_ROBOT_DEFAULT_WAKE_WORD);
    const auto* profile = FindWakeWordProfile(configured);
    if (profile != nullptr)
        return profile->model;
    // RobotController is created before the assets partition has loaded its
    // speech models. Keep a persisted model ID through that early phase so the
    // audio engine can select it once Assets supplies the model list.
    if (configured.rfind("wn", 0) == 0)
        return configured;
    const auto* default_profile = FindWakeWordProfile(CONFIG_KYNANGSO_ROBOT_DEFAULT_WAKE_WORD);
    if (default_profile != nullptr)
        return default_profile->model;
    const auto& installed = WakeWordProfiles();
    return installed.empty() ? "wn9_hilili_tts" : installed.front().model;
}
std::vector<std::pair<std::string, std::string>> RobotController::SupportedWakeWords() const {
    std::vector<std::pair<std::string, std::string>> result;
    const auto& profiles = WakeWordProfiles();
    result.reserve(profiles.size());
    for (const auto& profile : profiles)
        result.emplace_back(profile.model, profile.label);
    return result;
}
bool RobotController::IsSupportedWakeWordModel(const std::string& model) const {
    return IsInstalledWakeWordModel(model);
}
bool RobotController::IsInstalledWakeWordModel(const std::string& model) {
    return FindWakeWordProfile(model) != nullptr;
}
bool RobotController::HasInstalledWakeWordModels() { return !WakeWordProfiles().empty(); }
bool RobotController::ConfigureWakeWordModel(const std::string& model) {
    const auto* profile = FindWakeWordProfile(model);
    if (profile == nullptr)
        return false;
    Settings settings("robot_voice", true);
    settings.SetString("wake_model", profile->model);
    return true;
}
void RobotController::ConfigureWakeWord(bool enabled) {
    {
        Settings settings("robot_voice", true);
        settings.SetBool("wake_enabled", enabled);
    }
    auto& app = Application::GetInstance();
    app.GetAudioService().SetWakeWordAllowed(enabled);
    app.Schedule([enabled] {
        auto& app = Application::GetInstance();
        if (!enabled || app.GetDeviceState() == kDeviceStateIdle)
            app.GetAudioService().EnableWakeWordDetection(enabled);
    });
}
std::string RobotController::ConversationLanguage() const {
    return Settings("robot_voice").GetString("language", "vi");
}
bool RobotController::ConfigureConversationLanguage(const std::string& language) {
    if (language != "vi" && language != "en")
        return false;
    Settings settings("robot_voice", true);
    settings.SetString("language", language);
    return true;
}
WebPromptStatus RobotController::GetWebPromptStatus(uint32_t request_id) {
    return web_chat_.Status(request_id);
}
std::expected<std::string, std::string> RobotController::ConsumeWebPrompt() {
    auto prompt = web_chat_.Consume();
    if (prompt) {
        Application::GetInstance().TextBridgePromptConsumed();
        *prompt = (ConversationLanguage() == "en"
                       ? "Default to English unless the user requests another language.\n"
                       : "Ưu tiên tiếng Việt nếu người dùng không yêu cầu ngôn ngữ khác.\n") +
                  *prompt;
    }
    return prompt;
}

#if CONFIG_KYNANGSO_ROBOT_D1_BLUETOOTH_SUPPORT
void RobotController::CloseBluetoothUi() {
    bluetooth_ui_active_.store(false);
    display_.HideBluetooth();
    secondary_.SetBluetoothStatus("", 0);
    bluetooth_view_key_.clear();
    bluetooth_oled_key_.clear();
}

void RobotController::UpdateBluetoothUi() {
    const auto status = bluetooth_.GetStatus();
    const int64_t now = esp_timer_get_time();
    if (status.operation_id != bluetooth_operation_id_) {
        bluetooth_operation_id_ = status.operation_id;
        bluetooth_started_us_ = now;
        bluetooth_deadline_us_ = now + 120000000;
        bluetooth_finished_us_ = 0;
        bluetooth_error_.clear();
        bluetooth_error_until_us_ = 0;
        bluetooth_selected_ = 0;
        if (status.operation == 2) {
            for (size_t i = 0; i < status.devices.size(); ++i)
                if (status.devices[i].address == status.target_address) {
                    bluetooth_selected_ = i;
                    break;
                }
        }
        bluetooth_view_key_.clear();
        bluetooth_oled_key_.clear();
        bluetooth_ui_active_.store(true);
    }
    if (!bluetooth_ui_active_.load())
        return;
    if (now >= bluetooth_deadline_us_) {
        CloseBluetoothUi();
        return;
    }
    bluetooth_selected_ =
        status.devices.empty() ? 0 : std::min(bluetooth_selected_, status.devices.size() - 1);
    const bool grace = now - bluetooth_started_us_ < 1500000;
    const bool timed_out = now - bluetooth_started_us_ >= 60000000;
    const bool busy = !timed_out && (grace || status.scanning || status.switching ||
                                     (status.operation == 3 && status.connected));
    std::string message;
    int phase = 0;
    if (timed_out &&
        (status.scanning || status.switching || (status.operation == 3 && status.connected))) {
        message = "Thao tác quá thời gian chờ. Hãy thử lại.";
        phase = 3;
    } else if (!status.online) {
        message = "Mất liên lạc với D1 Mini";
        phase = 3;
    } else if (status.operation == 3 && busy) {
        message = "Đang ngắt kết nối loa...";
        phase = 1;
    } else if (status.scanning || (status.operation == 1 && grace)) {
        message = "Đang quét thiết bị...";
        phase = 0;
    } else if (status.switching || (status.operation == 2 && grace)) {
        message = "Đang kết nối: " + status.target;
        phase = 1;
    } else if (status.operation == 1) {
        message = "Tìm thấy " + std::to_string(status.devices.size()) + " loa Bluetooth";
        phase = status.devices.empty() ? 3 : 2;
    } else if (status.operation == 3) {
        message = "Đã ngắt kết nối loa";
        phase = 2;
    } else if (status.connected && (status.target.empty() || status.current == status.target)) {
        message = "Đã kết nối: " + status.current;
        phase = 2;
    } else {
        message = "Không kết nối được loa. Hãy thử lại.";
        phase = 3;
    }
    if ((!busy || !status.online) && !bluetooth_finished_us_) {
        bluetooth_finished_us_ = now;
        if (status.operation != 1)
            bluetooth_deadline_us_ = now + 5000000;
    }
    // OLED feedback is a transient layer; saved mode/text are never changed.
    const bool error_visible = now < bluetooth_error_until_us_;
    if (error_visible) {
        message = bluetooth_error_;
        phase = 3;
    }
    const bool oled_visible =
        error_visible || !bluetooth_finished_us_ || now - bluetooth_finished_us_ < 3500000;
    const std::string oled_key = oled_visible ? message : "";
    if (oled_key != bluetooth_oled_key_) {
        secondary_.SetBluetoothStatus(oled_key, phase);
        bluetooth_oled_key_ = oled_key;
    }
    std::string key = message + "|" + std::to_string(bluetooth_selected_);
    for (const auto& device : status.devices)
        key += "|" + device.address + device.name + std::to_string(device.rssi);
    if (key != bluetooth_view_key_) {
        auto view_status = status;
        if (timed_out) {
            view_status.scanning = false;
            view_status.switching = false;
        }
        display_.ShowBluetooth(view_status, bluetooth_selected_, message);
        bluetooth_view_key_ = std::move(key);
    }
}

bool RobotController::HandleBluetoothButton(int action) {
    if (!bluetooth_ui_active_.load() || !display_.IsBluetoothVisible())
        return false;
    auto life = bluetooth_ui_lifetime_;
    Application::GetInstance().Schedule([this, life, action]() {
        if (!life->alive.load() || !bluetooth_ui_active_.load() || !display_.IsBluetoothVisible())
            return;
        if (action == 2) {
            CloseBluetoothUi();
            return;
        }
        const auto status = bluetooth_.GetStatus();
        if (status.scanning || status.switching)
            return;
        if (status.devices.empty()) {
            if (action == 0) {
                std::string error;
                if (!bluetooth_.Scan(&error)) {
                    bluetooth_error_ = error;
                    bluetooth_error_until_us_ = esp_timer_get_time() + 3500000;
                }
                bluetooth_view_key_.clear();
                UpdateBluetoothUi();
            }
            return;
        }
        bluetooth_selected_ = std::min(bluetooth_selected_, status.devices.size() - 1);
        if (action == 0) {
            std::string error;
            if (!bluetooth_.ConnectByAddress(status.devices[bluetooth_selected_].address, &error)) {
                bluetooth_error_ = error;
                bluetooth_error_until_us_ = esp_timer_get_time() + 3500000;
            }
        } else if (action > 0)
            bluetooth_selected_ = (bluetooth_selected_ + 1) % status.devices.size();
        else
            bluetooth_selected_ =
                (bluetooth_selected_ + status.devices.size() - 1) % status.devices.size();
        bluetooth_deadline_us_ = esp_timer_get_time() + 120000000;
        bluetooth_view_key_.clear();
        UpdateBluetoothUi();
    });
    return true;
}
#else
bool RobotController::HandleBluetoothButton(int action) {
    (void)action;
    return false;
}
#endif

}  // namespace kynangso
