#include "features/traffic_camera/robot_traffic_camera.h"

#include "application.h"
#include "display/lvgl_display/jpg/jpeg_to_image.h"
#include "display/lvgl_display/lvgl_image.h"
#include "display/oled/secondary_display.h"
#include "display/tft/kynangso_robot_display.h"

#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <cJSON.h>
#include <freertos/idf_additions.h>

#include <inttypes.h>
#include <algorithm>
#include <cstring>
#include <memory>

namespace kynangso {
namespace {

constexpr char TAG[] = "RobotTrafficCamera";
constexpr size_t kMaxJpegBytes = 120 * 1024;
constexpr size_t kHttpReadBytes = 2048;
constexpr uint32_t kHttpTimeoutMs = 8000;
constexpr uint32_t kMaxChoices = 10;
constexpr int kSelectionDefaultSeconds = 30;
constexpr char kSnapshotPrefix[] = "https://quantri.kynangso.com/traffic-camera/sessions/";
constexpr char kSnapshotSuffix[] = "/snapshot.jpg";

const char* StringField(const cJSON* root, const char* key, size_t maximum) {
    const auto* item = cJSON_GetObjectItemCaseSensitive(root, key);
    return cJSON_IsString(item) && item->valuestring && item->valuestring[0] &&
                   std::strlen(item->valuestring) <= maximum
               ? item->valuestring
               : nullptr;
}

bool IsBoundedJpeg(const uint8_t* jpeg, size_t size) {
    if (jpeg == nullptr || size < 4 || size > kMaxJpegBytes || jpeg[0] != 0xff || jpeg[1] != 0xd8 ||
        jpeg[size - 2] != 0xff || jpeg[size - 1] != 0xd9)
        return false;
    size_t cursor = 2;
    while (cursor + 4 < size) {
        if (jpeg[cursor++] != 0xff)
            return false;
        while (cursor < size && jpeg[cursor] == 0xff)
            ++cursor;
        if (cursor >= size)
            return false;
        const uint8_t marker = jpeg[cursor++];
        if (marker == 0xda || marker == 0xd9 || cursor + 2 > size)
            return false;
        const size_t length = (jpeg[cursor] << 8) | jpeg[cursor + 1];
        if (length < 2 || length > size - cursor)
            return false;
        if (marker == 0xc0) {
            if (length < 8 || jpeg[cursor + 2] != 8)
                return false;
            const size_t height = (jpeg[cursor + 3] << 8) | jpeg[cursor + 4];
            const size_t width = (jpeg[cursor + 5] << 8) | jpeg[cursor + 6];
            return width > 0 && width <= 240 && height > 0 && height <= 240;
        }
        cursor += length;
    }
    return false;
}

bool IsCameraSnapshotUrl(const std::string& url, const std::string& session_id) {
    if (url.size() > 512 || url.rfind(kSnapshotPrefix, 0) != 0 ||
        url.size() <= sizeof(kSnapshotPrefix) - 1 + sizeof(kSnapshotSuffix) - 1)
        return false;
    const std::string expected = std::string(kSnapshotPrefix) + session_id + kSnapshotSuffix;
    return url == expected && session_id.size() == 16 &&
           std::all_of(session_id.begin(), session_id.end(), [](unsigned char character) {
               return (character >= '0' && character <= '9') ||
                      (character >= 'a' && character <= 'f');
           });
}

}  // namespace

RobotTrafficCamera::RobotTrafficCamera(Application& application, KyNangSoRobotDisplay& display,
                                       SecondaryDisplay& secondary)
    : application_(application), display_(display), secondary_(secondary) {
    const esp_timer_create_args_t timer_args = {
        .callback = &SelectionTimeout,
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "camera_select_timeout",
        .skip_unhandled_events = true,
    };
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &selection_timer_));
}

RobotTrafficCamera::~RobotTrafficCamera() {
    Stop(false);
    while (task_.load() != nullptr)
        vTaskDelay(pdMS_TO_TICKS(20));
    if (selection_timer_ != nullptr) {
        esp_timer_stop(selection_timer_);
        esp_timer_delete(selection_timer_);
        selection_timer_ = nullptr;
    }
}

bool RobotTrafficCamera::HandleCommand(const std::string& payload, std::string* result,
                                       std::string* error) {
    cJSON* root = cJSON_ParseWithLength(payload.data(), payload.size());
    if (root == nullptr) {
        if (error)
            *error = "Lệnh camera không phải JSON hợp lệ.";
        return false;
    }
    const char* type = StringField(root, "type", 48);
    bool accepted = false;
    if (type && std::strcmp(type, "camera.status") == 0) {
        accepted = true;
    } else if (type && std::strcmp(type, "camera.stop") == 0) {
        Stop(false);
        accepted = true;
    } else if (type && std::strcmp(type, "camera.selection.cancel") == 0) {
        const char* selection_id = StringField(root, "selection_id", 32);
        if (selection_id) {
            std::lock_guard<std::mutex> lock(mutex_);
            if (selection_active_ && selection_id_ == selection_id)
                ClearSelection();
            accepted = true;
        }
    } else if (type && std::strcmp(type, "camera.select") == 0) {
        const char* selection_id = StringField(root, "selection_id", 32);
        const auto* items = cJSON_GetObjectItemCaseSensitive(root, "items");
        const auto* timeout = cJSON_GetObjectItemCaseSensitive(root, "timeout_seconds");
        std::vector<Choice> choices;
        if (selection_id && std::strlen(selection_id) == 16 && cJSON_IsArray(items) &&
            cJSON_GetArraySize(items) > 0 && cJSON_GetArraySize(items) <= kMaxChoices) {
            const int count = cJSON_GetArraySize(items);
            choices.reserve(count);
            bool valid = true;
            for (int index = 0; index < count; ++index) {
                const auto* item = cJSON_GetArrayItem(items, index);
                const char* id = StringField(item, "id", 64);
                const char* name = StringField(item, "name", 96);
                const auto* location = cJSON_GetObjectItemCaseSensitive(item, "location");
                if (!id || !name || (location && !cJSON_IsString(location))) {
                    valid = false;
                    break;
                }
                choices.push_back({id, name,
                                   cJSON_IsString(location) && location->valuestring
                                       ? std::string(location->valuestring).substr(0, 112)
                                       : std::string{}});
            }
            if (valid && display_.CanStartTrafficCamera()) {
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    choices_ = std::move(choices);
                    selection_id_ = selection_id;
                    selected_choice_ = 0;
                    selection_active_ = true;
                }
                int seconds =
                    cJSON_IsNumber(timeout) ? timeout->valueint : kSelectionDefaultSeconds;
                seconds = std::clamp(seconds, 5, kSelectionDefaultSeconds);
                esp_timer_stop(selection_timer_);
                esp_timer_start_once(selection_timer_, static_cast<int64_t>(seconds) * 1000000);
                std::vector<std::pair<std::string, std::string>> rows;
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    for (const auto& choice : choices_)
                        rows.emplace_back(choice.name, choice.location);
                }
                application_.Schedule([this, rows = std::move(rows)]() mutable {
                    display_.ShowTrafficCameraSelection(rows, 0);
                });
                accepted = true;
            } else if (error) {
                *error = valid ? "Robot đang bận hiển thị nội dung khác."
                               : "Danh sách camera không hợp lệ.";
            }
        } else if (error) {
            *error = "Lệnh chọn camera thiếu dữ liệu hoặc vượt giới hạn.";
        }
    } else if (type && std::strcmp(type, "camera.start") == 0) {
        const char* title = StringField(root, "title", 128);
        const char* location_value = StringField(root, "location", 128);
        const char* session = StringField(root, "session_id", 32);
        const char* camera = StringField(root, "camera_id", 64);
        const char* url = StringField(root, "snapshot_url", 512);
        const char* token = StringField(root, "snapshot_token", 96);
        const auto* interval = cJSON_GetObjectItemCaseSensitive(root, "interval_seconds");
        const auto* quality = cJSON_GetObjectItemCaseSensitive(root, "quality_high");
        const bool valid_interval = cJSON_IsNumber(interval) &&
                                    interval->valuedouble == interval->valueint &&
                                    interval->valueint >= 3 && interval->valueint <= 30;
        if (title && location_value && session && camera && url && token && valid_interval &&
            cJSON_IsBool(quality) && IsCameraSnapshotUrl(url, session)) {
            if (!display_.CanStartTrafficCamera() && !active_.load() && task_.load() == nullptr) {
                if (error)
                    *error = "Robot đang hiển thị nội dung khác; hãy dừng nội dung đó trước.";
            } else {
                Session requested;
                requested.title = title;
                requested.location = location_value;
                requested.session_id = session;
                requested.camera_id = camera;
                requested.snapshot_url = url;
                requested.snapshot_token = token;
                requested.interval_seconds = static_cast<uint32_t>(interval->valueint);
                requested.quality_high = cJSON_IsTrue(quality);
                bool queued = false;
                bool started = false;
                Session started_session;
                TaskHandle_t task = nullptr;
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    task = task_.load();
                    if (task != nullptr) {
                        pending_session_ = std::move(requested);
                        pending_session_valid_ = true;
                        active_.store(false);
                        notify_backend_on_stop_.store(true);
                        queued = true;
                    } else {
                        session_ = std::move(requested);
                        last_error_.clear();
                        notify_backend_on_stop_.store(false);
                        active_.store(true);
                        const BaseType_t created =
                            xTaskCreateWithCaps(&TaskEntry, "traffic_camera", 6144, this, 2, &task,
                                                MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
                        if (created != pdPASS) {
                            active_.store(false);
                            if (error)
                                *error = "Không đủ bộ nhớ để mở camera.";
                        } else {
                            task_.store(task);
                            started_session = session_;
                            started = true;
                        }
                    }
                }
                if (queued) {
                    ESP_LOGI(TAG, "Camera switch queued until the previous session stops");
                    if (task != nullptr)
                        xTaskNotifyGive(task);
                    application_.Schedule([this]() { display_.SetTrafficCameraActive(false, {}); });
                    accepted = true;
                } else if (started) {
                    ShowSession(started_session);
                    xTaskNotifyGive(task);
                    accepted = true;
                }
            }
        } else if (error) {
            *error = "Lệnh camera thiếu metadata, chu kỳ, token hoặc URL snapshot hợp lệ.";
        }
    } else if (error) {
        *error = "Lệnh camera không được hỗ trợ.";
    }

    cJSON_Delete(root);
    if (accepted && result)
        *result = StatusJson();
    return accepted;
}

bool RobotTrafficCamera::HandleSelectionTap() {
    std::vector<std::pair<std::string, std::string>> rows;
    size_t selected = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!selection_active_ || choices_.empty())
            return false;
        selected_choice_ = (selected_choice_ + 1) % choices_.size();
        selected = selected_choice_;
        for (const auto& choice : choices_)
            rows.emplace_back(choice.name, choice.location);
    }
    application_.Schedule([this, rows = std::move(rows), selected]() mutable {
        display_.ShowTrafficCameraSelection(rows, selected);
    });
    return true;
}

bool RobotTrafficCamera::HandleSelectionConfirm() {
    std::string selection_id;
    std::string camera_id;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!selection_active_ || selected_choice_ >= choices_.size())
            return false;
        selection_id = selection_id_;
        camera_id = choices_[selected_choice_].id;
        selection_active_ = false;
        choices_.clear();
        selection_id_.clear();
    }
    esp_timer_stop(selection_timer_);
    application_.Schedule([this]() { display_.ClearTrafficCameraSelection(); });
    application_.Schedule([this]() {
        if (application_.GetDeviceState() == kDeviceStateSpeaking)
            application_.AbortSpeaking(kAbortReasonNone);
    });
    if (!ReportSelection(selection_id, camera_id, false))
        ESP_LOGW(TAG, "Could not report the selected camera before the picker expired");
    return true;
}

bool RobotTrafficCamera::HandleSelectionCancel() {
    std::string selection_id;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!selection_active_)
            return false;
        selection_id = selection_id_;
        selection_active_ = false;
        choices_.clear();
        selection_id_.clear();
    }
    esp_timer_stop(selection_timer_);
    application_.Schedule([this]() { display_.ClearTrafficCameraSelection(); });
    if (!ReportSelection(selection_id, "", true))
        ESP_LOGW(TAG, "Could not report camera selection cancellation");
    return true;
}

bool RobotTrafficCamera::ReportSelection(const std::string& selection_id,
                                          const std::string& camera_id, bool cancelled) {
    cJSON* request = cJSON_CreateObject();
    if (request == nullptr)
        return false;
    cJSON_AddStringToObject(request, "op", "traffic_camera.selection");
    cJSON_AddStringToObject(request, "selection_id", selection_id.c_str());
    cJSON_AddStringToObject(request, "camera_id", camera_id.c_str());
    cJSON_AddBoolToObject(request, "cancelled", cancelled);
    char* encoded = cJSON_PrintUnformatted(request);
    cJSON_Delete(request);
    if (encoded == nullptr)
        return false;
    std::string response, error;
    const bool ok = application_.RequestService(encoded, &response, &error);
    cJSON_free(encoded);
    if (!ok)
        ESP_LOGW(TAG, "Camera selection report failed: %s", error.c_str());
    return ok;
}

void RobotTrafficCamera::SelectionTimeout(void* context) {
    auto* self = static_cast<RobotTrafficCamera*>(context);
    {
        std::lock_guard<std::mutex> lock(self->mutex_);
        if (!self->selection_active_)
            return;
        self->selection_active_ = false;
        self->choices_.clear();
        self->selection_id_.clear();
    }
    self->application_.Schedule([self]() { self->display_.ClearTrafficCameraSelection(); });
}

void RobotTrafficCamera::ClearSelection() {
    selection_active_ = false;
    choices_.clear();
    selection_id_.clear();
    esp_timer_stop(selection_timer_);
    application_.Schedule([this]() { display_.ClearTrafficCameraSelection(); });
}

void RobotTrafficCamera::Stop(bool notify_backend) {
    bool was_active = false;
    TaskHandle_t task = nullptr;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        was_active = active_.exchange(false);
        pending_session_ = Session{};
        pending_session_valid_ = false;
        if (notify_backend)
            notify_backend_on_stop_.store(true);
        task = task_.load();
        if (selection_active_)
            ClearSelection();
        if (was_active)
            ESP_LOGI(TAG, "Camera stop requested locally");
    }
    if (task != nullptr)
        xTaskNotifyGive(task);
    if (was_active)
        application_.Schedule([this]() { display_.SetTrafficCameraActive(false, {}); });
}

void RobotTrafficCamera::StopFromDisplay() { Stop(true); }

void RobotTrafficCamera::TaskEntry(void* context) {
    auto* self = static_cast<RobotTrafficCamera*>(context);
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    while (true) {
        self->Run();
        Session next_session;
        bool has_next_session = false;
        {
            std::lock_guard<std::mutex> lock(self->mutex_);
            if (self->pending_session_valid_) {
                self->session_ = std::move(self->pending_session_);
                self->pending_session_ = Session{};
                self->pending_session_valid_ = false;
                self->last_error_.clear();
                self->notify_backend_on_stop_.store(false);
                self->active_.store(true);
                next_session = self->session_;
                has_next_session = true;
            } else {
                self->task_.store(nullptr);
            }
        }
        if (!has_next_session)
            break;
        self->ShowSession(next_session);
    }
    vTaskDelete(nullptr);
}

void RobotTrafficCamera::Run() {
    Session session;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        session = session_;
    }
    auto* jpeg =
        static_cast<uint8_t*>(heap_caps_malloc(kMaxJpegBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (jpeg == nullptr) {
        SetLastError("Không đủ PSRAM cho bộ đệm ảnh camera.");
    }

    unsigned failures = 0;
    while (active_.load() && jpeg != nullptr) {
        size_t jpeg_size = 0;
        const TickType_t fetch_started_at = xTaskGetTickCount();
        if (FetchAndPresent(session, jpeg, kMaxJpegBytes, &jpeg_size)) {
            failures = 0;
            const TickType_t period = pdMS_TO_TICKS(session.interval_seconds * 1000);
            const TickType_t elapsed = xTaskGetTickCount() - fetch_started_at;
            const TickType_t delay = elapsed < period ? period - elapsed : 0;
            if (active_.load() && delay > 0)
                ulTaskNotifyTake(pdTRUE, delay);
        } else if (++failures >= 3) {
            SetLastError("Không tải được ảnh camera sau 3 lần thử.");
            notify_backend_on_stop_.store(true);
            break;
        } else if (active_.load()) {
            // Failed snapshots retain a completion-based backoff to avoid hammering
            // the endpoint while the device or camera source is unhealthy.
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1500));
        }
    }
    if (jpeg != nullptr)
        heap_caps_free(jpeg);
    if (active_.exchange(false))
        application_.Schedule([this]() { display_.SetTrafficCameraActive(false, {}); });
    if (notify_backend_on_stop_.exchange(false) && !session.session_id.empty()) {
        cJSON* request = cJSON_CreateObject();
        if (request != nullptr) {
            cJSON_AddStringToObject(request, "op", "traffic_camera.session.stop");
            cJSON_AddStringToObject(request, "session_id", session.session_id.c_str());
            char* encoded = cJSON_PrintUnformatted(request);
            cJSON_Delete(request);
            if (encoded != nullptr) {
                std::string response, error;
                application_.RequestService(encoded, &response, &error);
                cJSON_free(encoded);
            }
        }
    }
}

bool RobotTrafficCamera::FetchAndPresent(const Session& session, uint8_t* jpeg, size_t capacity,
                                         size_t* jpeg_size) {
    if (jpeg == nullptr || jpeg_size == nullptr || capacity < kMaxJpegBytes)
        return false;
    esp_http_client_config_t config = {};
    config.url = session.snapshot_url.c_str();
    config.timeout_ms = kHttpTimeoutMs;
    config.buffer_size = kHttpReadBytes;
    config.buffer_size_tx = 512;
    config.keep_alive_enable = false;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr)
        return false;
    const std::string authorization = "Bearer " + session.snapshot_token;
    esp_http_client_set_header(client, "Authorization", authorization.c_str());
    esp_http_client_set_header(client, "Accept", "image/jpeg");
    esp_err_t error = esp_http_client_open(client, 0);
    int64_t content_length = -1;
    bool chunked_response = false;
    int response_status = 0;
    if (error == ESP_OK) {
        content_length = esp_http_client_fetch_headers(client);
        response_status = esp_http_client_get_status_code(client);
        chunked_response = esp_http_client_is_chunked_response(client);
        const bool valid_length =
            chunked_response
                ? content_length <= static_cast<int64_t>(capacity)
                : content_length >= 4 && content_length <= static_cast<int64_t>(capacity);
        if (response_status != 200 || !valid_length) {
            ESP_LOGW(TAG, "Camera HTTP response rejected: status=%d length=%" PRId64 " chunked=%d",
                     response_status, content_length, chunked_response);
            error = ESP_FAIL;
        }
    } else {
        ESP_LOGW(TAG, "Camera HTTP open failed: %s", esp_err_to_name(error));
    }
    size_t received = 0;
    while (error == ESP_OK && active_.load()) {
        if (chunked_response) {
            if (esp_http_client_is_complete_data_received(client))
                break;
        } else if (received >= static_cast<size_t>(content_length)) {
            break;
        }
        if (received >= capacity) {
            ESP_LOGW(TAG, "Camera JPEG exceeds the %u-byte firmware limit",
                     static_cast<unsigned>(capacity));
            error = ESP_ERR_INVALID_SIZE;
            break;
        }
        const size_t remaining = capacity - received;
        const int count =
            esp_http_client_read(client, reinterpret_cast<char*>(jpeg + received),
                                 static_cast<int>(std::min(remaining, kHttpReadBytes)));
        if (count <= 0) {
            ESP_LOGW(TAG,
                     "Camera HTTP body read failed: count=%d received=%u length=%" PRId64
                     " chunked=%d",
                     count, static_cast<unsigned>(received), content_length, chunked_response);
            error = ESP_FAIL;
            break;
        }
        received += static_cast<size_t>(count);
    }
    if (error == ESP_OK && active_.load() && !chunked_response &&
        received != static_cast<size_t>(content_length)) {
        ESP_LOGW(TAG, "Camera HTTP body was incomplete: received=%u expected=%" PRId64,
                 static_cast<unsigned>(received), content_length);
        error = ESP_FAIL;
    }
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    if (error != ESP_OK || !active_.load())
        return false;
    if (!IsBoundedJpeg(jpeg, received)) {
        const unsigned first = received > 0 ? jpeg[0] : 0;
        const unsigned second = received > 1 ? jpeg[1] : 0;
        const unsigned penultimate = received > 1 ? jpeg[received - 2] : 0;
        const unsigned last = received > 0 ? jpeg[received - 1] : 0;
        ESP_LOGW(TAG, "Camera JPEG validation failed: bytes=%u start=%02x%02x end=%02x%02x",
                 static_cast<unsigned>(received), first, second, penultimate, last);
        return false;
    }

    uint8_t* pixels = nullptr;
    size_t pixel_bytes = 0;
    size_t width = 0;
    size_t height = 0;
    size_t stride = 0;
    const esp_err_t decode =
        jpeg_to_image(jpeg, received, &pixels, &pixel_bytes, &width, &height, &stride);
    if (decode != ESP_OK || pixels == nullptr || width > 240 || height > 240 || pixel_bytes == 0 ||
        !active_.load()) {
        if (pixels != nullptr)
            heap_caps_free(pixels);
        ESP_LOGW(TAG, "Camera snapshot JPEG decode failed");
        return false;
    }
    auto image = std::make_unique<LvglAllocatedImage>(pixels, pixel_bytes, width, height, stride,
                                                      LV_COLOR_FORMAT_RGB565);
    if (!display_.SetLiveTvFrame(std::move(image)))
        return false;
    *jpeg_size = received;
    return true;
}

void RobotTrafficCamera::ShowSession(const Session& session) {
    const std::string display_title = session.title + " · " + session.location;
    const std::string camera_name = session.title;
    const std::string location = session.location;
    const std::string oled_status = std::to_string(session.interval_seconds) + "s | " +
                                    (session.quality_high ? "HD" : "Tiêu chuẩn");
    application_.Schedule([this, display_title, camera_name, location, oled_status]() {
        display_.ClearTrafficCameraSelection();
        display_.SetTrafficCameraActive(true, display_title);
        secondary_.ShowInfo(camera_name.c_str(), location.c_str(), oled_status.c_str(),
                            "Ảnh đang hiện trên TFT", 15000, 6, 120);
    });
}

void RobotTrafficCamera::SetLastError(const char* message) {
    std::lock_guard<std::mutex> lock(mutex_);
    last_error_ = message ? message : "Lỗi camera không xác định.";
    ESP_LOGW(TAG, "%s", last_error_.c_str());
}

std::string RobotTrafficCamera::StatusJson() {
    bool active = false;
    bool worker_running = false;
    std::string camera_id;
    std::string session_id;
    std::string title;
    std::string location;
    std::string last_error;
    uint32_t interval = 0;
    bool quality_high = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        active = active_.load();
        worker_running = task_.load() != nullptr;
        camera_id = session_.camera_id;
        session_id = session_.session_id;
        title = session_.title;
        location = session_.location;
        last_error = last_error_;
        interval = session_.interval_seconds;
        quality_high = session_.quality_high;
    }
    cJSON* value = cJSON_CreateObject();
    if (value == nullptr)
        return "{}";
    cJSON_AddBoolToObject(value, "active", active);
    cJSON_AddBoolToObject(value, "worker_running", worker_running);
    cJSON_AddBoolToObject(value, "visible", active && display_.IsLiveTvVisible());
    cJSON_AddBoolToObject(value, "audio_enabled", false);
    cJSON_AddStringToObject(value, "state",
                            active ? "playing" : (last_error.empty() ? "stopped" : "error"));
    cJSON_AddStringToObject(value, "camera_id", camera_id.c_str());
    cJSON_AddStringToObject(value, "session_id", session_id.c_str());
    cJSON_AddStringToObject(value, "title", title.c_str());
    cJSON_AddStringToObject(value, "location", location.c_str());
    cJSON_AddStringToObject(value, "error", last_error.c_str());
    cJSON_AddNumberToObject(value, "interval_seconds", interval);
    cJSON_AddBoolToObject(value, "quality_high", quality_high);
    char* encoded = cJSON_PrintUnformatted(value);
    std::string response = encoded ? encoded : "{}";
    cJSON_free(encoded);
    cJSON_Delete(value);
    return response;
}

}  // namespace kynangso
