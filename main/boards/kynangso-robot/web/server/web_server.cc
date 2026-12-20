#include "web/server/web_server.h"
#include "core/robot_controller.h"
#include "core/robot_settings.h"
#include "features/bluetooth/bluetooth_service.h"
#include "features/motion/robot_drive.h"
#include "features/storage/sd_storage.h"
#include "sdkconfig.h"
#include "system_info.h"
#include "web/server/sd_web_server.h"
#include "web/server/tv_web_server.h"
#include "web/ui/bluetooth_web_ui.h"
#include "web/ui/robot_time_web_ui.h"
#include "web/ui/web_ui.h"

#include <esp_timer.h>
#include <lwip/sockets.h>

#include <mdns.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include <esp_http_server.h>
#include <esp_log.h>
#include <application.h>
#include <cJSON.h>
#include <wifi_manager.h>

extern "C" {
extern const uint8_t _binary_omggif_js_start[];
extern const uint8_t _binary_omggif_js_end[];
extern const uint8_t _binary_gifenc_js_start[];
extern const uint8_t _binary_gifenc_js_end[];
extern const uint8_t _binary_face_theme_gif_worker_js_start[];
extern const uint8_t _binary_face_theme_gif_worker_js_end[];
}

#define TAG "WEB_SERVER"

static const char* INDEX_HTML = kynangso::web_ui::kIndexHtml;

namespace {

constexpr size_t kMaxLogLineBytes = 384;
constexpr int kMaxPendingLogJobs = 24;

struct WebServerLogState {
    std::atomic<httpd_handle_t> server{nullptr};
    std::atomic<int> client_fd{-1};
    std::atomic<uint32_t> generation{0};
    std::atomic<bool> active{false};
};

std::atomic<int> g_pending_log_jobs{0};

}  // namespace

class WebServerLogStream {
public:
    WebServerLogStream() : state_(std::make_shared<WebServerLogState>()) { instance_.store(this); }

    ~WebServerLogStream() {
        Disable(-1);
        WebServerLogStream* expected = this;
        instance_.compare_exchange_strong(expected, nullptr);
    }

    void SetServer(httpd_handle_t server) { state_->server.store(server); }

    bool Enable(int client_fd) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_->server.load() == nullptr) {
            return false;
        }

        if (!state_->active.load()) {
            previous_vprintf_.store(esp_log_set_vprintf(LogVprintf));
        }
        state_->generation.fetch_add(1);
        state_->client_fd.store(client_fd);
        state_->active.store(true);
        return true;
    }

    void Disable(int client_fd) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!state_->active.load() || (client_fd >= 0 && state_->client_fd.load() != client_fd)) {
            return;
        }

        state_->active.store(false);
        state_->client_fd.store(-1);
        state_->generation.fetch_add(1);
        vprintf_like_t previous = previous_vprintf_.exchange(nullptr);
        if (previous != nullptr) {
            esp_log_set_vprintf(previous);
        }
    }

    esp_err_t HandleWebSocket(httpd_req_t* req) {
        const int client_fd = httpd_req_to_sockfd(req);
        if (req->method == HTTP_GET) {
            // ESP-IDF 6.1 upgrades without invoking this handler. Capture starts
            // only after the client sends an explicit command on the open socket.
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "WebSocket upgrade required");
            return ESP_OK;
        }

        httpd_ws_frame_t frame = {};
        esp_err_t ret = httpd_ws_recv_frame(req, &frame, 0);
        if (ret != ESP_OK) {
            return ret;
        }
        if (frame.len > 128) {
            Disable(client_fd);
            return ESP_ERR_INVALID_SIZE;
        }

        std::unique_ptr<uint8_t[]> payload;
        if (frame.len > 0) {
            payload = std::make_unique<uint8_t[]>(frame.len + 1);
            frame.payload = payload.get();
            ret = httpd_ws_recv_frame(req, &frame, frame.len);
            if (ret != ESP_OK) {
                return ret;
            }
        }

        if (frame.type == HTTPD_WS_TYPE_CLOSE) {
            Disable(client_fd);
            frame.len = 0;
            return httpd_ws_send_frame(req, &frame);
        }
        if (frame.type == HTTPD_WS_TYPE_PING) {
            frame.type = HTTPD_WS_TYPE_PONG;
            return httpd_ws_send_frame(req, &frame);
        }
        if (frame.type == HTTPD_WS_TYPE_TEXT && frame.len == 5 &&
            std::memcmp(frame.payload, "start", 5) == 0) {
            if (req->sess_ctx == nullptr) {
                auto* session = new (std::nothrow) LogSession{this, client_fd};
                if (session == nullptr) {
                    return ESP_ERR_NO_MEM;
                }
                req->sess_ctx = session;
                req->free_ctx = FreeSession;
            }
            if (!Enable(client_fd)) {
                return ESP_FAIL;
            }
            constexpr char kReady[] = "{\"type\":\"log_ready\"}";
            httpd_ws_frame_t ready = {};
            ready.type = HTTPD_WS_TYPE_TEXT;
            ready.payload = reinterpret_cast<uint8_t*>(const_cast<char*>(kReady));
            ready.len = sizeof(kReady) - 1;
            ret = httpd_ws_send_frame(req, &ready);
            if (ret != ESP_OK) {
                Disable(client_fd);
                return ret;
            }
            ESP_LOGI(TAG, "Kenh log WebSocket da ket noi, fd=%d", client_fd);
        }
        return ESP_OK;
    }

private:
    struct LogSession {
        WebServerLogStream* stream;
        int client_fd;
    };

    static void FreeSession(void* ctx) {
        std::unique_ptr<LogSession> session(static_cast<LogSession*>(ctx));
        session->stream->Disable(session->client_fd);
    }

    struct LogJob {
        std::shared_ptr<WebServerLogState> state;
        int client_fd = -1;
        uint32_t generation = 0;
        size_t length = 0;
        char payload[kMaxLogLineBytes] = {};
    };

    static int LogVprintf(const char* format, va_list args) {
        WebServerLogStream* stream = instance_.load();
        if (stream == nullptr) {
            return vprintf(format, args);
        }

        const auto state = stream->state_;
        char line[kMaxLogLineBytes];
        va_list line_args;
        va_copy(line_args, args);
        const int written = vsnprintf(line, sizeof(line), format, line_args);
        va_end(line_args);

        int result = 0;
        vprintf_like_t previous = stream->previous_vprintf_.load();
        if (previous != nullptr) {
            va_list previous_args;
            va_copy(previous_args, args);
            result = previous(format, previous_args);
            va_end(previous_args);
        } else {
            va_list fallback_args;
            va_copy(fallback_args, args);
            result = vprintf(format, fallback_args);
            va_end(fallback_args);
        }

        if (written <= 0 || !state->active.load()) {
            return result;
        }

        stream->Queue(state, line, static_cast<size_t>(written));
        return result;
    }

    void Queue(const std::shared_ptr<WebServerLogState>& state, const char* line, size_t length) {
        int pending = g_pending_log_jobs.load();
        while (pending < kMaxPendingLogJobs &&
               !g_pending_log_jobs.compare_exchange_weak(pending, pending + 1)) {
        }
        if (pending >= kMaxPendingLogJobs) {
            return;
        }

        auto* job = new (std::nothrow) LogJob();
        if (job == nullptr) {
            g_pending_log_jobs.fetch_sub(1);
            return;
        }
        job->state = state;
        job->client_fd = state->client_fd.load();
        job->generation = state->generation.load();
        job->length = std::min(length, kMaxLogLineBytes - 1);
        std::memcpy(job->payload, line, job->length);

        httpd_handle_t server = state->server.load();
        if (server == nullptr || httpd_queue_work(server, SendJob, job) != ESP_OK) {
            delete job;
            g_pending_log_jobs.fetch_sub(1);
        }
    }

    static void SendJob(void* arg) {
        std::unique_ptr<LogJob> job(static_cast<LogJob*>(arg));
        const auto& state = job->state;
        httpd_handle_t server = state->server.load();
        bool sent = false;
        bool current_job = server != nullptr && state->active.load() &&
                           state->client_fd.load() == job->client_fd &&
                           state->generation.load() == job->generation;
        httpd_ws_client_info_t client_info = HTTPD_WS_CLIENT_INVALID;
        if (current_job) {
            client_info = httpd_ws_get_fd_info(server, job->client_fd);
            if (client_info == HTTPD_WS_CLIENT_WEBSOCKET) {
                httpd_ws_frame_t frame = {};
                frame.type = HTTPD_WS_TYPE_TEXT;
                frame.final = true;
                frame.payload = reinterpret_cast<uint8_t*>(job->payload);
                frame.len = job->length;
                sent = httpd_ws_send_frame_async(server, job->client_fd, &frame) == ESP_OK;
            }
        }
        if (!sent && current_job) {
            WebServerLogStream* stream = instance_.load();
            if (stream != nullptr) {
                stream->Disable(job->client_fd);
            }
        }
        g_pending_log_jobs.fetch_sub(1);
    }

    std::shared_ptr<WebServerLogState> state_;
    std::atomic<vprintf_like_t> previous_vprintf_{nullptr};
    std::mutex mutex_;
    static std::atomic<WebServerLogStream*> instance_;
};

std::atomic<WebServerLogStream*> WebServerLogStream::instance_{nullptr};

namespace {

constexpr size_t kMaxJsonBodyBytes = 8192;
constexpr int kMinOledAddress = 0x03;
constexpr int kMaxOledAddress = 0x77;

esp_err_t ReceiveBody(httpd_req_t* req, std::string* body) {
    if (req->content_len == 0) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Request body is required");
        return ESP_ERR_INVALID_SIZE;
    }
    if (req->content_len > kMaxJsonBodyBytes) {
        httpd_resp_send_err(req, HTTPD_413_CONTENT_TOO_LARGE, "Request body too large");
        return ESP_ERR_INVALID_SIZE;
    }

    body->assign(req->content_len, '\0');
    size_t received = 0;
    while (received < req->content_len) {
        int ret = httpd_req_recv(req, body->data() + received, req->content_len - received);
        if (ret <= 0) {
            ESP_LOGE(TAG, "Khong the nhan du body HTTP (%d)", ret);
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                "Failed to receive complete request body");
            return ESP_FAIL;
        }
        received += static_cast<size_t>(ret);
    }
    return ESP_OK;
}

cJSON* ParseBody(httpd_req_t* req) {
    std::string body;
    if (ReceiveBody(req, &body) != ESP_OK) {
        return nullptr;
    }
    cJSON* root = cJSON_ParseWithLength(body.c_str(), body.size());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
    }
    return root;
}

esp_err_t SendJson(httpd_req_t* req, cJSON* response) {
    if (response == nullptr) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to create response");
        return ESP_FAIL;
    }
    char* response_str = cJSON_PrintUnformatted(response);
    cJSON_Delete(response);
    if (response_str == nullptr) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to serialize response");
        return ESP_FAIL;
    }
    httpd_resp_set_type(req, "application/json");
    esp_err_t ret = httpd_resp_send(req, response_str, HTTPD_RESP_USE_STRLEN);
    cJSON_free(response_str);
    return ret;
}

bool GetInteger(const cJSON* object, const char* name, int min_value, int max_value, int* value,
                bool required = true) {
    const cJSON* item = cJSON_GetObjectItem(object, name);
    if (item == nullptr) {
        return !required;
    }
    if (!cJSON_IsNumber(item) || !std::isfinite(item->valuedouble) ||
        std::floor(item->valuedouble) != item->valuedouble || item->valuedouble < min_value ||
        item->valuedouble > max_value) {
        return false;
    }
    *value = static_cast<int>(item->valuedouble);
    return true;
}

bool GetString(const cJSON* object, const char* name, char* value, size_t value_size,
               bool required = true) {
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (item == nullptr) {
        return !required;
    }
    if (!cJSON_IsString(item) || item->valuestring == nullptr ||
        std::strlen(item->valuestring) >= value_size) {
        return false;
    }
    std::snprintf(value, value_size, "%s", item->valuestring);
    return true;
}

bool ParseMediaMetadata(const cJSON* root, MediaPlaybackMetadata* metadata) {
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(root, "metadata");
    if (item == nullptr) {
        return true;
    }
    if (!cJSON_IsObject(item)) {
        return false;
    }
    char title[193] = {};
    char artist[129] = {};
    char album[129] = {};
    char station[129] = {};
    char genre[97] = {};
    char country[65] = {};
    char codec[33] = {};
    char frequency[65] = {};
    if (!GetString(item, "title", title, sizeof(title), false) ||
        !GetString(item, "artist", artist, sizeof(artist), false) ||
        !GetString(item, "album", album, sizeof(album), false) ||
        !GetString(item, "station", station, sizeof(station), false) ||
        !GetString(item, "genre", genre, sizeof(genre), false) ||
        !GetString(item, "country", country, sizeof(country), false) ||
        !GetString(item, "codec", codec, sizeof(codec), false) ||
        !GetString(item, "frequency", frequency, sizeof(frequency), false)) {
        return false;
    }
    metadata->title = title;
    metadata->artist = artist;
    metadata->album = album;
    metadata->station = station;
    metadata->genre = genre;
    metadata->country = country;
    metadata->codec = codec;
    metadata->frequency = frequency;
    const cJSON* bitrate = cJSON_GetObjectItemCaseSensitive(item, "bitrate_kbps");
    if (bitrate != nullptr) {
        if (!cJSON_IsNumber(bitrate) || !std::isfinite(bitrate->valuedouble) ||
            std::floor(bitrate->valuedouble) != bitrate->valuedouble || bitrate->valuedouble < 0 ||
            bitrate->valuedouble > 10000) {
            return false;
        }
        metadata->bitrate_kbps = static_cast<uint32_t>(bitrate->valuedouble);
    }
    const cJSON* duration = cJSON_GetObjectItemCaseSensitive(item, "duration_ms");
    if (duration != nullptr) {
        if (!cJSON_IsNumber(duration) || !std::isfinite(duration->valuedouble) ||
            std::floor(duration->valuedouble) != duration->valuedouble ||
            duration->valuedouble < 0 ||
            duration->valuedouble > std::numeric_limits<uint32_t>::max()) {
            return false;
        }
        metadata->duration_ms = static_cast<uint32_t>(duration->valuedouble);
    }
    return true;
}

bool ParseSubtitles(const cJSON* root, std::vector<NotifySubtitle>* subtitles) {
    const cJSON* list = cJSON_GetObjectItemCaseSensitive(root, "subtitles");
    if (list == nullptr) {
        return true;
    }
    if (!cJSON_IsArray(list) || cJSON_GetArraySize(list) > 48) {
        return false;
    }
    const cJSON* item = nullptr;
    cJSON_ArrayForEach (item, list) {
        const cJSON* start = cJSON_GetObjectItemCaseSensitive(item, "start_ms");
        char text[97] = {};
        if (!cJSON_IsObject(item) || !cJSON_IsNumber(start) || !std::isfinite(start->valuedouble) ||
            std::floor(start->valuedouble) != start->valuedouble || start->valuedouble < 0 ||
            start->valuedouble > std::numeric_limits<uint32_t>::max() ||
            !GetString(item, "text", text, sizeof(text))) {
            return false;
        }
        subtitles->push_back({static_cast<uint32_t>(start->valuedouble), std::string(text)});
    }
    return true;
}

bool ParseOledAddress(const cJSON* item, int* address) {
    if (item == nullptr || !cJSON_IsString(item) || item->valuestring == nullptr ||
        item->valuestring[0] == '\0' || std::strlen(item->valuestring) > 2) {
        return false;
    }
    char* end = nullptr;
    long parsed = std::strtol(item->valuestring, &end, 16);
    if (end == item->valuestring || *end != '\0' || parsed < kMinOledAddress ||
        parsed > kMaxOledAddress) {
        return false;
    }
    *address = static_cast<int>(parsed);
    return true;
}

WebServer* GetServer(httpd_req_t* req) { return static_cast<WebServer*>(req->user_ctx); }

}  // namespace

WebServer::WebServer(kynangso::RobotController& controller, kynangso::RobotTvController& tv,
                     TouchHandler touch_handler, std::function<void(bool)> joystick_power)
    : server_(nullptr),
      controller_(controller),
      touch_handler_(std::move(touch_handler)),
      joystick_power_(std::move(joystick_power)),
      log_stream_(std::make_unique<WebServerLogStream>()),
      sd_web_(std::make_unique<kynangso::SdWebServer>(controller.Storage())),
      tv_web_(std::make_unique<kynangso::TvWebServer>(tv)) {
    for (char c : SystemInfo::GetMacAddress()) {
        if (c != ':')
            device_id_.push_back(c);
    }
    if (device_id_.size() == 12)
        local_hostname_ = "kynangso-" + device_id_;
}

WebServer::~WebServer() { Stop(); }

bool WebServer::ShowSdPhoto(const std::string& path, uint32_t duration_ms, std::string& error) {
    sd_web_->StopSlideshow();
    auto result = sd_web_->ShowPhoto(path, duration_ms);
    error = result.message;
    return static_cast<bool>(result);
}

bool WebServer::StartSdSlideshow(const std::string& album, uint32_t interval_ms, size_t max_photos,
                                 std::string& error) {
    auto result = sd_web_->StartRandomSlideshow(album, interval_ms, max_photos);
    error = result.message;
    return static_cast<bool>(result);
}

void WebServer::StopSdSlideshow() { sd_web_->StopSlideshow(); }

esp_err_t WebServer::TimePageHandler(httpd_req_t* req) {
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, kRobotTimePage, HTTPD_RESP_USE_STRLEN);
}

esp_err_t WebServer::TimeApiHandler(httpd_req_t* req) {
    cJSON* command = req->method == HTTP_GET ? cJSON_CreateObject() : ParseBody(req);
    if (!command)
        return ESP_FAIL;
    if (req->method == HTTP_GET)
        cJSON_AddStringToObject(command, "op", "status");
    const auto* op = cJSON_GetObjectItemCaseSensitive(command, "op");
    if (cJSON_IsString(op) && std::strcmp(op->valuestring, "daily_briefing") == 0) {
        cJSON_Delete(command);
        httpd_resp_set_hdr(req, "Cache-Control", "no-store");
        return SendJson(req, GetServer(req)->controller_.DailyBriefing());
    }
    auto& controller = GetServer(req)->controller_;
    const bool arrival = cJSON_IsString(op) && std::strncmp(op->valuestring, "arrival_", 8) == 0;
    auto result =
        arrival ? controller.ArrivalPlan(command) : controller.TimeService().Command(command);
    cJSON_Delete(command);
    httpd_resp_set_type(req, "application/json; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, result.c_str(), result.size());
}

bool WebServer::Start(int port) {
    if (port < 1 || port > 65535 || server_ != nullptr) {
        ESP_LOGE(TAG, "Cong HTTP khong hop le hoac server da chay: %d", port);
        return false;
    }

    httpd_uri_t uris[] = {
        {"/bluetooth", HTTP_GET, BluetoothPageHandler, this},
        {"/api/bluetooth/status", HTTP_GET, ApiBluetoothStatusHandler, this},
        {"/api/bluetooth/devices", HTTP_GET, ApiBluetoothStatusHandler, this},
        {"/api/bluetooth/scan", HTTP_POST, ApiBluetoothScanHandler, this},
        {"/api/bluetooth/connect", HTTP_POST, ApiBluetoothConnectHandler, this},
        {"/api/bluetooth/disconnect", HTTP_POST, ApiBluetoothDisconnectHandler, this},
        {"/time", HTTP_GET, TimePageHandler, this},
        {"/api/time", HTTP_GET, TimeApiHandler, this},
        {"/api/time", HTTP_POST, TimeApiHandler, this},
        {"/", HTTP_GET, RootHandler, this},
        {"/api/logs", HTTP_GET, LogWebSocketHandler, this, true, true},
#if CONFIG_HTTPD_WS_PRE_HANDSHAKE_CB_SUPPORT
        {"/api/joystick/stream", HTTP_GET, JoystickWebSocketHandler, this, true, false, nullptr,
         CheckJoystickOrigin},
#endif
        {"/api/diagnostics", HTTP_GET, ApiDiagnosticsHandler, this},
        {"/api/diagnostics", HTTP_POST, ApiDiagnosticsHandler, this},
        {"/api/notify", HTTP_POST, ApiNotifyHandler, this},
        {"/api/notify/stop", HTTP_POST, ApiNotifyStopHandler, this},
        {"/api/media/play", HTTP_POST, ApiMediaPlayHandler, this},
        {"/api/media/stop", HTTP_POST, ApiMediaStopHandler, this},
        {"/api/radio/start", HTTP_POST, ApiRadioStartHandler, this},
        {"/api/radio/stop", HTTP_POST, ApiRadioStopHandler, this},
        {"/api/radio/status", HTTP_GET, ApiRadioStatusHandler, this},
        {"/api/prompt", HTTP_POST, ApiPromptHandler, this},
        {"/api/prompt_status", HTTP_GET, ApiPromptStatusHandler, this},
        {"/api/touch", HTTP_POST, ApiTouchHandler, this},
        {"/api/move", HTTP_POST, ApiMoveHandler, this},
        {"/api/joystick", HTTP_POST, ApiJoystickHandler, this},
        {"/api/stop", HTTP_POST, ApiStopHandler, this},
        {"/api/routine", HTTP_POST, ApiRoutineHandler, this},
        {"/api/motion_status", HTTP_GET, ApiMotionStatusHandler, this},
        {"/api/extensions", HTTP_GET, ApiExtensionsHandler, this},
        {"/api/extensions", HTTP_POST, ApiExtensionsHandler, this},
        {"/api/config", HTTP_POST, ApiConfigHandler, this},
        {"/api/config", HTTP_GET, ApiConfigHandler, this},
        {"/api/distance", HTTP_GET, ApiDistanceHandler, this},
        {"/api/distance", HTTP_POST, ApiDistanceHandler, this},
        {"/api/oled_config", HTTP_POST, ApiOledConfigHandler, this},
        {"/api/oled_config", HTTP_GET, ApiOledConfigHandler, this},
        {"/api/oled_test", HTTP_POST, ApiOledTestHandler, this},
        {"/api/oled_message", HTTP_POST, ApiOledMessageHandler, this},
        {"/api/oled_clear", HTTP_POST, ApiOledClearHandler, this},
        {"/api/status", HTTP_GET, ApiStatusHandler, this},
        {"/api/tft_config", HTTP_GET, ApiTftConfigHandler, this},
        {"/api/tft_config", HTTP_POST, ApiTftConfigHandler, this},
        {"/api/face_config", HTTP_GET, ApiFaceConfigHandler, this},
        {"/api/edison", HTTP_GET, EdisonHandler, this},
        {"/api/edison", HTTP_POST, EdisonHandler, this},
        {"/api/face_themes", HTTP_GET, ApiFaceThemesHandler, this},
        {"/api/face_themes", HTTP_POST, ApiFaceThemesHandler, this},
        {"/api/face_themes/normalizer.js", HTTP_GET, ApiFaceThemeNormalizerHandler, this},
        {"/api/face_config", HTTP_POST, ApiFaceConfigHandler, this},
        {"/api/info_shuttle", HTTP_GET, ApiInfoShuttleHandler, this},
        {"/api/info_shuttle", HTTP_POST, ApiInfoShuttleHandler, this},
        {"/api/wait_screen_packs", HTTP_GET, ApiWaitScreenPacksHandler, this},
        {"/api/wait_screen_packs", HTTP_POST, ApiWaitScreenPacksHandler, this},
        {"/api/face/preview", HTTP_POST, ApiFacePreviewHandler, this},
        {"/api/emotion/preview", HTTP_POST, ApiEmotionPreviewHandler, this},
        {"/api/boot_config", HTTP_GET, ApiBootConfigHandler, this},
        {"/api/boot_config", HTTP_POST, ApiBootConfigHandler, this},
        {"/api/qr_config", HTTP_GET, ApiQrConfigHandler, this},
        {"/api/qr_config", HTTP_POST, ApiQrConfigHandler, this},
        {"/api/qr/show", HTTP_POST, ApiQrShowHandler, this},
        {"/api/volume", HTTP_GET, ApiVolumeHandler, this},
        {"/api/volume", HTTP_POST, ApiVolumeHandler, this},
    };

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = port;
    config.lru_purge_enable = true;
    // Reserve descriptors for MQTT/UDP, WSS and the two TV tracks. A page
    // refresh or a second controller must not exhaust the device socket pool.
    config.max_open_sockets = 4;
    config.max_uri_handlers = sizeof(uris) / sizeof(uris[0]) +
                              kynangso::SdWebServer::kHandlerCount +
                              kynangso::TvWebServer::kHandlerCount;
    config.max_uri_len = 1024;

    esp_err_t ret = httpd_start(&server_, &config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Khong the khoi dong HTTP server: %s", esp_err_to_name(ret));
        return false;
    }
    log_stream_->SetServer(server_);

    for (auto& uri : uris) {
        ret = httpd_register_uri_handler(server_, &uri);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Khong the dang ky URI %s: %s", uri.uri, esp_err_to_name(ret));
            Stop();
            return false;
        }
    }

    if (sd_web_->Register(server_) != ESP_OK || tv_web_->Register(server_) != ESP_OK) {
        ESP_LOGE(TAG, "Khong the dang ky web microSD");
        Stop();
        return false;
    }
    if (!local_hostname_.empty()) {
        esp_err_t mdns_result = mdns_init();
        if (mdns_result == ESP_OK) {
            mdns_result = mdns_hostname_set(local_hostname_.c_str());
            if (mdns_result == ESP_OK)
                mdns_result =
                    mdns_service_add("KyNangSo Robot", "_kynangso", "_tcp", port, nullptr, 0);
            if (mdns_result == ESP_OK)
                mdns_active_ = true;
            else
                mdns_free();
        }
        if (mdns_active_)
            ESP_LOGI(TAG, "Dashboard: http://%s.local:%d", local_hostname_.c_str(), port);
        else
            ESP_LOGW(TAG, "Khong mo duoc mDNS: %s", esp_err_to_name(mdns_result));
    }
    ESP_LOGW(TAG, "HTTP server cong %d khong co xac thuc; chi nen dung trong mang tin cay", port);
    ESP_LOGI(TAG, "HTTP server da khoi dong tren cong %d", port);
    return true;
}

void WebServer::Stop() {
    if (mdns_active_.exchange(false))
        mdns_free();
    if (tv_web_)
        tv_web_->Stop();
    if (sd_web_)
        sd_web_->StopSlideshow();
    if (server_) {
        sd_web_->StopTransfers();
        log_stream_->Disable(-1);
        httpd_stop(server_);
        log_stream_->SetServer(nullptr);
        server_ = nullptr;
        ESP_LOGI(TAG, "HTTP server da dung");
    }
}

esp_err_t WebServer::EdisonHandler(httpd_req_t* req) {
    auto& edison = GetServer(req)->controller_.Edison();
    if (req->method == HTTP_POST) {
        std::unique_ptr<cJSON, decltype(&cJSON_Delete)> body(ParseBody(req), cJSON_Delete);
        if (!body)
            return ESP_FAIL;
        const auto* enabled = cJSON_GetObjectItemCaseSensitive(body.get(), "enabled");
        const auto* warm = cJSON_GetObjectItemCaseSensitive(body.get(), "warm_enabled");
        const auto* cool = cJSON_GetObjectItemCaseSensitive(body.get(), "cool_enabled");
        const auto* mode = cJSON_GetObjectItemCaseSensitive(body.get(), "mode");
        if (mode) {
            if (!cJSON_IsString(mode) || !mode->valuestring || enabled || warm || cool)
                return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Chỉ gửi một chế độ đèn.");
            const std::string_view value(mode->valuestring);
            if (value != "police" && value != "burst" && value != "hazard" && value != "music" &&
                value != "night" && value != "beacon" && value != "auto" && value != "strobe" &&
                value != "double" && value != "triple" && value != "sweep" && value != "find" &&
                value != "duet")
                return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Chế độ đèn không hợp lệ.");
            if (!edison.SetMode(value))
                return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                           "Hãy bật công tắc tổng trước.");
        } else {
            if ((!enabled && !warm && !cool) || (enabled && !cJSON_IsBool(enabled)) ||
                (warm && !cJSON_IsBool(warm)) || (cool && !cJSON_IsBool(cool)))
                return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid LED setting");
            if (enabled && !edison.Enable(cJSON_IsTrue(enabled)))
                return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "LED unavailable");
            if (warm)
                edison.SetChannelEnabled(true, cJSON_IsTrue(warm));
            if (cool)
                edison.SetChannelEnabled(false, cJSON_IsTrue(cool));
        }
    }
    auto* response = cJSON_CreateObject();
    if (response) {
        const auto config = edison.GetConfig();
        cJSON_AddBoolToObject(response, "enabled", config.enabled);
        cJSON_AddBoolToObject(response, "warm_enabled", config.warm_enabled);
        cJSON_AddBoolToObject(response, "cool_enabled", config.cool_enabled);
    }
    return SendJson(req, response);
}

esp_err_t WebServer::RootHandler(httpd_req_t* req) {
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, INDEX_HTML, HTTPD_RESP_USE_STRLEN);
}

esp_err_t WebServer::ApiVolumeHandler(httpd_req_t* req) {
    auto& controller = GetServer(req)->controller_;
    int volume = controller.GetVolume();
    if (req->method == HTTP_POST) {
        cJSON* root = ParseBody(req);
        if (!root)
            return ESP_FAIL;
        bool valid = GetInteger(root, "volume", 0, 100, &volume);
        cJSON_Delete(root);
        if (!valid || !controller.SetVolume(volume)) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Volume must be 0..100");
            return ESP_FAIL;
        }
    }
    cJSON* response = cJSON_CreateObject();
    if (response)
        cJSON_AddNumberToObject(response, "volume", volume);
    return SendJson(req, response);
}

esp_err_t WebServer::BluetoothPageHandler(httpd_req_t* req) {
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, kynangso::web_ui::kBluetoothHtml, HTTPD_RESP_USE_STRLEN);
}

esp_err_t WebServer::ApiBluetoothStatusHandler(httpd_req_t* req) {
    const auto status = GetServer(req)->controller_.Bluetooth().GetStatus();
    cJSON* response = cJSON_CreateObject();
    if (response == nullptr)
        return SendJson(req, response);
    cJSON_AddBoolToObject(response, "enabled", status.enabled);
#if CONFIG_KYNANGSO_ROBOT_D1_BLUETOOTH_SUPPORT
    cJSON_AddBoolToObject(response, "bluetooth_supported", true);
#else
    cJSON_AddBoolToObject(response, "bluetooth_supported", false);
#endif
    cJSON_AddBoolToObject(response, "online", status.online);
    cJSON_AddBoolToObject(response, "connected", status.connected);
    cJSON_AddBoolToObject(response, "streaming", status.streaming);
    cJSON_AddBoolToObject(response, "scanning", status.scanning);
    cJSON_AddBoolToObject(response, "switching", status.switching);
    cJSON_AddStringToObject(response, "current", status.current.c_str());
    cJSON_AddStringToObject(response, "target", status.target.c_str());
    cJSON_AddStringToObject(response, "message", status.message.c_str());
    cJSON* devices = cJSON_AddArrayToObject(response, "devices");
    if (devices != nullptr) {
        for (const auto& device : status.devices) {
            cJSON* item = cJSON_CreateObject();
            if (item == nullptr)
                continue;
            cJSON_AddStringToObject(item, "name", device.name.c_str());
            cJSON_AddStringToObject(item, "address", device.address.c_str());
            cJSON_AddNumberToObject(item, "rssi", device.rssi);
            if (!cJSON_AddItemToArray(devices, item))
                cJSON_Delete(item);
        }
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiBluetoothScanHandler(httpd_req_t* req) {
    std::string error;
    if (!GetServer(req)->controller_.Bluetooth().Scan(&error)) {
        httpd_resp_set_status(req, "503 Service Unavailable");
        auto* response = cJSON_CreateObject();
        if (response == nullptr)
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                       "Robot không đủ bộ nhớ để xử lý yêu cầu.");
        cJSON_AddBoolToObject(response, "ok", false);
        cJSON_AddStringToObject(response, "error", error.c_str());
        return SendJson(req, response);
    }
    auto* response = cJSON_CreateObject();
    if (response == nullptr)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                   "Robot không đủ bộ nhớ để xử lý yêu cầu.");
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddStringToObject(response, "message", "Đã gửi lệnh quét loa Bluetooth.");
    return SendJson(req, response);
}

esp_err_t WebServer::ApiBluetoothConnectHandler(httpd_req_t* req) {
    cJSON* root = ParseBody(req);
    if (root == nullptr)
        return ESP_FAIL;
    char address[18] = {};
    const bool valid =
        GetString(root, "address", address, sizeof(address)) && std::strlen(address) == 17;
    cJSON_Delete(root);
    if (!valid)
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Vui lòng chọn địa chỉ loa hợp lệ.");
    std::string error;
    if (!GetServer(req)->controller_.Bluetooth().ConnectByAddress(address, &error)) {
        httpd_resp_set_status(req, "409 Conflict");
        auto* response = cJSON_CreateObject();
        if (response == nullptr)
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                       "Robot không đủ bộ nhớ để xử lý yêu cầu.");
        cJSON_AddBoolToObject(response, "ok", false);
        cJSON_AddStringToObject(response, "error", error.c_str());
        return SendJson(req, response);
    }
    auto* response = cJSON_CreateObject();
    if (response == nullptr)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                   "Robot không đủ bộ nhớ để xử lý yêu cầu.");
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddStringToObject(response, "message", "Đã gửi lệnh chuyển loa.");
    return SendJson(req, response);
}

esp_err_t WebServer::ApiBluetoothDisconnectHandler(httpd_req_t* req) {
    std::string error;
    if (!GetServer(req)->controller_.Bluetooth().Disconnect(&error)) {
        httpd_resp_set_status(req, "503 Service Unavailable");
        auto* response = cJSON_CreateObject();
        if (response == nullptr)
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                       "Robot không đủ bộ nhớ để xử lý yêu cầu.");
        cJSON_AddBoolToObject(response, "ok", false);
        cJSON_AddStringToObject(response, "error", error.c_str());
        return SendJson(req, response);
    }
    auto* response = cJSON_CreateObject();
    if (response == nullptr)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                   "Robot không đủ bộ nhớ để xử lý yêu cầu.");
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddStringToObject(response, "message", "Đã gửi lệnh ngắt loa.");
    return SendJson(req, response);
}

esp_err_t WebServer::LogWebSocketHandler(httpd_req_t* req) {
    WebServer* server = GetServer(req);
    if (server == nullptr || server->log_stream_ == nullptr) {
        return ESP_FAIL;
    }
    return server->log_stream_->HandleWebSocket(req);
}

esp_err_t WebServer::ApiDiagnosticsHandler(httpd_req_t* req) {
    auto& controller = GetServer(req)->controller_;
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    if (req->method == HTTP_POST) {
        auto* root = ParseBody(req);
        if (root == nullptr)
            return ESP_FAIL;
        const cJSON* enabled = cJSON_GetObjectItemCaseSensitive(root, "enabled");
        const bool valid = cJSON_IsBool(enabled);
        const bool value = cJSON_IsTrue(enabled);
        cJSON_Delete(root);
        if (!valid) {
            return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "enabled must be a boolean");
        }
        if (!controller.ConfigureOfflineDiagnostics(value)) {
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                       "Cannot save diagnostics setting");
        }
    }

    const auto storage = controller.Storage().GetStatus();
    auto* response = cJSON_CreateObject();
    if (response == nullptr)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                   "Cannot create diagnostics status");
    cJSON_AddBoolToObject(response, "enabled", controller.OfflineDiagnosticsEnabled());
    cJSON_AddStringToObject(response, "sd_state", storage.state.c_str());
    cJSON_AddNumberToObject(response, "dropped", controller.Storage().DiagnosticDroppedCount());
    cJSON_AddStringToObject(response, "path", "/robot/logs/system.jsonl");
    cJSON_AddNumberToObject(response, "file_limit_bytes",
                            kynangso::SdStorage::kDiagnosticFileLimitBytes);
    return SendJson(req, response);
}

esp_err_t WebServer::ApiQrConfigHandler(httpd_req_t* req) {
    auto& controller = static_cast<WebServer*>(req->user_ctx)->controller_;
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    if (req->method == HTTP_GET) {
        const auto config = controller.GetQrConfig();
        auto* json = cJSON_CreateObject();
        cJSON_AddStringToObject(json, "payload", config.payload);
        cJSON_AddStringToObject(json, "caption", config.caption);
        cJSON_AddBoolToObject(json, "valid", config.valid);
        cJSON_AddStringToObject(json, "source", config.payload[0] ? "custom" : "default_bitmap");
        return SendJson(req, json);
    }
    auto* root = ParseBody(req);
    if (root == nullptr)
        return ESP_FAIL;
    kynangso::QrConfig config;
    const bool valid = GetString(root, "payload", config.payload, sizeof(config.payload)) &&
                       GetString(root, "caption", config.caption, sizeof(config.caption), false) &&
                       kynangso::RobotQrCode::ValidateConfig(config);
    cJSON_Delete(root);
    if (!valid) {
        return httpd_resp_send_err(
            req, HTTPD_400_BAD_REQUEST,
            "QR payload max 256 UTF-8 bytes; caption max 96; no control characters");
    }
    if (!controller.ConfigureQr(config)) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Cannot save QR config");
    }
    auto* json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "result",
                            "QR config saved; scan and verify recipient before use");
    return SendJson(req, json);
}

esp_err_t WebServer::ApiQrShowHandler(httpd_req_t* req) {
    auto* root = ParseBody(req);
    if (root == nullptr)
        return ESP_FAIL;
    char type[12] = "payment";
    kynangso::QrConfig config;
    int duration = 30000;
    const bool valid = GetString(root, "type", type, sizeof(type), false) &&
                       GetInteger(root, "duration_ms", 5000, 120000, &duration, false) &&
                       GetString(root, "payload", config.payload, sizeof(config.payload), false) &&
                       GetString(root, "caption", config.caption, sizeof(config.caption), false) &&
                       kynangso::RobotQrCode::ValidateConfig(config);
    cJSON_Delete(root);
    if (!valid)
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid QR request");
    auto& controller = static_cast<WebServer*>(req->user_ctx)->controller_;
    bool scheduled = false;
    if (std::strcmp(type, "payment") == 0)
        scheduled = controller.ShowPaymentQr(duration);
    else if (std::strcmp(type, "ip") == 0)
        scheduled = controller.ShowIpQr(duration);
    else if (std::strcmp(type, "custom") == 0)
        scheduled = controller.ShowQr(config.payload, config.caption, duration);
    else
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Unknown QR type");
    if (!scheduled) {
        httpd_resp_set_status(req, "409 Conflict");
        auto* json = cJSON_CreateObject();
        cJSON_AddStringToObject(json, "error",
                                "Cannot show QR; check payload, stored config and Wi-Fi");
        return SendJson(req, json);
    }
    auto* json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "result", "QR display scheduled");
    return SendJson(req, json);
}

esp_err_t WebServer::ApiNotifyHandler(httpd_req_t* req) {
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return ESP_FAIL;
    }

    char audio_url[768] = {};
    bool valid = GetString(root, "audio_url", audio_url, sizeof(audio_url));
    valid = valid && (std::strncmp(audio_url, "http://", 7) == 0 ||
                      std::strncmp(audio_url, "https://", 8) == 0);

    std::vector<NotifySubtitle> subtitles;
    const cJSON* subtitles_json = cJSON_GetObjectItemCaseSensitive(root, "subtitles");
    if (valid && subtitles_json != nullptr) {
        if (!cJSON_IsArray(subtitles_json) || cJSON_GetArraySize(subtitles_json) > 32) {
            valid = false;
        } else {
            const cJSON* item = nullptr;
            cJSON_ArrayForEach (item, subtitles_json) {
                int start_ms = 0;
                char text[256] = {};
                if (!cJSON_IsObject(item) ||
                    !GetInteger(item, "start_ms", 0, std::numeric_limits<int>::max(), &start_ms) ||
                    !GetString(item, "text", text, sizeof(text))) {
                    valid = false;
                    break;
                }
                subtitles.push_back(
                    NotifySubtitle{static_cast<uint32_t>(start_ms), std::string(text)});
            }
        }
    }

    cJSON_Delete(root);
    if (!valid) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid notify payload");
        return ESP_FAIL;
    }

    Application::GetInstance().RequestNotification(std::string(audio_url), std::move(subtitles));
    httpd_resp_set_status(req, "202 Accepted");
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "status", "queued");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiNotifyStopHandler(httpd_req_t* req) {
    Application::GetInstance().RequestStopNotification();
    httpd_resp_set_status(req, "202 Accepted");
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "status", "stopping");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiMediaPlayHandler(httpd_req_t* req) {
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return ESP_FAIL;
    }
    char audio_url[768] = {};
    bool valid =
        GetString(root, "audio_url", audio_url, sizeof(audio_url)) &&
        (std::strncmp(audio_url, "http://", 7) == 0 || std::strncmp(audio_url, "https://", 8) == 0);
    MediaPlaybackMetadata metadata;
    std::vector<NotifySubtitle> subtitles;
    valid = valid && ParseMediaMetadata(root, &metadata) && ParseSubtitles(root, &subtitles);
    cJSON_Delete(root);
    if (!valid) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid media payload");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Media request title=%s artist=%s timed_lyrics=%u", metadata.title.c_str(),
             metadata.artist.c_str(), static_cast<unsigned>(subtitles.size()));
    Application::GetInstance().RequestMedia(std::string(audio_url), std::move(metadata),
                                            std::move(subtitles));
    httpd_resp_set_status(req, "202 Accepted");
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "status", "queued");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiMediaStopHandler(httpd_req_t* req) {
    Application::GetInstance().RequestStopMedia();
    httpd_resp_set_status(req, "202 Accepted");
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "status", "stopping");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiRadioStartHandler(httpd_req_t* req) {
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return ESP_FAIL;
    }

    char audio_url[768] = {};
    bool valid = GetString(root, "audio_url", audio_url, sizeof(audio_url));
    valid = valid && (std::strncmp(audio_url, "http://", 7) == 0 ||
                      std::strncmp(audio_url, "https://", 8) == 0);
    MediaPlaybackMetadata metadata;
    valid = valid && ParseMediaMetadata(root, &metadata);
    cJSON_Delete(root);
    if (!valid) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid radio payload");
        return ESP_FAIL;
    }

    Application::GetInstance().RequestRadio(std::string(audio_url), std::move(metadata));
    httpd_resp_set_status(req, "202 Accepted");
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "status", "queued");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiRadioStopHandler(httpd_req_t* req) {
    Application::GetInstance().RequestStopRadio();
    httpd_resp_set_status(req, "202 Accepted");
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "status", "stopping");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiRadioStatusHandler(httpd_req_t* req) {
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        const bool active = Application::GetInstance().IsRadioActive();
        cJSON_AddBoolToObject(response, "active", active);
        cJSON_AddStringToObject(response, "state", active ? "radio" : "idle");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiPromptHandler(httpd_req_t* req) {
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return ESP_FAIL;
    }
    const char* op = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, "op"));
    if (op && std::strcmp(op, "voice_settings") == 0) {
        auto& controller = GetServer(req)->controller_;
        const char* language =
            cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, "language"));
        const char* wake_model =
            cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, "wake_model"));
        const cJSON* wake = cJSON_GetObjectItemCaseSensitive(root, "wake_enabled");
        const bool valid = language && cJSON_IsBool(wake) &&
                           (std::strcmp(language, "vi") == 0 || std::strcmp(language, "en") == 0) &&
                           (!wake_model || controller.IsSupportedWakeWordModel(wake_model));
        if (valid) {
            controller.ConfigureConversationLanguage(language);
            controller.ConfigureWakeWord(cJSON_IsTrue(wake));
            if (wake_model)
                controller.ConfigureWakeWordModel(wake_model);
        }
        cJSON_Delete(root);
        auto* response = cJSON_CreateObject();
        cJSON_AddBoolToObject(response, "ok", valid);
        return SendJson(req, response);
    }
    const cJSON* prompt = cJSON_GetObjectItem(root, "prompt");
    if (!cJSON_IsString(prompt) || prompt->valuestring == nullptr ||
        prompt->valuestring[0] == '\0' || std::strlen(prompt->valuestring) > 1000) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid prompt");
        return ESP_FAIL;
    }
    auto queued = GetServer(req)->controller_.QueueWebPrompt(prompt->valuestring);
    cJSON_Delete(root);
    if (queued.error != kynangso::WebPromptQueueResult::Error::None) {
        const char* code = "service_unavailable";
        const char* message = "Không thể bắt đầu phiên chat web.";
        int status_code = 503;
        switch (queued.error) {
            case kynangso::WebPromptQueueResult::Error::Invalid:
                code = "invalid_prompt";
                message = "Nội dung tin nhắn không hợp lệ.";
                status_code = 400;
                break;
            case kynangso::WebPromptQueueResult::Error::PromptPending:
                code = "prompt_pending";
                message =
                    "Tin nhắn trước vẫn đang chờ MCP nhận. Chờ trạng thái cập nhật rồi gửi tiếp.";
                status_code = 409;
                break;
            case kynangso::WebPromptQueueResult::Error::ConversationActive:
                code = "conversation_active";
                message = "Robot vẫn đang xử lý hoặc trả lời tin trước.";
                status_code = 409;
                break;
            case kynangso::WebPromptQueueResult::Error::RobotBusy:
                code = "robot_busy";
                message = "Robot chưa ở trạng thái sẵn sàng. Hãy chờ robot trở về idle.";
                status_code = 409;
                break;
            case kynangso::WebPromptQueueResult::Error::Unavailable:
                break;
            case kynangso::WebPromptQueueResult::Error::None:
                break;
        }
        httpd_resp_set_status(req, status_code == 409   ? "409 Conflict"
                                   : status_code == 400 ? "400 Bad Request"
                                                        : "503 Service Unavailable");
        cJSON* response = cJSON_CreateObject();
        if (response == nullptr)
            return ESP_FAIL;
        cJSON_AddStringToObject(response, "error", message);
        cJSON_AddStringToObject(response, "code", code);
        cJSON_AddStringToObject(
            response, "device_state",
            DeviceStateMachine::GetStateName(Application::GetInstance().GetDeviceState()));
        return SendJson(req, response);
    }
    httpd_resp_set_status(req, "202 Accepted");
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "status", "queued");
        cJSON_AddNumberToObject(response, "request_id", queued.request_id);
        cJSON_AddNumberToObject(response, "consume_timeout_ms", 30000);
        cJSON_AddNumberToObject(response, "response_timeout_ms", 120000);
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiPromptStatusHandler(httpd_req_t* req) {
    uint32_t request_id = 0;
    char query[64] = {};
    char request_id_text[16] = {};
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
        httpd_query_key_value(query, "request_id", request_id_text, sizeof(request_id_text)) ==
            ESP_OK) {
        char* end = nullptr;
        const auto parsed = std::strtoul(request_id_text, &end, 10);
        if (end == request_id_text || *end != '\0' || parsed == 0 ||
            parsed > std::numeric_limits<uint32_t>::max()) {
            return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid request_id");
        }
        request_id = static_cast<uint32_t>(parsed);
    }
    const auto prompt_status = GetServer(req)->controller_.GetWebPromptStatus(request_id);
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "status", prompt_status.status.c_str());
        cJSON_AddNumberToObject(response, "request_id", prompt_status.request_id);
        cJSON_AddStringToObject(response, "error", prompt_status.error.c_str());
        cJSON_AddBoolToObject(response, "pending", prompt_status.pending);
        cJSON_AddStringToObject(
            response, "device_state",
            DeviceStateMachine::GetStateName(Application::GetInstance().GetDeviceState()));
        cJSON_AddNumberToObject(response, "consume_timeout_ms", 30000);
        cJSON_AddNumberToObject(response, "response_timeout_ms", 120000);
        if (request_id == 0) {
            auto& controller = GetServer(req)->controller_;
            cJSON_AddBoolToObject(response, "wake_enabled", controller.WakeWordEnabled());
            cJSON_AddStringToObject(response, "language",
                                    controller.ConversationLanguage().c_str());
            cJSON_AddStringToObject(response, "wake_model", controller.WakeWordModel().c_str());
            cJSON* wake_models = cJSON_CreateArray();
            if (wake_models != nullptr) {
                for (const auto& [model, label] : controller.SupportedWakeWords()) {
                    cJSON* item = cJSON_CreateObject();
                    if (item == nullptr)
                        continue;
                    cJSON_AddStringToObject(item, "id", model.c_str());
                    cJSON_AddStringToObject(item, "label", label.c_str());
                    cJSON_AddItemToArray(wake_models, item);
                }
                cJSON_AddItemToObject(response, "wake_models", wake_models);
            }
        }
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiTouchHandler(httpd_req_t* req) {
    auto* server = GetServer(req);
    if (!server || !server->touch_handler_) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Touch unavailable");
    }
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(ParseBody(req), cJSON_Delete);
    if (!root) {
        return ESP_FAIL;
    }
    const char* gesture =
        cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root.get(), "gesture"));
    if (gesture && std::string_view(gesture) == "tap") {
        server->touch_handler_(TouchGesture::Tap);
    } else if (gesture && std::string_view(gesture) == "double_tap") {
        server->touch_handler_(TouchGesture::DoubleTap);
    } else if (gesture && std::string_view(gesture) == "hold") {
        server->touch_handler_(TouchGesture::Hold);
    } else {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid touch gesture");
    }
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

esp_err_t WebServer::ApiMoveHandler(httpd_req_t* req) {
    WebServer* server = GetServer(req);
    if (server == nullptr) {
        httpd_resp_set_status(req, "503 Service Unavailable");
        httpd_resp_send(req, "Motor unavailable", HTTPD_RESP_USE_STRLEN);
        return ESP_FAIL;
    }
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return ESP_FAIL;
    }
    int steps = 0;
    int delay_ms = 0;
    bool valid = GetInteger(root, "steps", -RobotDrive::kMaxSteps, RobotDrive::kMaxSteps, &steps) &&
                 GetInteger(root, "delay_ms", RobotDrive::kMinDelayMs, RobotDrive::kMaxDelayMs,
                            &delay_ms, false);
    // Keep the historical optional delay_ms API, but reject a malformed value
    // when the field is present.
    if (valid && cJSON_GetObjectItem(root, "delay_ms") != nullptr) {
        valid = GetInteger(root, "delay_ms", RobotDrive::kMinDelayMs, RobotDrive::kMaxDelayMs,
                           &delay_ms);
    }
    if (!valid) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid steps or delay_ms");
        return ESP_FAIL;
    }
    const cJSON* direction_item = cJSON_GetObjectItemCaseSensitive(root, "direction");
    RobotDrive::Direction direction =
        steps < 0 ? RobotDrive::Direction::Backward : RobotDrive::Direction::Forward;
    if (direction_item != nullptr) {
        if (!cJSON_IsString(direction_item) || direction_item->valuestring == nullptr ||
            steps <= 0) {
            cJSON_Delete(root);
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid direction or steps");
            return ESP_FAIL;
        }
        const char* value = direction_item->valuestring;
        if (std::strcmp(value, "forward") == 0)
            direction = RobotDrive::Direction::Forward;
        else if (std::strcmp(value, "backward") == 0)
            direction = RobotDrive::Direction::Backward;
        else if (std::strcmp(value, "left") == 0)
            direction = RobotDrive::Direction::Left;
        else if (std::strcmp(value, "right") == 0)
            direction = RobotDrive::Direction::Right;
        else {
            cJSON_Delete(root);
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid direction");
            return ESP_FAIL;
        }
    }
    const int duration_delay_ms =
        delay_ms == 0 ? server->controller_.GetMotorConfig().delay_ms : delay_ms;
    const auto requested_duration_ms = static_cast<long long>(std::abs(steps)) * duration_delay_ms;
    if (requested_duration_ms > RobotDrive::kMaxRunTimeMs) {
        cJSON_Delete(root);
        httpd_resp_send_err(
            req, HTTPD_400_BAD_REQUEST,
            "Lệnh di chuyển vượt giới hạn an toàn 10 giây; hãy giảm steps hoặc delay_ms");
        return ESP_FAIL;
    }
    bool started = direction_item == nullptr ? server->controller_.Step(steps, delay_ms)
                                             : server->controller_.Move(direction, steps, delay_ms);
    cJSON_Delete(root);
    if (!started) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Motor command failed");
        return ESP_FAIL;
    }
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "result", "Moving");
    }
    return SendJson(req, response);
}

#if CONFIG_HTTPD_WS_PRE_HANDSHAKE_CB_SUPPORT
namespace {
struct JoystickSession {
    std::function<void(bool)>* power;
    int64_t last_command_us = 0;
    char last_rejection = 0;
};
}  // namespace

esp_err_t WebServer::CheckJoystickOrigin(httpd_req_t* req) {
    char host[128];
    char origin[144];
    if (httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host)) != ESP_OK ||
        httpd_req_get_hdr_value_str(req, "Origin", origin, sizeof(origin)) != ESP_OK ||
        std::string(origin) != std::string("http://") + host) {
        return ESP_FAIL;
    }
    // ESP-IDF writes the WebSocket header and the tiny acknowledgement in
    // separate sends. Do not let Nagle hold the payload for a TCP ACK.
    const int no_delay = 1;
    if (setsockopt(httpd_req_to_sockfd(req), IPPROTO_TCP, TCP_NODELAY, &no_delay,
                   sizeof(no_delay)) != 0) {
        ESP_LOGW(TAG, "Joystick WebSocket: cannot set TCP_NODELAY");
        return ESP_FAIL;
    }
    auto* server = GetServer(req);
    if (!server)
        return ESP_FAIL;
    const int keep_alive = 1;
    const int keep_idle = 3;
    const int keep_interval = 1;
    const int keep_count = 2;
    const int fd = httpd_req_to_sockfd(req);
    if (setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &keep_alive, sizeof(keep_alive)) != 0 ||
        setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &keep_idle, sizeof(keep_idle)) != 0 ||
        setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &keep_interval, sizeof(keep_interval)) != 0 ||
        setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &keep_count, sizeof(keep_count)) != 0) {
        return ESP_FAIL;
    }
    auto* session = new (std::nothrow) JoystickSession{&server->joystick_power_};
    if (!session)
        return ESP_ERR_NO_MEM;
    req->sess_ctx = session;
    req->free_ctx = [](void* context) {
        auto* session = static_cast<JoystickSession*>(context);
        (*session->power)(false);
        delete session;
    };
    server->joystick_power_(true);
    return ESP_OK;
}

esp_err_t WebServer::JoystickWebSocketHandler(httpd_req_t* req) {
    auto* server = GetServer(req);
    uint8_t axes[2] = {};
    httpd_ws_frame_t frame = {};
    if (!server || httpd_ws_recv_frame(req, &frame, 0) != ESP_OK ||
        frame.type != HTTPD_WS_TYPE_BINARY || !frame.final || frame.len != sizeof(axes)) {
        return ESP_FAIL;
    }
    frame.payload = axes;
    if (httpd_ws_recv_frame(req, &frame, sizeof(axes)) != ESP_OK || axes[0] > 200 ||
        axes[1] > 200) {
        return ESP_FAIL;
    }
    auto* session = static_cast<JoystickSession*>(req->sess_ctx);
    const int64_t now_us = esp_timer_get_time();
    // Once the motor watchdog expires, buffered commands cannot restart this gesture.
    if (!session)
        return ESP_FAIL;
    if (session->last_command_us != 0 && now_us - session->last_command_us >= 300000) {
        ESP_LOGW(TAG, "Joystick: command arrived %lld ms after the previous one",
                 static_cast<long long>((now_us - session->last_command_us) / 1000));
        return ESP_FAIL;
    }
    session->last_command_us = now_us;
    const int x = axes[0] - 100;
    const int y = axes[1] - 100;
    char acknowledgement = '1';
    if (!server->controller_.DriveJoystick(x, y)) {
        const auto reason = server->controller_.GetJoystickSafetyBlockReason(x, y);
        acknowledgement = reason == RobotDrive::SafetyBlockReason::SensorUnavailable ? 'U'
                          : reason == RobotDrive::SafetyBlockReason::Hazard          ? 'H'
                                                                                     : 'E';
        if (session->last_rejection != acknowledgement) {
            ESP_LOGW(TAG, "Joystick: command rejected (%c)", acknowledgement);
            session->last_rejection = acknowledgement;
        }
    } else {
        session->last_rejection = 0;
    }
    uint8_t ack[] = {static_cast<uint8_t>(acknowledgement)};
    httpd_ws_frame_t reply = {};
    reply.type = HTTPD_WS_TYPE_TEXT;
    reply.payload = ack;
    reply.len = sizeof(ack);
    return httpd_ws_send_frame(req, &reply);
}
#endif

esp_err_t WebServer::ApiJoystickHandler(httpd_req_t* req) {
    auto* server = GetServer(req);
    if (!server)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Motor unavailable");
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(ParseBody(req), cJSON_Delete);
    if (!root)
        return ESP_FAIL;
    int x = 0, y = 0;
    if (!GetInteger(root.get(), "x", -100, 100, &x) || !GetInteger(root.get(), "y", -100, 100, &y))
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid joystick axes");
    if (!server->controller_.DriveJoystick(x, y))
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Motor unavailable");
    char ack[6] = {};
    if (httpd_req_get_hdr_value_str(req, "X-Joystick-Ack", ack, sizeof(ack)) == ESP_OK &&
        std::strcmp(ack, "empty") == 0) {
        // ESP-IDF emits Content-Length even for empty responses. Use 200 so
        // the browser can reuse this connection with an explicit zero length.
        return httpd_resp_send(req, nullptr, 0);
    }
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

esp_err_t WebServer::ApiStopHandler(httpd_req_t* req) {
    WebServer* server = GetServer(req);
    if (server == nullptr) {
        httpd_resp_set_status(req, "503 Service Unavailable");
        httpd_resp_send(req, "Motor unavailable", HTTPD_RESP_USE_STRLEN);
        return ESP_FAIL;
    }
    server->controller_.Stop();
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "result", "Stopped");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiRoutineHandler(httpd_req_t* req) {
    WebServer* server = GetServer(req);
    if (server == nullptr) {
        httpd_resp_set_status(req, "503 Service Unavailable");
        httpd_resp_send(req, "Motor unavailable", HTTPD_RESP_USE_STRLEN);
        return ESP_FAIL;
    }

    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return ESP_FAIL;
    }
    const cJSON* routine = cJSON_GetObjectItemCaseSensitive(root, "routine");
    if (cJSON_IsString(routine) && std::strcmp(routine->valuestring, "script") == 0) {
        const auto result = server->controller_.ScriptCommand(root);
        cJSON_Delete(root);
        return SendJson(req, cJSON_Parse(result.c_str()));
    }
    if (!cJSON_IsString(routine) || routine->valuestring == nullptr) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid routine");
        return ESP_FAIL;
    }

    bool started;
    std::string unavailable_reason;
    const bool explore = std::strcmp(routine->valuestring, "explore") == 0;
    if (std::strcmp(routine->valuestring, "lively") == 0) {
        started = server->controller_.StartRoutine(RobotDrive::Routine::Lively);
    } else if (std::strcmp(routine->valuestring, "dance") == 0) {
        started = server->controller_.StartRoutine(RobotDrive::Routine::Dance);
    } else if (explore) {
        started = server->controller_.StartExploration(&unavailable_reason);
    } else {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Hành vi không hợp lệ.");
        return ESP_FAIL;
    }

    cJSON_Delete(root);
    if (!started) {
        httpd_resp_set_status(req, "409 Conflict");
        const char* message = unavailable_reason.empty()
                                  ? "Không mở được hành vi; robot có thể đang bận."
                                  : unavailable_reason.c_str();
        httpd_resp_send(req, message, HTTPD_RESP_USE_STRLEN);
        return ESP_FAIL;
    }

    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "result",
                                explore ? "Đang tự khám phá bằng cảm biến khoảng cách; nếu đang có "
                                          "hành vi khác, robot đã dừng hành vi đó trước."
                                        : "Đã dừng hành vi trước và chuyển sang hành vi mới.");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiMotionStatusHandler(httpd_req_t* req) {
    WebServer* server = GetServer(req);
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddBoolToObject(response, "routine_running",
                              server != nullptr && server->controller_.IsRoutineRunning());
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiExtensionsHandler(httpd_req_t* req) {
    kynangso::RobotSettings settings;
    auto config = settings.LoadExtensions();
#if !CONFIG_KYNANGSO_ROBOT_D1_BLUETOOTH_SUPPORT
    config.bluetooth = false;
#endif
#if !CONFIG_KYNANGSO_ROBOT_VL53L0X_SUPPORT
    config.vl53l0x = false;
#endif
    if (req->method == HTTP_POST) {
        cJSON* root = ParseBody(req);
        if (!root)
            return ESP_FAIL;
        const auto* bluetooth = cJSON_GetObjectItemCaseSensitive(root, "bluetooth");
        const auto* oled = cJSON_GetObjectItemCaseSensitive(root, "oled");
        const auto* touch = cJSON_GetObjectItemCaseSensitive(root, "touch");
        const auto* vl53l0x = cJSON_GetObjectItemCaseSensitive(root, "vl53l0x");
        const bool valid = cJSON_IsBool(bluetooth) && cJSON_IsBool(oled) && cJSON_IsBool(touch) &&
                           (vl53l0x == nullptr || cJSON_IsBool(vl53l0x));
        if (!valid) {
            cJSON_Delete(root);
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                "Expected bluetooth, oled and touch booleans; vl53l0x is optional");
            return ESP_FAIL;
        }
        const bool requested_bluetooth = cJSON_IsTrue(bluetooth);
        const bool requested_vl53l0x = vl53l0x != nullptr ? cJSON_IsTrue(vl53l0x) : config.vl53l0x;
#if !CONFIG_KYNANGSO_ROBOT_D1_BLUETOOTH_SUPPORT
        if (requested_bluetooth) {
            cJSON_Delete(root);
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                "Bluetooth D1 Mini chưa được bật trong cấu hình firmware.");
            return ESP_FAIL;
        }
#endif
#if !CONFIG_KYNANGSO_ROBOT_VL53L0X_SUPPORT
        if (requested_vl53l0x) {
            cJSON_Delete(root);
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                "VL53L0X chưa được bật trong cấu hình firmware.");
            return ESP_FAIL;
        }
#endif
        config.bluetooth = requested_bluetooth;
        config.oled = cJSON_IsTrue(oled);
        config.touch = cJSON_IsTrue(touch);
        config.vl53l0x = requested_vl53l0x;
        cJSON_Delete(root);
        if (settings.SaveExtensions(config) != ESP_OK) {
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to save NVS");
            return ESP_FAIL;
        }
        auto& controller = GetServer(req)->controller_;
        controller.ApplyOledExtension();
        if (!controller.ApplyDistanceSensorExtension()) {
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                "Could not apply the VL53L0X extension state");
            return ESP_FAIL;
        }
    }
    auto response = cJSON_CreateObject();
    if (response) {
        cJSON_AddBoolToObject(response, "bluetooth", config.bluetooth);
#if CONFIG_KYNANGSO_ROBOT_D1_BLUETOOTH_SUPPORT
        cJSON_AddBoolToObject(response, "bluetooth_supported", true);
#else
        cJSON_AddBoolToObject(response, "bluetooth_supported", false);
#endif
#if CONFIG_KYNANGSO_ROBOT_VL53L0X_SUPPORT
        cJSON_AddBoolToObject(response, "vl53l0x_supported", true);
#else
        cJSON_AddBoolToObject(response, "vl53l0x_supported", false);
#endif
        cJSON_AddBoolToObject(response, "vl53l0x", config.vl53l0x);
        cJSON_AddBoolToObject(response, "oled", config.oled);
        cJSON_AddBoolToObject(response, "touch", config.touch);
        cJSON_AddBoolToObject(response, "apply_on_restart", true);
        cJSON_AddBoolToObject(response, "oled_apply_immediately", true);
        cJSON_AddBoolToObject(response, "vl53l0x_apply_immediately", true);
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiConfigHandler(httpd_req_t* req) {
    auto& controller = GetServer(req)->controller_;
    auto config = controller.GetMotorConfig();
    if (req->method == HTTP_GET) {
        cJSON* response = cJSON_CreateObject();
        if (response != nullptr) {
            cJSON_AddNumberToObject(response, "steps", config.steps);
            cJSON_AddNumberToObject(response, "delay_ms", config.delay_ms);
            cJSON_AddBoolToObject(response, "swap_motor_channels", config.swap_motor_channels);
            cJSON_AddBoolToObject(response, "left_inverted", config.left_inverted);
            cJSON_AddBoolToObject(response, "right_inverted", config.right_inverted);
            cJSON_AddNumberToObject(response, "left_power", config.left_power);
            cJSON_AddNumberToObject(response, "right_power", config.right_power);
        }
        return SendJson(req, response);
    }

    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return ESP_FAIL;
    }
    int steps = 0;
    int delay_ms = 0;
    if (!GetInteger(root, "steps", 1, RobotDrive::kMaxSteps, &steps) ||
        !GetInteger(root, "delay_ms", RobotDrive::kMinDelayMs, RobotDrive::kMaxDelayMs,
                    &delay_ms)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid steps or delay_ms");
        return ESP_FAIL;
    }
    const cJSON* left_item = cJSON_GetObjectItemCaseSensitive(root, "left_inverted");
    const cJSON* right_item = cJSON_GetObjectItemCaseSensitive(root, "right_inverted");
    const cJSON* swap_item = cJSON_GetObjectItemCaseSensitive(root, "swap_motor_channels");
    if ((swap_item != nullptr && !cJSON_IsBool(swap_item)) ||
        (left_item != nullptr && !cJSON_IsBool(left_item)) ||
        (right_item != nullptr && !cJSON_IsBool(right_item))) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid motor inversion");
        return ESP_FAIL;
    }
    int left_power = config.left_power;
    int right_power = config.right_power;
    if ((cJSON_GetObjectItemCaseSensitive(root, "left_power") &&
         !GetInteger(root, "left_power", 0, 100, &left_power)) ||
        (cJSON_GetObjectItemCaseSensitive(root, "right_power") &&
         !GetInteger(root, "right_power", 0, 100, &right_power))) {
        cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Motor power must be 0 to 100");
    }
    if (swap_item != nullptr)
        config.swap_motor_channels = cJSON_IsTrue(swap_item);
    config.left_power = left_power;
    config.right_power = right_power;
    config.steps = steps;
    config.delay_ms = delay_ms;
    // Older clients may omit polarity flags. Keep the saved polarity in that case.
    if (left_item != nullptr)
        config.left_inverted = cJSON_IsTrue(left_item);
    if (right_item != nullptr)
        config.right_inverted = cJSON_IsTrue(right_item);
    cJSON_Delete(root);
    if (!controller.ConfigureMotor(config)) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                            "Không áp dụng hoặc lưu được cấu hình motor.");
        return ESP_FAIL;
    }

    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "result", "Configuration saved");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiDistanceHandler(httpd_req_t* req) {
    auto& controller = GetServer(req)->controller_;
    if (req->method == HTTP_GET) {
        const auto status = controller.GetDistanceSensorStatus();
        auto* response = cJSON_CreateObject();
        if (response != nullptr) {
            cJSON_AddBoolToObject(response, "enabled", status.config.enabled);
            cJSON_AddBoolToObject(response, "supported", status.supported);
            cJSON_AddBoolToObject(response, "extension_enabled", status.extension_enabled);
            cJSON_AddStringToObject(
                response, "mode",
                status.config.mode == kynangso::DistanceMountMode::Desk ? "desk" : "forward");
            cJSON_AddNumberToObject(response, "obstacle_threshold_mm",
                                    status.config.obstacle_threshold_mm);
            cJSON_AddNumberToObject(response, "edge_margin_mm", status.config.edge_margin_mm);
            cJSON_AddNumberToObject(response, "desk_baseline_mm", status.config.desk_baseline_mm);
            cJSON_AddNumberToObject(response, "explore_speed_mm_s",
                                    status.config.explore_speed_mm_s);
            cJSON_AddNumberToObject(response, "edge_retreat_min_mm",
                                    status.config.edge_retreat_min_mm);
            cJSON_AddNumberToObject(response, "edge_retreat_max_mm",
                                    status.config.edge_retreat_max_mm);
            cJSON_AddNumberToObject(response, "edge_clearance_ms", status.config.edge_clearance_ms);
            cJSON_AddNumberToObject(response, "wheel_track_mm", status.config.wheel_track_mm);
            cJSON_AddNumberToObject(response, "edge_turn_angle_degrees",
                                    status.config.edge_turn_angle_degrees);
            cJSON_AddBoolToObject(response, "sensor_ready", status.sensor_ready);
            cJSON_AddBoolToObject(response, "reading_valid", status.reading_valid);
            cJSON_AddBoolToObject(response, "obstacle", status.obstacle);
            cJSON_AddBoolToObject(response, "table_edge", status.table_edge);
            cJSON_AddBoolToObject(response, "calibrated", status.calibrated);
            cJSON_AddNumberToObject(response, "range_mm", status.range_mm);
            cJSON_AddNumberToObject(response, "age_ms", status.age_ms);
            cJSON_AddNumberToObject(response, "raw_mm", status.raw_mm);
            cJSON_AddNumberToObject(response, "range_status", status.range_status);
            cJSON_AddNumberToObject(response, "driver_error", status.driver_error);
            cJSON_AddStringToObject(response, "state", status.state.c_str());
            cJSON_AddStringToObject(response, "message", status.message.c_str());
            cJSON_AddStringToObject(response, "calibration_state",
                                    status.calibration_state.c_str());
        }
        return SendJson(req, response);
    }

    const auto availability = controller.GetDistanceSensorStatus();
    if (!availability.supported) {
        httpd_resp_set_status(req, "503 Service Unavailable");
        httpd_resp_sendstr(req, "VL53L0X chưa được biên dịch vào firmware.");
        return ESP_FAIL;
    }
    if (!availability.extension_enabled) {
        httpd_resp_set_status(req, "409 Conflict");
        httpd_resp_sendstr(req, "Hãy bật phần mở rộng VL53L0X trước khi cấu hình hoặc hiệu chuẩn.");
        return ESP_FAIL;
    }

    cJSON* root = ParseBody(req);
    if (root == nullptr)
        return ESP_FAIL;
    const cJSON* action = cJSON_GetObjectItemCaseSensitive(root, "action");
    if (action != nullptr) {
        const char* action_value = cJSON_GetStringValue(action);
        if (action_value == nullptr || std::strcmp(action_value, "calibrate") != 0) {
            cJSON_Delete(root);
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid distance action");
            return ESP_FAIL;
        }
        cJSON_Delete(root);
        if (!controller.CalibrateDeskSurface()) {
            httpd_resp_set_status(req, "409 Conflict");
            httpd_resp_sendstr(
                req, "Cần cảm biến sẵn sàng và chọn chế độ mặt bàn trước khi hiệu chuẩn.");
            return ESP_FAIL;
        }
        auto* response = cJSON_CreateObject();
        cJSON_AddStringToObject(response, "result", "Đang hiệu chuẩn mặt bàn.");
        return SendJson(req, response);
    }

    auto config = controller.GetDistanceSensorStatus().config;
    const cJSON* enabled = cJSON_GetObjectItemCaseSensitive(root, "enabled");
    if (enabled != nullptr && !cJSON_IsBool(enabled)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "enabled must be boolean");
        return ESP_FAIL;
    }
    if (enabled != nullptr)
        config.enabled = cJSON_IsTrue(enabled);
    char mode[16] = {};
    if (!GetString(root, "mode", mode, sizeof(mode), false)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid distance mode");
        return ESP_FAIL;
    }
    if (mode[0] != '\0') {
        if (std::strcmp(mode, "forward") == 0)
            config.mode = kynangso::DistanceMountMode::Forward;
        else if (std::strcmp(mode, "desk") == 0)
            config.mode = kynangso::DistanceMountMode::Desk;
        else {
            cJSON_Delete(root);
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "mode must be forward or desk");
            return ESP_FAIL;
        }
    }
    int value = config.obstacle_threshold_mm;
    if (!GetInteger(root, "obstacle_threshold_mm", 80, 1000, &value, false)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid obstacle threshold");
        return ESP_FAIL;
    }
    if (cJSON_GetObjectItemCaseSensitive(root, "obstacle_threshold_mm"))
        config.obstacle_threshold_mm = value;
    value = config.edge_margin_mm;
    if (!GetInteger(root, "edge_margin_mm", 30, 500, &value, false)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid edge margin");
        return ESP_FAIL;
    }
    if (cJSON_GetObjectItemCaseSensitive(root, "edge_margin_mm"))
        config.edge_margin_mm = value;
    value = config.explore_speed_mm_s;
    if (!GetInteger(root, "explore_speed_mm_s", 60, 200, &value, false)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid exploration speed");
        return ESP_FAIL;
    }
    if (cJSON_GetObjectItemCaseSensitive(root, "explore_speed_mm_s"))
        config.explore_speed_mm_s = value;
    value = config.edge_retreat_min_mm;
    if (!GetInteger(root, "edge_retreat_min_mm", 80, 300, &value, false)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid minimum retreat distance");
        return ESP_FAIL;
    }
    if (cJSON_GetObjectItemCaseSensitive(root, "edge_retreat_min_mm"))
        config.edge_retreat_min_mm = value;
    value = config.edge_retreat_max_mm;
    if (!GetInteger(root, "edge_retreat_max_mm", 80, 350, &value, false)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid maximum retreat distance");
        return ESP_FAIL;
    }
    if (cJSON_GetObjectItemCaseSensitive(root, "edge_retreat_max_mm"))
        config.edge_retreat_max_mm = value;
    value = config.edge_clearance_ms;
    if (!GetInteger(root, "edge_clearance_ms", 300, 1000, &value, false)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid safe-floor confirmation time");
        return ESP_FAIL;
    }
    if (cJSON_GetObjectItemCaseSensitive(root, "edge_clearance_ms"))
        config.edge_clearance_ms = value;
    value = config.wheel_track_mm;
    if (!GetInteger(root, "wheel_track_mm", 60, 180, &value, false)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid wheel track");
        return ESP_FAIL;
    }
    if (cJSON_GetObjectItemCaseSensitive(root, "wheel_track_mm"))
        config.wheel_track_mm = value;
    value = config.edge_turn_angle_degrees;
    if (!GetInteger(root, "edge_turn_angle_degrees", 120, 270, &value, false)) {
        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid edge turn angle");
        return ESP_FAIL;
    }
    if (cJSON_GetObjectItemCaseSensitive(root, "edge_turn_angle_degrees"))
        config.edge_turn_angle_degrees = value;
    cJSON_Delete(root);

    if (!kynangso::RobotSettings::ValidateDistanceSafety(config)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid distance safety configuration");
        return ESP_FAIL;
    }
    if (!controller.ConfigureDistanceSafety(config)) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                            "Không lưu được cấu hình cảm biến vào NVS.");
        return ESP_FAIL;
    }
    auto* response = cJSON_CreateObject();
    cJSON_AddStringToObject(response, "result", "Đã lưu cấu hình cảm biến khoảng cách.");
    return SendJson(req, response);
}

esp_err_t WebServer::ApiOledConfigHandler(httpd_req_t* req) {
    auto& controller = GetServer(req)->controller_;
    if (req->method == HTTP_GET) {
        const auto config = controller.GetOledConfig();
        cJSON* response = cJSON_CreateObject();
        if (response != nullptr) {
            cJSON_AddBoolToObject(response, "enabled", controller.IsOledEnabled());
            cJSON_AddBoolToObject(response, "available", controller.IsOledAvailable());
            cJSON_AddStringToObject(response, "last_error",
                                    esp_err_to_name(controller.OledLastError()));
            cJSON_AddStringToObject(response, "addr", config.address);
            cJSON_AddNumberToObject(response, "sda", config.sda);
            cJSON_AddNumberToObject(response, "scl", config.scl);
            cJSON_AddNumberToObject(response, "width", config.width);
            cJSON_AddNumberToObject(response, "height", config.height);
            cJSON_AddNumberToObject(response, "rotation", config.rotation);
            cJSON_AddNumberToObject(response, "mode", config.mode);
            cJSON_AddStringToObject(response, "text", config.text);
            cJSON_AddNumberToObject(response, "speed", config.speed);
            cJSON_AddNumberToObject(response, "font_size", config.font_size);
            cJSON_AddNumberToObject(response, "contrast", config.contrast);
            cJSON_AddBoolToObject(response, "invert", config.invert);
        }
        return SendJson(req, response);
    }

    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return ESP_FAIL;
    }
    // Optional fields retain the defaults declared by the shared settings schema.
    kynangso::OledConfig config{};
    int address = 0;
    int sda = 0;
    int scl = 0;
    int width = 0;
    int height = 0;
    int rotation = config.rotation;
    int mode = config.mode;
    int speed = config.speed;
    int font_size = config.font_size;
    int contrast = config.contrast;
    bool valid = ParseOledAddress(cJSON_GetObjectItem(root, "addr"), &address) &&
                 GetInteger(root, "sda", 0, std::numeric_limits<int>::max(), &sda) &&
                 GetInteger(root, "scl", 0, std::numeric_limits<int>::max(), &scl) &&
                 GetInteger(root, "width", 64, 256, &width) &&
                 GetInteger(root, "height", 16, 64, &height) &&
                 GetInteger(root, "rotation", 0, 180, &rotation, false) &&
                 GetInteger(root, "mode", 0, 3, &mode, false) &&
                 GetString(root, "text", config.text, sizeof(config.text), false) &&
                 GetInteger(root, "speed", 1, 5, &speed, false) &&
                 GetInteger(root, "font_size", 0, 2, &font_size, false) &&
                 GetInteger(root, "contrast", 0, 255, &contrast, false);
    const cJSON* invert_item = cJSON_GetObjectItemCaseSensitive(root, "invert");
    if (invert_item != nullptr) {
        valid = valid && cJSON_IsBool(invert_item);
        config.invert = cJSON_IsTrue(invert_item);
    }
    cJSON_Delete(root);
    std::snprintf(config.address, sizeof(config.address), "%02X", static_cast<unsigned>(address));
    config.sda = sda;
    config.scl = scl;
    config.width = width;
    config.height = height;
    config.rotation = rotation;
    config.mode = mode;
    config.speed = speed;
    config.font_size = font_size;
    config.contrast = contrast;
    if (!valid || !kynangso::RobotSettings::ValidOledPins(sda, scl) ||
        !kynangso::RobotSettings::ValidateOled(config)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid OLED configuration");
        return ESP_FAIL;
    }
    if (!controller.ConfigureOled(config)) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to save NVS");
        return ESP_FAIL;
    }

    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(
            response, "result",
            "Đã lưu cấu hình OLED; đang áp dụng. Xem trạng thái kết nối để xác nhận.");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiOledTestHandler(httpd_req_t* req) {
    GetServer(req)->controller_.ReinitializeOled();
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "result", "Đã yêu cầu kiểm tra và khởi tạo lại OLED.");
        cJSON_AddStringToObject(
            response, "note",
            "Kết quả sẽ xuất hiện trong trạng thái OLED; lệnh này không tự bật ngoại vi đang tắt.");
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiOledMessageHandler(httpd_req_t* req) {
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return ESP_FAIL;
    }
    char text[sizeof(kynangso::OledConfig::text)] = {};
    const kynangso::OledConfig defaults{};
    int speed = defaults.speed;
    int font_size = defaults.font_size;
    bool valid = GetString(root, "text", text, sizeof(text)) && text[0] != '\0' &&
                 GetInteger(root, "speed", 1, 5, &speed, false) &&
                 GetInteger(root, "font_size", 0, 2, &font_size, false);
    cJSON_Delete(root);
    if (!valid) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid OLED message");
        return ESP_FAIL;
    }
    if (!GetServer(req)->controller_.SaveOledMessage(text, speed, font_size)) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to save OLED message");
        return ESP_FAIL;
    }
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr)
        cJSON_AddStringToObject(response, "result", "OLED marquee scheduled");
    return SendJson(req, response);
}

esp_err_t WebServer::ApiOledClearHandler(httpd_req_t* req) {
    if (!GetServer(req)->controller_.SetOledMode(3)) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to clear OLED");
        return ESP_FAIL;
    }
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr)
        cJSON_AddStringToObject(response, "result", "OLED cleared");
    return SendJson(req, response);
}

const char* DeviceStateName(DeviceState state) {
    switch (state) {
        case kDeviceStateStarting:
            return "starting";
        case kDeviceStateWifiConfiguring:
            return "wifi_configuring";
        case kDeviceStateIdle:
            return "idle";
        case kDeviceStateConnecting:
            return "connecting";
        case kDeviceStateListening:
            return "listening";
        case kDeviceStateSpeaking:
            return "speaking";
        case kDeviceStateNotifying:
            return "notifying";
        case kDeviceStateRadio:
            return "radio";
        case kDeviceStateUpgrading:
            return "upgrading";
        case kDeviceStateActivating:
            return "activating";
        case kDeviceStateAudioTesting:
            return "audio_testing";
        case kDeviceStateFatalError:
            return "fatal_error";
        case kDeviceStateUnknown:
        default:
            return "unknown";
    }
}

esp_err_t WebServer::ApiStatusHandler(httpd_req_t* req) {
    const auto* server = GetServer(req);
    const auto& wifi = WifiManager::GetInstance();
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddStringToObject(response, "product", "kynangso-robot");
        cJSON_AddNumberToObject(response, "discovery_version", 1);
        cJSON_AddStringToObject(response, "device_id", server->device_id_.c_str());
        if (server->mdns_active_) {
            const std::string host = server->local_hostname_ + ".local";
            cJSON_AddStringToObject(response, "local_hostname", host.c_str());
        }
        cJSON_AddBoolToObject(response, "wifi_connected", wifi.IsConnected());
        cJSON_AddStringToObject(response, "ip",
                                wifi.IsConnected() ? wifi.GetIpAddress().c_str() : "-");
        cJSON_AddStringToObject(response, "state",
                                DeviceStateName(Application::GetInstance().GetDeviceState()));
        cJSON_AddNumberToObject(response, "free_heap", esp_get_free_heap_size());
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiTftConfigHandler(httpd_req_t* req) {
    auto& controller = GetServer(req)->controller_;
    if (req->method == HTTP_GET) {
        cJSON* response = cJSON_CreateObject();
        if (response != nullptr)
            cJSON_AddNumberToObject(response, "rotation", controller.GetTftRotation());
        return SendJson(req, response);
    }

    cJSON* root = ParseBody(req);
    if (root == nullptr)
        return ESP_FAIL;
    int rotation = 0;
    bool valid = GetInteger(root, "rotation", 0, 270, &rotation) &&
                 kynangso::RobotSettings::IsValidTftRotation(rotation);
    cJSON_Delete(root);
    if (!valid) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid TFT rotation");
        return ESP_FAIL;
    }
    if (!controller.SetTftRotation(rotation)) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to save NVS");
        return ESP_FAIL;
    }
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr)
        cJSON_AddStringToObject(response, "result", "TFT rotation scheduled");
    return SendJson(req, response);
}

esp_err_t WebServer::ApiFaceThemesHandler(httpd_req_t* req) {
    auto& service = GetServer(req)->controller_.FaceThemes();
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    if (req->method == HTTP_POST) {
        cJSON* root = ParseBody(req);
        if (!root)
            return ESP_FAIL;
        const auto* action = cJSON_GetObjectItemCaseSensitive(root, "action");
        const auto* id = cJSON_GetObjectItemCaseSensitive(root, "id");
        const auto* manifest = cJSON_GetObjectItemCaseSensitive(root, "manifest");
        const bool accepted = cJSON_IsString(action) && (!id || cJSON_IsString(id)) &&
                              (!manifest || cJSON_IsString(manifest)) &&
                              service.Request(action->valuestring, id ? id->valuestring : "",
                                              manifest ? manifest->valuestring : "");
        cJSON_Delete(root);
        if (!accepted) {
            httpd_resp_set_status(req, "409 Conflict");
            return httpd_resp_sendstr(req, "Yêu cầu không hợp lệ hoặc đang xử lý theme khác.");
        }
        httpd_resp_set_status(req, "202 Accepted");
    }
    return SendJson(req, service.Snapshot());
}

esp_err_t WebServer::ApiFaceThemeNormalizerHandler(httpd_req_t* req) {
    constexpr char kPrefix[] = "var exports = {};\n";
    constexpr size_t kChunkBytes = 2048;
    auto send_asset = [&](const uint8_t* begin, const uint8_t* end) {
        while (begin < end) {
            const size_t size = std::min(kChunkBytes, static_cast<size_t>(end - begin));
            const auto result = httpd_resp_send_chunk(req, reinterpret_cast<const char*>(begin),
                                                      static_cast<ssize_t>(size));
            if (result != ESP_OK)
                return result;
            begin += size;
        }
        return ESP_OK;
    };

    httpd_resp_set_type(req, "application/javascript; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
    if (httpd_resp_send_chunk(req, kPrefix, sizeof(kPrefix) - 1) != ESP_OK ||
        send_asset(_binary_omggif_js_start, _binary_omggif_js_end) != ESP_OK ||
        httpd_resp_send_chunk(req, "\n", 1) != ESP_OK ||
        send_asset(_binary_gifenc_js_start, _binary_gifenc_js_end) != ESP_OK ||
        httpd_resp_send_chunk(req, "\n", 1) != ESP_OK ||
        send_asset(_binary_face_theme_gif_worker_js_start, _binary_face_theme_gif_worker_js_end) !=
            ESP_OK)
        return ESP_FAIL;
    return httpd_resp_send_chunk(req, nullptr, 0);
}

esp_err_t WebServer::ApiFaceConfigHandler(httpd_req_t* req) {
    auto& controller = GetServer(req)->controller_;
    auto config = controller.GetFaceConfig();
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    if (req->method == HTTP_POST) {
        cJSON* root = ParseBody(req);
        if (root == nullptr)
            return ESP_FAIL;
        const auto* eyes = cJSON_GetObjectItemCaseSensitive(root, "eyes");
        const auto* animation = cJSON_GetObjectItemCaseSensitive(root, "animation");
        const auto* follow = cJSON_GetObjectItemCaseSensitive(root, "follow_emotion");
        const auto* motion = cJSON_GetObjectItemCaseSensitive(root, "motion");
        const bool valid = cJSON_IsBool(eyes) && cJSON_IsBool(animation) && cJSON_IsBool(follow) &&
                           cJSON_IsBool(motion) &&
                           GetInteger(root, "intensity", 20, 100, &config.intensity) &&
                           GetInteger(root, "idle_emotion", 0, kynangso::kFaceEmotionCount - 1,
                                      &config.idle_emotion);
        config.eyes = cJSON_IsTrue(eyes);
        config.animation = cJSON_IsTrue(animation);
        config.follow_emotion = cJSON_IsTrue(follow);
        config.motion = cJSON_IsTrue(motion);
        cJSON_Delete(root);
        if (!valid) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Cấu hình cảm xúc không hợp lệ");
            return ESP_FAIL;
        }
        if (!controller.ConfigureFace(config)) {
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                "Không lưu được cấu hình cảm xúc");
            return ESP_FAIL;
        }
    }
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddBoolToObject(response, "eyes", config.eyes);
        cJSON_AddBoolToObject(response, "animation", config.animation);
        cJSON_AddBoolToObject(response, "follow_emotion", config.follow_emotion);
        cJSON_AddBoolToObject(response, "motion", config.motion);
        cJSON_AddNumberToObject(response, "intensity", config.intensity);
        cJSON_AddNumberToObject(response, "idle_emotion", config.idle_emotion);
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiInfoShuttleHandler(httpd_req_t* req) {
    auto& controller = GetServer(req)->controller_;
    auto config = controller.GetInfoShuttleConfig();
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    if (req->method == HTTP_POST) {
        cJSON* root = ParseBody(req);
        if (root == nullptr)
            return ESP_FAIL;
        const auto* enabled = cJSON_GetObjectItemCaseSensitive(root, "enabled");
        const auto* random = cJSON_GetObjectItemCaseSensitive(root, "random");
        const auto* show_face = cJSON_GetObjectItemCaseSensitive(root, "show_face");
        const auto* show_schedule = cJSON_GetObjectItemCaseSensitive(root, "show_schedule");
        const auto* show_weather = cJSON_GetObjectItemCaseSensitive(root, "show_weather");
        char weather_location[97] = {};
        std::snprintf(weather_location, sizeof(weather_location), "%s",
                      config.weather_location.c_str());
        const bool valid =
            cJSON_IsBool(enabled) && cJSON_IsBool(random) && cJSON_IsBool(show_face) &&
            cJSON_IsBool(show_schedule) && cJSON_IsBool(show_weather) &&
            GetInteger(root, "interval_seconds", 5, 120, &config.interval_seconds) &&
            GetInteger(root, "color_theme", 0, 3, &config.color_theme, false) &&
            GetInteger(root, "calendar_theme", 0, 3, &config.calendar_theme, false) &&
            GetString(root, "weather_location", weather_location, sizeof(weather_location), false);
        if (valid) {
            config.enabled = cJSON_IsTrue(enabled);
            config.random = cJSON_IsTrue(random);
            config.show_face = cJSON_IsTrue(show_face);
            config.show_schedule = cJSON_IsTrue(show_schedule);
            config.show_weather = cJSON_IsTrue(show_weather);
            config.weather_location = weather_location;
        }
        cJSON_Delete(root);
        if (!valid || !kynangso::RobotSettings::ValidateInfoShuttle(config)) {
            httpd_resp_send_err(
                req, HTTPD_400_BAD_REQUEST,
                "Cấu hình màn hình chờ động không hợp lệ (5-120 giây; cần chọn ít nhất một thẻ)");
            return ESP_FAIL;
        }
        if (!controller.ConfigureInfoShuttle(config)) {
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                "Không lưu được cấu hình màn hình chờ động");
            return ESP_FAIL;
        }
    }

    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddBoolToObject(response, "enabled", config.enabled);
        cJSON_AddBoolToObject(response, "random", config.random);
        cJSON_AddBoolToObject(response, "show_face", config.show_face);
        cJSON_AddBoolToObject(response, "show_schedule", config.show_schedule);
        cJSON_AddBoolToObject(response, "show_weather", config.show_weather);
        cJSON_AddNumberToObject(response, "interval_seconds", config.interval_seconds);
        cJSON_AddNumberToObject(response, "color_theme", config.color_theme);
        cJSON_AddNumberToObject(response, "calendar_theme", config.calendar_theme);
        cJSON_AddStringToObject(response, "weather_location", config.weather_location.c_str());
    }
    return SendJson(req, response);
}

esp_err_t WebServer::ApiWaitScreenPacksHandler(httpd_req_t* req) {
    auto& controller = GetServer(req)->controller_;
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    if (req->method == HTTP_POST) {
        cJSON* root = ParseBody(req);
        if (root == nullptr)
            return ESP_FAIL;
        const auto* action = cJSON_GetObjectItemCaseSensitive(root, "action");
        const auto* id = cJSON_GetObjectItemCaseSensitive(root, "id");
        const bool valid = cJSON_IsString(action) && action->valuestring != nullptr &&
                           std::strcmp(action->valuestring, "select") == 0 && cJSON_IsString(id) &&
                           id->valuestring != nullptr;
        const std::string pack_id = valid ? id->valuestring : "";
        cJSON_Delete(root);
        if (!valid) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Yêu cầu chọn pack không hợp lệ.");
            return ESP_FAIL;
        }
        const auto error = controller.SelectWaitScreenPack(pack_id);
        if (!error.empty()) {
            httpd_resp_set_status(req, "400 Bad Request");
            return httpd_resp_sendstr(req, error.c_str());
        }
    }
    return SendJson(req, controller.WaitScreenPacksSnapshot());
}

esp_err_t WebServer::ApiFacePreviewHandler(httpd_req_t* req) {
    cJSON* root = ParseBody(req);
    if (root == nullptr)
        return ESP_FAIL;
    int emotion = 0;
    const bool valid = GetInteger(root, "emotion", 0, kynangso::kFaceEmotionCount - 1, &emotion);
    cJSON_Delete(root);
    if (!valid || !GetServer(req)->controller_.PreviewFace(emotion)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Biểu cảm không hợp lệ");
        return ESP_FAIL;
    }
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr)
        cJSON_AddStringToObject(response, "result",
                                "Đang xem biểu cảm trong 5 giây; bánh xe không chuyển động");
    return SendJson(req, response);
}

esp_err_t WebServer::ApiEmotionPreviewHandler(httpd_req_t* req) {
    cJSON* root = ParseBody(req);
    if (root == nullptr)
        return ESP_FAIL;
    int preset = 0;
    const bool valid = GetInteger(root, "preset", 0, 7, &preset);
    cJSON_Delete(root);
    if (!valid) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Kiểu cảm xúc không hợp lệ");
        return ESP_FAIL;
    }
    if (!GetServer(req)->controller_.PreviewEmotion(preset)) {
        httpd_resp_set_status(req, "409 Conflict");
        return httpd_resp_sendstr(req, "Robot đang bận; hãy dừng chuyển động trước khi chạy thử");
    }
    cJSON* response = cJSON_CreateObject();
    if (response != nullptr)
        cJSON_AddStringToObject(response, "result", "Đang chạy thử cảm xúc và chuyển động");
    return SendJson(req, response);
}

esp_err_t WebServer::ApiBootConfigHandler(httpd_req_t* req) {
    auto& controller = GetServer(req)->controller_;
    auto config = controller.GetBootAudioConfig();
    if (req->method == HTTP_POST) {
        cJSON* root = ParseBody(req);
        if (root == nullptr) {
            return ESP_FAIL;
        }

        const cJSON* enabled_json = cJSON_GetObjectItem(root, "enabled");
        int volume = config.volume;
        bool valid = cJSON_IsBool(enabled_json) && GetInteger(root, "volume", 0, 100, &volume);
        if (valid) {
            config.enabled = cJSON_IsTrue(enabled_json);
            config.volume = volume;
        }
        cJSON_Delete(root);
        if (!valid) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid boot audio configuration");
            return ESP_FAIL;
        }
        if (!controller.SetBootAudioConfig(config)) {
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                "Failed to save boot audio configuration");
            return ESP_FAIL;
        }
    }

    cJSON* response = cJSON_CreateObject();
    if (response != nullptr) {
        cJSON_AddBoolToObject(response, "enabled", config.enabled);
        cJSON_AddNumberToObject(response, "volume", config.volume);
        if (req->method == HTTP_POST) {
            cJSON_AddStringToObject(response, "result", "Boot sequence configuration saved");
        }
    }
    return SendJson(req, response);
}
