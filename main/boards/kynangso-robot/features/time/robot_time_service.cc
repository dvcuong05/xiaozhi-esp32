#include "features/time/robot_time_service.h"
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/idf_additions.h>
#include <nvs.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include "application.h"

namespace kynangso {
namespace {
constexpr int64_t kValidTime = 1704067200;
constexpr int64_t kZone = 7 * 3600;  // Product timezone: Asia/Ho_Chi_Minh, no DST.
int64_t CalendarUtc(int year, int month, int day, int hour, int minute, int second = 0) {
    const int adjusted = year - (month <= 2);
    const int era = adjusted / 400;
    const unsigned yoe = adjusted - era * 400;
    const unsigned doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const int64_t days = era * 146097LL + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    return days * 86400 + hour * 3600 + minute * 60 + second - kZone;
}
int64_t ClockNow() {
    // Ota::CheckVersion installs timestamp + timezone_offset in the system
    // clock. Read the same local calendar as the OLED, then normalize it once
    // to UTC for persisted due dates and the web API's Unix timestamps.
    const time_t system_time = time(nullptr);
    tm local{};
    if (!localtime_r(&system_time, &local))
        return 0;
    return CalendarUtc(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour,
                       local.tm_min, local.tm_sec);
}
int64_t Mono() { return esp_timer_get_time() / 1000000; }
std::string Text(const cJSON* j, const char* key) {
    auto* v = cJSON_GetObjectItemCaseSensitive(j, key);
    return cJSON_IsString(v) && v->valuestring ? v->valuestring : "";
}
int Number(const cJSON* j, const char* key, int fallback, int low, int high) {
    auto* v = cJSON_GetObjectItemCaseSensitive(j, key);
    if (!v)
        return fallback;
    if (!cJSON_IsNumber(v) || !std::isfinite(v->valuedouble) ||
        std::floor(v->valuedouble) != v->valuedouble || v->valuedouble < low ||
        v->valuedouble > high)
        return -1;
    return static_cast<int>(v->valuedouble);
}
std::string Print(cJSON* j) {
    char* raw = cJSON_PrintUnformatted(j);
    std::string result = raw ? raw : "{\"ok\":false,\"error\":\"Out of memory\"}";
    cJSON_free(raw);
    cJSON_Delete(j);
    return result;
}

std::string FocusNoteCommand(const cJSON* request, const std::string& op) {
    auto error = [](const char* message) {
        auto* response = cJSON_CreateObject();
        if (!response)
            return std::string("{\"ok\":false,\"error\":\"Không đủ bộ nhớ.\"}");
        cJSON_AddBoolToObject(response, "ok", false);
        cJSON_AddStringToObject(response, "error", message);
        return Print(response);
    };
    if (op != "focus_status" && op != "focus_save" && op != "focus_close")
        return error("Thao tác ghi nhớ tiến độ không hợp lệ.");

    nvs_handle_t handle;
    if (nvs_open("robot_work", NVS_READWRITE, &handle) != ESP_OK)
        return error("Không mở được bộ nhớ tiến độ.");
    char stored[512] = {};
    size_t size = sizeof(stored);
    auto result = nvs_get_str(handle, "focus_v1", stored, &size);
    cJSON* state = result == ESP_OK ? cJSON_Parse(stored) : cJSON_CreateObject();
    if (!state || (result != ESP_OK && result != ESP_ERR_NVS_NOT_FOUND)) {
        cJSON_Delete(state);
        nvs_close(handle);
        return error("Không đọc được ghi nhớ tiến độ.");
    }
    if (op == "focus_save") {
        auto title = Text(request, "title");
        auto progress = Text(request, "progress");
        auto next = Text(request, "next_step");
        const auto* active = cJSON_GetObjectItemCaseSensitive(state, "active");
        const char* previous_title = cJSON_GetStringValue(
            cJSON_GetObjectItemCaseSensitive(state, "title"));
        const char* previous_progress = cJSON_GetStringValue(
            cJSON_GetObjectItemCaseSensitive(state, "progress"));
        const char* previous_next = cJSON_GetStringValue(
            cJSON_GetObjectItemCaseSensitive(state, "next_step"));
        if (cJSON_IsTrue(active) && previous_title && title != previous_title) {
            cJSON_Delete(state);
            nvs_close(handle);
            return error("Đang theo dõi dự án khác. Hãy kết thúc dự án đó trước khi bắt đầu dự án mới.");
        }
        if (progress.empty() && previous_progress)
            progress = previous_progress;
        if (next.empty() && previous_next)
            next = previous_next;
        if (title.empty() || title.size() > 80 || progress.size() > 160 || next.size() > 120) {
            cJSON_Delete(state);
            nvs_close(handle);
            return error("Tên dự án tối đa 80 byte, tiến độ 160 byte và bước tiếp theo 120 byte UTF-8.");
        }
        cJSON_DeleteItemFromObjectCaseSensitive(state, "title");
        cJSON_DeleteItemFromObjectCaseSensitive(state, "progress");
        cJSON_DeleteItemFromObjectCaseSensitive(state, "next_step");
        cJSON_DeleteItemFromObjectCaseSensitive(state, "active");
        cJSON_DeleteItemFromObjectCaseSensitive(state, "updated_at");
        cJSON_AddStringToObject(state, "title", title.c_str());
        cJSON_AddStringToObject(state, "progress", progress.c_str());
        cJSON_AddStringToObject(state, "next_step", next.c_str());
        cJSON_AddBoolToObject(state, "active", true);
        cJSON_AddNumberToObject(state, "updated_at", ClockNow());
        char* serialized = cJSON_PrintUnformatted(state);
        result = serialized ? nvs_set_str(handle, "focus_v1", serialized) : ESP_ERR_NO_MEM;
        cJSON_free(serialized);
    } else if (op == "focus_close") {
        result = nvs_erase_key(handle, "focus_v1");
        if (result == ESP_ERR_NVS_NOT_FOUND)
            result = ESP_OK;
        cJSON_Delete(state);
        state = cJSON_CreateObject();
    }
    if (!state) {
        nvs_close(handle);
        return error("Không đủ bộ nhớ để hoàn tất thao tác.");
    }
    if ((op != "focus_status" && (result != ESP_OK || nvs_commit(handle) != ESP_OK))) {
        cJSON_Delete(state);
        nvs_close(handle);
        return error("Không lưu được ghi nhớ tiến độ.");
    }
    nvs_close(handle);
    auto* response = cJSON_CreateObject();
    if (!response) {
        cJSON_Delete(state);
        return error("Không đủ bộ nhớ để trả kết quả.");
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddBoolToObject(response, "active",
                          op == "focus_close" ? false :
                          cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(state, "active")));
    for (const char* key : {"title", "progress", "next_step"}) {
        const char* value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(state, key));
        cJSON_AddStringToObject(response, key, value ? value : "");
    }
    const auto* updated = cJSON_GetObjectItemCaseSensitive(state, "updated_at");
    if (cJSON_IsNumber(updated))
        cJSON_AddNumberToObject(response, "updated_at", updated->valuedouble);
    cJSON_Delete(state);
    return Print(response);
}
std::string LocalTime(int64_t epoch) {
    time_t local = epoch + kZone;
    tm t{};
    gmtime_r(&local, &t);
    char s[32];
    strftime(s, sizeof(s), "%Y-%m-%d %H:%M:%S", &t);
    return s;
}
bool ParseLocalDateTime(const std::string& value, int64_t* epoch) {
    int year, month, day, hour, minute, used = 0;
    if (value.size() != 16 ||
        sscanf(value.c_str(), "%d-%d-%dT%d:%d%n", &year, &month, &day, &hour, &minute, &used) !=
            5 ||
        used != static_cast<int>(value.size()) || year < 2024 || year > 2099 || month < 1 ||
        month > 12 || day < 1 || day > 31 || hour < 0 || hour > 23 || minute < 0 || minute > 59)
        return false;
    const int64_t parsed = CalendarUtc(year, month, day, hour, minute);
    char expected[24];
    snprintf(expected, sizeof(expected), "%04d-%02d-%02d %02d:%02d", year, month, day, hour,
             minute);
    if (LocalTime(parsed).substr(0, 16) != expected)
        return false;
    *epoch = parsed;
    return true;
}
bool ValidTitle(const std::string& s) {
    return s.size() <= 96 &&
           std::none_of(s.begin(), s.end(), [](unsigned char c) { return c < 32 || c == 127; });
}
bool ValidMediaId(const std::string& value) {
    return !value.empty() && value.size() <= 48 &&
           std::all_of(value.begin(), value.end(), [](unsigned char c) {
               return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                      c == '_' || c == '-';
           });
}
bool IsMediaSchedule(const std::string& kind) { return kind == "radio" || kind == "tv"; }
bool IsLotterySchedule(const std::string& kind) { return kind == "lottery"; }
bool ValidLotterySelection(const std::string& value) {
    return value == "mb" || value == "mt" || value == "mn" || value == "mega645" ||
           value == "power655";
}
bool ValidIsoDate(const std::string& value) {
    if (value.size() != 10 || value[4] != '-' || value[7] != '-')
        return false;
    for (size_t index : {0U, 1U, 2U, 3U, 5U, 6U, 8U, 9U})
        if (value[index] < '0' || value[index] > '9')
            return false;
    const int year =
        (value[0] - '0') * 1000 + (value[1] - '0') * 100 + (value[2] - '0') * 10 + value[3] - '0';
    const int month = (value[5] - '0') * 10 + value[6] - '0';
    const int day = (value[8] - '0') * 10 + value[9] - '0';
    if (year < 2000 || year > 2100 || month < 1 || month > 12)
        return false;
    static constexpr int days_per_month[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const int max_day = days_per_month[month - 1] + (month == 2 && leap ? 1 : 0);
    return day >= 1 && day <= max_day;
}
}  // namespace

RobotTimeService::RobotTimeService(Present present, MediaAction media_action)
    : present_(std::move(present)), media_action_(std::move(media_action)) {}
RobotTimeService::~RobotTimeService() { Stop(); }
bool RobotTimeService::Start() {
    Load();
    stopped_ = xSemaphoreCreateBinary();
    if (!stopped_)
        return false;
    if (media_action_) {
        media_queue_ = xQueueCreate(entries_.size(), sizeof(MediaJob));
        completion_queue_ = xQueueCreate(entries_.size(), sizeof(MediaCompletion));
        media_stopped_ = xSemaphoreCreateBinary();
        if (media_queue_ && completion_queue_ && media_stopped_ &&
            xTaskCreateWithCaps(MediaTask, "time_media", 6144, this, 1, &media_task_,
                                MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS) {
            ESP_LOGI("RobotTime", "Media schedule worker ready (PSRAM stack)");
        } else {
            ESP_LOGW("RobotTime", "Media schedule unavailable: PSRAM worker could not start");
            if (media_queue_)
                vQueueDelete(media_queue_);
            if (completion_queue_)
                vQueueDelete(completion_queue_);
            if (media_stopped_)
                vSemaphoreDelete(media_stopped_);
            media_queue_ = nullptr;
            completion_queue_ = nullptr;
            media_stopped_ = nullptr;
        }
    }
    if (xTaskCreate(
            [](void* arg) {
                auto* self = static_cast<RobotTimeService*>(arg);
                while (!self->stopping_) {
                    self->Tick();
                    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));
                }
                xSemaphoreGive(self->stopped_);
                vTaskDelete(nullptr);
            },
            "robot_time", 6144, this, 1, &task_) != pdPASS) {
        vSemaphoreDelete(stopped_);
        stopped_ = nullptr;
        if (media_task_) {
            MediaJob stop_job{};
            xQueueSend(media_queue_, &stop_job, portMAX_DELAY);
            xSemaphoreTake(media_stopped_, portMAX_DELAY);
            media_task_ = nullptr;
        }
        if (media_queue_)
            vQueueDelete(media_queue_);
        if (completion_queue_)
            vQueueDelete(completion_queue_);
        if (media_stopped_)
            vSemaphoreDelete(media_stopped_);
        media_queue_ = nullptr;
        completion_queue_ = nullptr;
        media_stopped_ = nullptr;
        return false;
    }
    return true;
}
void RobotTimeService::Stop() {
    stopping_ = true;
    if (task_) {
        xTaskNotifyGive(task_);
        xSemaphoreTake(stopped_, portMAX_DELAY);
        task_ = nullptr;
    }
    if (media_task_) {
        MediaJob stop_job{};
        xQueueSend(media_queue_, &stop_job, portMAX_DELAY);
        xSemaphoreTake(media_stopped_, portMAX_DELAY);
        media_task_ = nullptr;
    }
    if (media_queue_) {
        vQueueDelete(media_queue_);
        media_queue_ = nullptr;
    }
    if (completion_queue_) {
        vQueueDelete(completion_queue_);
        completion_queue_ = nullptr;
    }
    if (media_stopped_) {
        vSemaphoreDelete(media_stopped_);
        media_stopped_ = nullptr;
    }
    if (stopped_) {
        vSemaphoreDelete(stopped_);
        stopped_ = nullptr;
    }
}

void RobotTimeService::MediaTask(void* context) {
    auto* self = static_cast<RobotTimeService*>(context);
    MediaJob job{};
    while (xQueueReceive(self->media_queue_, &job, portMAX_DELAY) == pdTRUE) {
        if (job.id == 0)
            break;
        std::string error;
        const auto result = self->media_action_
                                ? self->media_action_(job.kind, job.media_id, job.draw_date, &error)
                                : MediaActionResult::Failed;
        if (std::strcmp(job.kind, "lottery") == 0) {
            MediaCompletion completion{};
            completion.id = job.id;
            completion.result = result;
            snprintf(completion.media_id, sizeof(completion.media_id), "%s", job.media_id);
            snprintf(completion.draw_date, sizeof(completion.draw_date), "%s", job.draw_date);
            if (!self->completion_queue_ ||
                xQueueSend(self->completion_queue_, &completion, 0) != pdTRUE)
                ESP_LOGE("RobotTime", "Cannot queue lottery completion for %s", job.title);
        }
        if (result == MediaActionResult::Complete)
            ESP_LOGI("RobotTime", "Scheduled %s completed: %s", job.kind, job.title);
        else if (result == MediaActionResult::Retry)
            ESP_LOGI("RobotTime", "Scheduled %s will retry: %s", job.kind, job.title);
        else
            ESP_LOGW("RobotTime", "Scheduled %s failed: %s (%s)", job.kind, job.title,
                     error.c_str());
    }
    xSemaphoreGive(self->media_stopped_);
    vTaskDeleteWithCaps(nullptr);
}

void RobotTimeService::CompleteMediaJob(const MediaCompletion& completion) {
    if (completion.id <= 0)
        return;
    std::lock_guard lock(mutex_);
    auto entry = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& item) {
        return item.id == completion.id && item.kind == "lottery" &&
               item.media_id == completion.media_id &&
               item.lottery_draw_date == completion.draw_date;
    });
    if (entry == entries_.end())
        return;
    entry->in_flight = false;
    if (completion.result == MediaActionResult::Retry && entry->retry_count < 3) {
        ++entry->retry_count;
        entry->due = ClockNow() + 10 * 60;
    } else if (entry->days) {
        entry->due = NextAlarm(*entry, ClockNow());
        entry->retry_count = 0;
        entry->lottery_draw_date.clear();
    } else {
        entry->enabled = false;
        if (completion.result == MediaActionResult::Retry) {
            entry->title = "Kết quả chưa có · " + entry->title;
            if (entry->title.size() > 96)
                entry->title.resize(96);
        }
        entry->lottery_draw_date.clear();
    }
    if (!Save())
        ESP_LOGE("RobotTime", "Cannot save lottery retry state");
}

cJSON* RobotTimeService::EntriesJson(const char* scope, bool include_details) const {
    auto* array = cJSON_CreateArray();
    std::array<const Entry*, 8> sorted{};
    std::size_t count = 0;
    const auto now = ClockNow();
    const auto today = LocalTime(now).substr(0, 10);
    const bool summary_scope =
        scope && (std::strcmp(scope, "today") == 0 || std::strcmp(scope, "next") == 0);
    for (const auto& entry : entries_) {
        if (!entry.id)
            continue;
        if (summary_scope && (IsMediaSchedule(entry.kind) || IsLotterySchedule(entry.kind)))
            continue;
        if (scope && std::strcmp(scope, "today") == 0 &&
            (!entry.enabled || LocalTime(entry.due).substr(0, 10) != today))
            continue;
        if (scope && std::strcmp(scope, "next") == 0 && (!entry.enabled || entry.due <= now))
            continue;
        sorted[count++] = &entry;
    }
    if (include_details) {
        const auto precedes = [](const Entry* left, const Entry* right) {
            if (left->enabled != right->enabled)
                return left->enabled;
            return left->due < right->due;
        };
        for (std::size_t index = 1; index < count; ++index) {
            const Entry* current = sorted[index];
            std::size_t position = index;
            while (position > 0 && precedes(current, sorted[position - 1])) {
                sorted[position] = sorted[position - 1];
                --position;
            }
            sorted[position] = current;
        }
    }
    const std::size_t limit =
        scope && std::strcmp(scope, "next") == 0 ? std::min<std::size_t>(1, count) : count;
    for (std::size_t index = 0; index < limit; ++index) {
        const auto* entry = sorted[index];
        const auto& e = *entry;
        auto* j = cJSON_CreateObject();
        cJSON_AddNumberToObject(j, "id", e.id);
        cJSON_AddStringToObject(j, "kind", e.kind.c_str());
        cJSON_AddStringToObject(j, "title", e.title.c_str());
        if (!e.media_id.empty())
            cJSON_AddStringToObject(j, "media_id", e.media_id.c_str());
        cJSON_AddBoolToObject(j, "enabled", e.enabled);
        cJSON_AddNumberToObject(j, "due", e.due);
        cJSON_AddNumberToObject(j, "hour", e.hour);
        cJSON_AddNumberToObject(j, "minute", e.minute);
        cJSON_AddNumberToObject(j, "days", e.days);
        if (e.retry_count)
            cJSON_AddNumberToObject(j, "retry_count", e.retry_count);
        if (!e.lottery_draw_date.empty())
            cJSON_AddStringToObject(j, "lottery_draw_date", e.lottery_draw_date.c_str());
        if (e.arrival_stage)
            cJSON_AddNumberToObject(j, "arrival_stage", e.arrival_stage);
        if (e.arrival_stage == 3) {
            cJSON_AddNumberToObject(j, "travel", e.travel);
            cJSON_AddNumberToObject(j, "prepare", e.prepare);
            cJSON_AddNumberToObject(j, "buffer", e.buffer);
        }
        if (include_details) {
            cJSON_AddStringToObject(j, "due_local", LocalTime(e.due).c_str());
            cJSON_AddBoolToObject(j, "recurring", e.days != 0);
        }
        cJSON_AddItemToArray(array, j);
    }
    return array;
}
bool RobotTimeService::Save() {
    const auto json = Print(EntriesJson(nullptr, false));
    if (json.empty() || json.front() != '[') {
        storage_ok_ = false;
        return false;
    }
    nvs_handle_t handle;
    esp_err_t result = nvs_open("robot_time", NVS_READWRITE, &handle);
    if (result == ESP_OK) {
        result = nvs_set_str(handle, "entries_v1", json.c_str());
        if (result == ESP_OK)
            result = nvs_commit(handle);
        nvs_close(handle);
    }
    storage_ok_ = result == ESP_OK;
    if (!storage_ok_)
        ESP_LOGE("RobotTime", "Cannot persist schedules: %s", esp_err_to_name(result));
    return storage_ok_;
}
void RobotTimeService::Load() {
    nvs_handle_t handle;
    auto err = nvs_open("robot_time", NVS_READONLY, &handle);
    if (err == ESP_ERR_NVS_NOT_FOUND)
        return;
    if (err != ESP_OK) {
        storage_ok_ = false;
        return;
    }
    size_t size = 0;
    err = nvs_get_str(handle, "entries_v1", nullptr, &size);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        nvs_close(handle);
        return;
    }
    if (err != ESP_OK || size > 4096 || size < 3) {
        storage_ok_ = false;
        nvs_close(handle);
        return;
    }
    std::string raw(size, '\0');
    err = nvs_get_str(handle, "entries_v1", raw.data(), &size);
    nvs_close(handle);
    auto* root = err == ESP_OK ? cJSON_Parse(raw.c_str()) : nullptr;
    storage_ok_ = cJSON_IsArray(root) && cJSON_GetArraySize(root) <= 8;
    if (storage_ok_) {
        int index = 0;
        cJSON* j;
        cJSON_ArrayForEach (j, root) {
            Entry e;
            e.id = Number(j, "id", -1, 1, 8);
            e.hour = Number(j, "hour", -1, 0, 23);
            e.minute = Number(j, "minute", -1, 0, 59);
            e.days = Number(j, "days", -1, 0, 127);
            e.title = Text(j, "title");
            e.arrival_stage = Number(j, "arrival_stage", 0, 0, 3);
            e.travel = Number(j, "travel", 0, 0, 720);
            e.prepare = Number(j, "prepare", 0, 0, 720);
            e.buffer = Number(j, "buffer", 0, 0, 180);
            e.retry_count = Number(j, "retry_count", 0, 0, 3);
            const auto kind = Text(j, "kind");
            auto* due = cJSON_GetObjectItemCaseSensitive(j, "due");
            e.kind = kind;
            e.media_id = Text(j, "media_id");
            e.lottery_draw_date = Text(j, "lottery_draw_date");
            const bool media = kind == "radio" || kind == "tv";
            const bool lottery = kind == "lottery";
            if (e.id < 0 || e.hour < 0 || e.minute < 0 || e.days < 0 || e.arrival_stage < 0 ||
                !ValidTitle(e.title) ||
                (kind != "alarm" && kind != "reminder" && !media && !lottery) ||
                ((media || lottery) && !ValidMediaId(e.media_id)) ||
                (!media && !lottery && !e.media_id.empty()) ||
                (lottery && !ValidLotterySelection(e.media_id)) ||
                (!e.lottery_draw_date.empty() && !ValidIsoDate(e.lottery_draw_date)) ||
                (lottery && e.retry_count > 0 && e.lottery_draw_date.empty()) ||
                !cJSON_IsNumber(due) || !std::isfinite(due->valuedouble) ||
                due->valuedouble < kValidTime || due->valuedouble > 4102444800LL ||
                std::any_of(entries_.begin(), entries_.end(),
                            [&](const Entry& x) { return x.id == e.id; })) {
                storage_ok_ = false;
                break;
            }
            e.enabled = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(j, "enabled"));
            e.due = static_cast<int64_t>(due->valuedouble);
            entries_[index++] = std::move(e);
        }
    }
    if (!storage_ok_)
        entries_ = {};
    cJSON_Delete(root);
}
int64_t RobotTimeService::NextAlarm(const Entry& e, int64_t after) const {
    const int64_t day = (after + kZone) / 86400;
    for (int offset = 0; offset <= 7; ++offset) {
        int64_t due = (day + offset) * 86400 - kZone + e.hour * 3600 + e.minute * 60;
        int weekday = static_cast<int>((day + offset + 4) % 7);
        if (due > after && (!e.days || (e.days & (1 << weekday))))
            return due;
    }
    return 0;
}
void RobotTimeService::PushAlert(int id, const std::string& title, const char* mode,
                                 TimeRingtone ringtone, int seconds) {
    if (alerts_.size() >= 10)
        alerts_.pop_front();
    alerts_.push_back({id, title, mode, 0, ++alert_serial_, seconds, ringtone});
    next_sound_ = 0;
}
bool RobotTimeService::DismissAlert() {
    std::lock_guard lock(mutex_);
    if (alerts_.empty())
        return false;
    alerts_.pop_front();
    next_sound_ = 0;
    if (task_)
        xTaskNotifyGive(task_);
    return true;
}

std::string RobotTimeService::Status(const char* error, const char* scope) const {
    auto* j = cJSON_CreateObject();
    cJSON_AddBoolToObject(j, "ok", error == nullptr);
    if (error)
        cJSON_AddStringToObject(j, "error", error);
    cJSON_AddBoolToObject(j, "available", task_ != nullptr && !stopping_);
    cJSON_AddBoolToObject(j, "media_schedule_available",
                          media_task_ != nullptr && media_queue_ != nullptr &&
                              completion_queue_ != nullptr && !stopping_);
    const auto now = ClockNow();
    cJSON_AddBoolToObject(j, "clock_ready", now >= kValidTime);
    cJSON_AddBoolToObject(j, "storage_ok", storage_ok_);
    cJSON_AddStringToObject(j, "timezone", "Asia/Ho_Chi_Minh (UTC+07:00)");
    cJSON_AddStringToObject(j, "now", LocalTime(now).c_str());
    auto* lunar = cJSON_CreateObject();
    bool lunar_ready = false;
    if (now >= kValidTime) {
        const time_t local_epoch = static_cast<time_t>(now + kZone);
        tm local_date{};
        if (gmtime_r(&local_epoch, &local_date)) {
            const int year = local_date.tm_year + 1900;
            const int month = local_date.tm_mon + 1;
            const int day = local_date.tm_mday;
            const int key = year * 10000 + month * 100 + day;
            if (key != lunar_cache_key_) {
                lunar_cache_key_ = key;
                lunar_cache_valid_ = SolarToVietnameseLunarDate(day, month, year, &lunar_cache_);
            }
            lunar_ready = lunar_cache_valid_;
        }
    }
    cJSON_AddBoolToObject(lunar, "available", lunar_ready);
    if (lunar_ready) {
        cJSON_AddNumberToObject(lunar, "day", lunar_cache_.day);
        cJSON_AddNumberToObject(lunar, "month", lunar_cache_.month);
        cJSON_AddNumberToObject(lunar, "year", lunar_cache_.year);
        cJSON_AddBoolToObject(lunar, "leap_month", lunar_cache_.leap_month);
        char label[64];
        snprintf(label, sizeof(label), "Ngày %d tháng %d%s năm %d âm lịch", lunar_cache_.day,
                 lunar_cache_.month, lunar_cache_.leap_month ? " nhuận" : "", lunar_cache_.year);
        cJSON_AddStringToObject(lunar, "label", label);
    }
    cJSON_AddItemToObject(j, "lunar", lunar);
    cJSON_AddItemToObject(j, "entries", EntriesJson(scope));
    cJSON_AddBoolToObject(j, "running", running_);
    cJSON_AddBoolToObject(j, "paused", paused_);
    cJSON_AddBoolToObject(j, "visible", visible_);
    cJSON_AddStringToObject(j, "mode", pomodoro_ ? (rest_ ? "break" : "focus") : "countdown");
    cJSON_AddStringToObject(j, "title", timer_title_.c_str());
    cJSON_AddNumberToObject(
        j, "remaining",
        running_ ? std::max<int64_t>(0, paused_ ? remaining_ : deadline_ - Mono()) : 0);
    cJSON_AddNumberToObject(j, "round", round_);
    cJSON_AddNumberToObject(j, "rounds", rounds_);
    cJSON_AddStringToObject(j, "alert", alerts_.empty() ? "" : alerts_.front().title.c_str());
    return Print(j);
}

UpcomingScheduleList RobotTimeService::UpcomingSchedules(bool today_only) {
    std::lock_guard lock(mutex_);
    UpcomingScheduleList result;
    const int64_t now = ClockNow();
    if (now < kValidTime)
        return result;

    result.clock_ready = true;
    const std::string today = today_only ? LocalTime(now).substr(0, 10) : "";
    std::array<std::pair<int64_t, const Entry*>, 8> upcoming{};
    size_t count = 0;
    for (const auto& entry : entries_) {
        if (!entry.id || !entry.enabled)
            continue;
        if (IsMediaSchedule(entry.kind) || IsLotterySchedule(entry.kind))
            continue;
        const int64_t due = entry.days != 0 && entry.due <= now ? NextAlarm(entry, now) : entry.due;
        if (due <= now)
            continue;
        upcoming[count++] = {due, &entry};
    }
    for (size_t index = 1; index < count; ++index) {
        const auto event = upcoming[index];
        size_t position = index;
        while (position > 0 && upcoming[position - 1].first > event.first) {
            upcoming[position] = upcoming[position - 1];
            --position;
        }
        upcoming[position] = event;
    }
    result.events.reserve(count);
    for (size_t index = 0; index < count; ++index) {
        const auto& [due, entry] = upcoming[index];
        const std::string local = LocalTime(due);
        if (local.size() < 16 || (today_only && local.compare(0, 10, today) != 0))
            continue;
        std::string prepare_at;
        if (today_only && due - now > 15 * 60) {
            prepare_at = LocalTime(due - 15 * 60).substr(0, 16);
            if (prepare_at.size() == 16)
                prepare_at[10] = 'T';
            else
                prepare_at.clear();
        }
        result.events.push_back({local.substr(8, 2) + "/" + local.substr(5, 2),
                                 local.substr(11, 5), entry->title, std::move(prepare_at)});
    }
    return result;
}

std::string RobotTimeService::ArrivalCommand(const cJSON* command, const std::string& op) {
    const auto now = ClockNow();
    const bool save = op == "arrival_save";
    const bool preview = op == "arrival_preview";
    if (!save && !preview && op != "arrival_cancel" && op != "arrival_done")
        return Status("Thao tác Kịp giờ không hợp lệ");
    if ((save || preview) && now < kValidTime)
        return Status("Chưa đồng bộ giờ Việt Nam");

    static const char* const labels[] = {"Chuẩn bị", "Xuất phát", "Có mặt"};
    const auto is_arrival = [](const Entry& e) { return e.id && e.arrival_stage != 0; };
    std::array<int64_t, 3> due{};
    std::string title;
    int travel = 0, prepare = 0, buffer = 0;
    if (save || preview) {
        title = Text(command, "title");
        travel = Number(command, "travel", -1, 1, 720);
        prepare = Number(command, "prepare", -1, 1, 720);
        buffer = Number(command, "buffer", 0, 0, 180);
        if (title.empty() || title.size() > 72 || !ValidTitle(title) || travel < 1 ||
            prepare < 1 || buffer < 0 || !ParseLocalDateTime(Text(command, "at"), &due[2]))
            return Status("Cần tên, giờ có mặt và thời lượng chuẩn bị/di chuyển hợp lệ");
        due[1] = due[2] - static_cast<int64_t>(travel + buffer) * 60;
        due[0] = due[1] - static_cast<int64_t>(prepare) * 60;
    }

    if (!preview) {
        if (!task_ || stopping_)
            return Status("Bộ hẹn giờ chưa sẵn sàng");
        const int stage = op == "arrival_done" ? Number(command, "stage", -1, 1, 2) : 0;
        if (stage < 0)
            return Status("Chọn mốc chuẩn bị hoặc xuất phát");
        if (save) {
            if (due[2] <= now)
                return Status("Giờ cần có mặt đã qua");
            const auto needed = std::count_if(due.begin(), due.end(),
                                               [now](int64_t when) { return when > now; });
            const auto slots = std::count_if(entries_.begin(), entries_.end(),
                                             [&](const Entry& e) { return !e.id || is_arrival(e); });
            if (needed > slots)
                return Status("Không đủ chỗ trống trong 8 lịch để lưu kế hoạch");
        }

        const auto previous = entries_;
        for (auto& entry : entries_) {
            if (!is_arrival(entry))
                continue;
            if (stage == 0)
                entry = {};
            else if (entry.arrival_stage == stage)
                entry.enabled = false;
        }
        if (save) {
            for (size_t i = 0; i < due.size(); ++i) {
                if (due[i] <= now)
                    continue;
                auto slot = std::find_if(entries_.begin(), entries_.end(),
                                         [](const Entry& e) { return !e.id; });
                int id = 1;
                while (std::any_of(entries_.begin(), entries_.end(),
                                   [id](const Entry& e) { return e.id == id; }))
                    ++id;
                time_t local_epoch = due[i] + kZone;
                tm local{};
                gmtime_r(&local_epoch, &local);
                Entry entry;
                entry.id = id;
                entry.hour = local.tm_hour;
                entry.minute = local.tm_min;
                entry.enabled = true;
                entry.due = due[i];
                entry.title = std::string(labels[i]) + ": " + title;
                entry.kind = "reminder";
                entry.arrival_stage = static_cast<int>(i + 1);
                entry.travel = travel;
                entry.prepare = prepare;
                entry.buffer = buffer;
                *slot = std::move(entry);
            }
        }
        if (!Save()) {
            entries_ = previous;
            return Status("Không lưu được thay đổi kế hoạch");
        }
        std::erase_if(alerts_, [&](const Alert& alert) {
            return std::any_of(previous.begin(), previous.end(), [&](const Entry& e) {
                return is_arrival(e) && e.id == alert.id && (stage == 0 || e.arrival_stage == stage);
            });
        });
        if (!save)
            return Status();
    }

    auto* response = cJSON_CreateObject();
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddBoolToObject(response, "saved", save);
    cJSON_AddStringToObject(response, "title", title.c_str());
    auto* milestones = cJSON_AddArrayToObject(response, "milestones");
    for (size_t i = 0; i < due.size(); ++i) {
        if (auto* item = milestones ? cJSON_CreateObject() : nullptr) {
            cJSON_AddStringToObject(item, "label", labels[i]);
            cJSON_AddStringToObject(item, "local", LocalTime(due[i]).c_str());
            cJSON_AddBoolToObject(item, "past", due[i] <= now);
            cJSON_AddNumberToObject(item, "minutes_left",
                                    std::max<int64_t>(0, (due[i] - now + 59) / 60));
            cJSON_AddItemToArray(milestones, item);
        }
    }
    return Print(response);
}

std::string RobotTimeService::Command(const cJSON* j) {
    std::lock_guard lock(mutex_);
    const auto op = Text(j, "op");
    if (op.starts_with("focus_"))
        return FocusNoteCommand(j, op);
    if (op.starts_with("arrival_"))
        return ArrivalCommand(j, op);
    if (op == "status" || op == "list")
        return Status();
    if (op == "lunar_to_solar") {
        const int day = Number(j, "day", -1, 1, 30);
        const int month = Number(j, "month", -1, 1, 12);
        const int year = Number(j, "year", -1, 1900, 2100);
        const auto* leap = cJSON_GetObjectItemCaseSensitive(j, "leap_month");
        auto* response = cJSON_CreateObject();
        int matches = 0;
        if (day > 0 && month > 0 && year >= 1900 && (!leap || cJSON_IsBool(leap))) {
            for (bool leap_month : {false, true}) {
                if (leap && cJSON_IsTrue(leap) != leap_month)
                    continue;
                int solar_day = 0, solar_month = 0, solar_year = 0;
                if (!VietnameseLunarToSolarDate(day, month, year, leap_month, &solar_day,
                                               &solar_month, &solar_year))
                    continue;
                char date[16];
                snprintf(date, sizeof(date), "%04d-%02d-%02d", solar_year, solar_month, solar_day);
                cJSON_AddStringToObject(response, leap_month ? "leap_date" : "regular_date", date);
                if (++matches == 1)
                    cJSON_AddStringToObject(response, "solar_date", date);
            }
        }
        cJSON_AddBoolToObject(response, "ok", matches > 0);
        if (matches == 2)
            cJSON_DeleteItemFromObjectCaseSensitive(response, "solar_date");
        if (matches == 0)
            cJSON_AddStringToObject(response, "error", "Ngày âm lịch đã chọn không tồn tại.");
        return Print(response);
    }
    if (op == "lunar_date") {
        const int day = Number(j, "day", -1, 1, 31);
        const int month = Number(j, "month", -1, 1, 12);
        const int year = Number(j, "year", -1, 1900, 2100);
        VietnameseLunarDate lunar;
        if (day < 1 || month < 1 || year < 1900 ||
            !SolarToVietnameseLunarDate(day, month, year, &lunar)) {
            auto* response = cJSON_CreateObject();
            cJSON_AddBoolToObject(response, "ok", false);
            cJSON_AddStringToObject(response, "error",
                                    "Ngày dương lịch không hợp lệ hoặc nằm ngoài phạm vi 1900–2100.");
            return Print(response);
        }
        auto* response = cJSON_CreateObject();
        cJSON_AddBoolToObject(response, "ok", true);
        char solar_date[40];
        snprintf(solar_date, sizeof(solar_date), "%04d-%02d-%02d", year, month, day);
        cJSON_AddStringToObject(response, "solar_date", solar_date);
        auto* lunar_json = cJSON_CreateObject();
        cJSON_AddBoolToObject(lunar_json, "available", true);
        cJSON_AddNumberToObject(lunar_json, "day", lunar.day);
        cJSON_AddNumberToObject(lunar_json, "month", lunar.month);
        cJSON_AddNumberToObject(lunar_json, "year", lunar.year);
        cJSON_AddBoolToObject(lunar_json, "leap_month", lunar.leap_month);
        char label[64];
        snprintf(label, sizeof(label), "Ngày %d tháng %d%s năm %d âm lịch", lunar.day, lunar.month,
                 lunar.leap_month ? " nhuận" : "", lunar.year);
        cJSON_AddStringToObject(lunar_json, "label", label);
        cJSON_AddItemToObject(response, "lunar", lunar_json);
        return Print(response);
    }
    if (op == "today" || op == "next") {
        if (ClockNow() < kValidTime)
            return Status("Chưa đồng bộ giờ mạng", op == "today" ? "today" : "next");
        return Status(nullptr, op == "today" ? "today" : "next");
    }
    if (!task_ || stopping_)
        return Status("Bộ hẹn giờ chưa sẵn sàng");
    if (op == "add") {
        if (ClockNow() < kValidTime)
            return Status("Chưa đồng bộ giờ mạng; hãy kết nối Wi-Fi trước");
        auto slot =
            std::find_if(entries_.begin(), entries_.end(), [](const Entry& e) { return !e.id; });
        if (slot == entries_.end())
            return Status("Đã đủ 8 lịch; hãy xóa lịch không dùng");
        Entry e;
        e.id = 1;
        while (std::any_of(entries_.begin(), entries_.end(),
                           [&](const Entry& x) { return x.id == e.id; }))
            ++e.id;
        e.enabled = true;
        e.title = Text(j, "title");
        if (!ValidTitle(e.title))
            return Status("Nội dung tối đa 96 byte UTF-8, không có ký tự điều khiển");
        const auto kind = Text(j, "kind");
        const bool alarm = kind == "alarm";
        const bool media = kind == "radio" || kind == "tv";
        const bool lottery = kind == "lottery";
        if (!alarm && kind != "reminder" && !media && !lottery)
            return Status("kind phải là alarm, reminder, radio, tv hoặc lottery");
        e.kind = kind;
        if (media || lottery) {
            e.media_id = Text(j, "media_id");
            if (!media_task_ || !media_queue_ || !completion_queue_)
                return Status("Lịch phát chưa sẵn sàng trên robot");
            if (!ValidMediaId(e.media_id))
                return Status("ID nội dung lịch không hợp lệ");
            if (lottery && !ValidLotterySelection(e.media_id))
                return Status("Chọn miền Bắc, miền Trung, miền Nam hoặc Vietlott Mega/Power");
        }
        if (e.title.empty())
            e.title = alarm ? "Báo thức"
                            : (kind == "radio" ? "Radio"
                               : kind == "tv"  ? "Live TV"
                               : lottery       ? "Kết quả xổ số"
                                               : "Nhắc việc");
        if (alarm) {
            e.hour = Number(j, "hour", -1, 0, 23);
            e.minute = Number(j, "minute", -1, 0, 59);
            e.days = Number(j, "days", 0, 0, 127);
            if (e.hour < 0 || e.minute < 0 || e.days < 0)
                return Status("Giờ/phút/ngày lặp không hợp lệ");
            e.due = NextAlarm(e, ClockNow());
        } else if (lottery) {
            e.hour = Number(j, "hour", -1, 0, 23);
            e.minute = Number(j, "minute", -1, 0, 59);
            e.days = Number(j, "days", 0, 0, 127);
            if (e.hour < 0 || e.minute < 0 || e.days < 1)
                return Status("Lịch xổ số cần giờ hợp lệ và ít nhất một thứ trong tuần");
            e.due = NextAlarm(e, ClockNow());
            if (e.due <= ClockNow())
                return Status("Không tính được lần tra cứu xổ số kế tiếp");
        } else {
            e.days = Number(j, "days", 0, 0, 127);
            if (e.days < 0)
                return Status("Ngày lặp không hợp lệ (0–127)");
            const auto at = Text(j, "at");
            int y, m, d, h, min, used = 0;
            if (at.size() != 16 ||
                sscanf(at.c_str(), "%d-%d-%dT%d:%d%n", &y, &m, &d, &h, &min, &used) != 5 ||
                used != static_cast<int>(at.size()) || y < 2024 || y > 2099 || m < 1 || m > 12 ||
                d < 1 || d > 31 || h < 0 || h > 23 || min < 0 || min > 59)
                return Status("Thời điểm cần dạng YYYY-MM-DDTHH:MM, giờ Việt Nam");
            e.due = CalendarUtc(y, m, d, h, min);
            char expected[24];
            snprintf(expected, sizeof(expected), "%04d-%02d-%02d %02d:%02d", y, m, d, h, min);
            if (LocalTime(e.due).substr(0, 16) != expected || e.due <= ClockNow())
                return Status("Ngày không hợp lệ hoặc đã qua");
        }
        if (!alarm && !lottery) {
            const int64_t requested_due = e.due;
            time_t local_due = requested_due + kZone;
            tm local{};
            gmtime_r(&local_due, &local);
            e.hour = local.tm_hour;
            e.minute = local.tm_min;
            if (e.days)
                e.due = NextAlarm(e, requested_due - 60);
        }
        *slot = e;
        if (!Save()) {
            *slot = {};
            return Status("Không lưu được NVS; lịch chưa được tạo");
        }
    } else if (op == "rename" || op == "reschedule" || op == "repeat" || op == "skip") {
        const int id = Number(j, "id", -1, 1, 8);
        auto it = std::find_if(entries_.begin(), entries_.end(),
                               [&](const Entry& e) { return e.id == id; });
        if (it == entries_.end())
            return Status("Không tìm thấy lịch");
        if (it->arrival_stage)
            return Status("Dùng mục Kịp giờ để chỉnh cả kế hoạch");
        const auto old = *it;
        const int64_t now = ClockNow();
        if (op != "rename" && now < kValidTime)
            return Status("Chưa đồng bộ giờ mạng");
        bool clear_alert = false;
        if (op == "rename") {
            auto title = Text(j, "title");
            if (title.empty() || !ValidTitle(title))
                return Status("Tên lịch không hợp lệ; tối đa 96 byte UTF-8");
            it->title = std::move(title);
        } else if (op == "reschedule") {
            if (it->kind == "alarm") {
                const int hour = Number(j, "hour", -1, 0, 23);
                const int minute = Number(j, "minute", -1, 0, 59);
                if (hour < 0 || minute < 0)
                    return Status("Giờ/phút báo thức không hợp lệ");
                it->hour = hour;
                it->minute = minute;
                it->due = NextAlarm(*it, now);
            } else {
                int64_t requested_due;
                if (!ParseLocalDateTime(Text(j, "at"), &requested_due) || requested_due <= now)
                    return Status("Thời điểm không hợp lệ hoặc đã qua");
                time_t local_due = requested_due + kZone;
                tm local{};
                gmtime_r(&local_due, &local);
                it->hour = local.tm_hour;
                it->minute = local.tm_min;
                it->due = it->days ? NextAlarm(*it, requested_due - 60) : requested_due;
            }
            it->enabled = true;
            clear_alert = true;
        } else if (op == "repeat") {
            if (std::any_of(alerts_.begin(), alerts_.end(),
                            [id](const Alert& a) { return a.id == id; }))
                return Status("Lịch đang báo; hãy xác nhận hoặc nhắc lại trước");
            const int days = Number(j, "days", -1, 0, 127);
            if (days < 0)
                return Status("Ngày lặp không hợp lệ (0–127)");
            it->days = days;
            if (days) {
                const int64_t anchor = std::max(now, it->due - 60);
                it->due = NextAlarm(*it, anchor);
            } else if (it->due <= now) {
                *it = old;
                return Status("Lịch đã qua; hãy đổi giờ trước khi bỏ lặp");
            }
        } else {
            if (!it->days)
                return Status("Chỉ lịch lặp mới có lần kế tiếp để bỏ qua");
            if (!it->enabled)
                return Status("Lịch đang tắt; hãy bật lịch trước khi bỏ qua lần tới");
            if (std::any_of(alerts_.begin(), alerts_.end(),
                            [id](const Alert& a) { return a.id == id; }))
                return Status("Lịch đang báo; hãy xác nhận hoặc nhắc lại trước");
            it->due = NextAlarm(*it, std::max(now, it->due));
        }
        if (!Save()) {
            *it = old;
            return Status("Không lưu được thay đổi lịch vào NVS");
        }
        if (clear_alert)
            std::erase_if(alerts_, [id](const Alert& a) { return a.id == id; });
        if (op == "rename")
            for (auto& alert : alerts_)
                if (alert.id == id)
                    alert.title = it->title;
    } else if (op == "enable" || op == "disable") {
        int id = Number(j, "id", -1, 1, 8);
        auto it = std::find_if(entries_.begin(), entries_.end(),
                               [&](const Entry& e) { return e.id == id; });
        if (it == entries_.end())
            return Status("Không tìm thấy lịch");
        if (it->arrival_stage)
            return Status("Dùng mục Kịp giờ để chỉnh cả kế hoạch");
        auto old = *it;
        if (op == "enable") {
            if (ClockNow() < kValidTime)
                return Status("Chưa đồng bộ giờ");
            if (it->kind == "alarm" || it->days)
                it->due = NextAlarm(*it, ClockNow());
            else if (it->due <= ClockNow())
                return Status("Lịch đã qua; hãy tạo lịch mới");
        }
        it->enabled = op == "enable";
        if (!Save()) {
            *it = old;
            return Status("Không lưu được NVS");
        }
        if (!it->enabled)
            std::erase_if(alerts_, [id](const Alert& a) { return a.id == id; });
    } else if (op == "delete") {
        int id = Number(j, "id", -1, 1, 8);
        auto it = std::find_if(entries_.begin(), entries_.end(),
                               [&](const Entry& e) { return e.id == id; });
        if (it == entries_.end())
            return Status("Không tìm thấy lịch");
        if (it->arrival_stage)
            return Status("Dùng mục Kịp giờ để chỉnh cả kế hoạch");
        const auto old = *it;
        *it = {};
        if (!Save()) {
            *it = old;
            return Status("Không lưu được NVS");
        }
        std::erase_if(alerts_, [id](const Alert& a) { return a.id == id; });
    } else if (op == "countdown" || op == "pomodoro") {
        if (running_)
            return Status("Đang có phiên hẹn giờ; hãy dừng phiên trước");
        int seconds = Number(j, "seconds", 300, 1, 86400);
        int focus = Number(j, "focus_minutes", 25, 1, 180);
        int rest = Number(j, "break_minutes", 5, 1, 60);
        int longer = Number(j, "long_break_minutes", 15, 1, 120);
        int rounds = Number(j, "rounds", 4, 1, 12);
        auto title = Text(j, "title");
        const auto* silent = cJSON_GetObjectItemCaseSensitive(j, "silent");
        if (op == "pomodoro" && silent && !cJSON_IsBool(silent))
            return Status("Tùy chọn im lặng phải bật hoặc tắt");
        if (seconds < 0 || focus < 0 || rest < 0 || longer < 0 || rounds < 0 || !ValidTitle(title))
            return Status("Thời lượng, số vòng hoặc nội dung không hợp lệ");
        focus_ = focus * 60;
        short_break_ = rest * 60;
        long_break_ = longer * 60;
        rounds_ = rounds;
        round_ = 1;
        rest_ = false;
        paused_ = false;
        pomodoro_ = op == "pomodoro";
        silent_pomodoro_ = pomodoro_ && cJSON_IsTrue(silent);
        total_ = pomodoro_ ? focus_ : seconds;
        deadline_ = Mono() + total_;
        timer_title_ = title.empty() ? (pomodoro_ ? "Một việc mỗi lúc" : "Đếm ngược") : title;
        running_ = true;
        visible_ = true;
    } else if (op == "pause") {
        if (!running_ || paused_)
            return Status("Không có phiên đang chạy để tạm dừng");
        remaining_ = std::max<int64_t>(0, deadline_ - Mono());
        paused_ = true;
    } else if (op == "resume") {
        if (!running_ || !paused_)
            return Status("Không có phiên đang tạm dừng");
        deadline_ = Mono() + remaining_;
        paused_ = false;
    } else if (op == "stop") {
        running_ = false;
        paused_ = false;
        std::erase_if(alerts_, [](const Alert& a) { return a.id == 0; });
    } else if (op == "hide" || op == "show") {
        visible_ = op == "show";
    } else if (op == "dismiss") {
        if (!alerts_.empty())
            alerts_.pop_front();
    } else if (op == "snooze") {
        const int minutes = Number(j, "minutes", 5, 1, 60);
        if (minutes < 1)
            return Status("Thời gian nhắc lại phải từ 1 đến 60 phút");
        if (alerts_.empty())
            return Status("Không có thông báo để nhắc lại");
        if (ClockNow() < kValidTime)
            return Status("Chưa đồng bộ giờ");
        auto slot =
            std::find_if(entries_.begin(), entries_.end(), [](const Entry& e) { return !e.id; });
        if (slot == entries_.end())
            return Status("Đã đủ 8 lịch; hãy xóa lịch không dùng");
        Entry e;
        e.id = 1;
        e.enabled = true;
        e.title = alerts_.front().title;
        while (std::any_of(entries_.begin(), entries_.end(),
                           [&](const Entry& x) { return x.id == e.id; }))
            ++e.id;
        e.due = ClockNow() + minutes * 60;
        *slot = e;
        if (!Save()) {
            *slot = {};
            return Status("Không lưu được nhắc lại");
        }
        alerts_.pop_front();
    } else
        return Status("Lệnh hẹn giờ không hợp lệ");
    if (task_)
        xTaskNotifyGive(task_);
    return Status();
}

void RobotTimeService::Tick() {
    // NVS/flash access must run on this internal-stack task, not the network
    // worker whose stack is allocated in PSRAM.
    MediaCompletion completion{};
    while (completion_queue_ && xQueueReceive(completion_queue_, &completion, 0) == pdTRUE)
        CompleteMediaJob(completion);

    {
        std::lock_guard lock(mutex_);
        int64_t now = ClockNow(), mono = Mono();
        bool changed = false;
        if (now >= kValidTime)
            for (auto& e : entries_) {
                if (!e.id || !e.enabled || e.due > now)
                    continue;
                if (e.kind == "radio" || e.kind == "tv") {
                    if (now - e.due <= 30) {
                        if (media_queue_) {
                            MediaJob job{};
                            job.id = e.id;
                            snprintf(job.kind, sizeof(job.kind), "%s", e.kind.c_str());
                            snprintf(job.media_id, sizeof(job.media_id), "%s", e.media_id.c_str());
                            snprintf(job.title, sizeof(job.title), "%s", e.title.c_str());
                            if (xQueueSend(media_queue_, &job, 0) != pdTRUE)
                                ESP_LOGW("RobotTime", "Media schedule queue full; skipped %s",
                                         e.title.c_str());
                        } else {
                            ESP_LOGW("RobotTime", "Media schedule worker unavailable; skipped %s",
                                     e.title.c_str());
                        }
                    } else {
                        ESP_LOGW("RobotTime", "Missed media schedule; skipped %s", e.title.c_str());
                    }
                } else if (e.kind == "lottery") {
                    if (now - e.due > 600) {
                        ESP_LOGW("RobotTime", "Missed lottery lookup; skipped %s", e.title.c_str());
                        if (e.days)
                            e.due = NextAlarm(e, now);
                        else
                            e.enabled = false;
                        e.retry_count = 0;
                        e.lottery_draw_date.clear();
                        changed = true;
                    } else if (!e.in_flight && media_queue_) {
                        MediaJob job{};
                        job.id = e.id;
                        snprintf(job.kind, sizeof(job.kind), "%s", e.kind.c_str());
                        snprintf(job.media_id, sizeof(job.media_id), "%s", e.media_id.c_str());
                        snprintf(job.title, sizeof(job.title), "%s", e.title.c_str());
                        if (e.lottery_draw_date.empty()) {
                            const auto local = LocalTime(e.due);
                            if (local.size() >= 10)
                                e.lottery_draw_date = local.substr(0, 10);
                        }
                        if (!ValidIsoDate(e.lottery_draw_date))
                            continue;
                        snprintf(job.draw_date, sizeof(job.draw_date), "%s",
                                 e.lottery_draw_date.c_str());
                        if (xQueueSend(media_queue_, &job, 0) == pdTRUE) {
                            e.in_flight = true;
                            changed = true;
                        }
                    }
                } else if (now - e.due <= 600) {
                    const bool alarm = e.kind == "alarm";
                    PushAlert(e.id, e.title, alarm ? "alarm" : "reminder",
                              alarm ? TimeRingtone::Alarm : TimeRingtone::Reminder);
                }
                if (e.kind != "lottery") {
                    if (e.days)
                        e.due = NextAlarm(e, now);
                    else
                        e.enabled = false;
                    changed = true;
                }
            }
        if (changed)
            Save();  // Scheduler task owns persistence; audio/UI paths never write NVS.
        if (running_ && !paused_ && mono >= deadline_) {
            if (!pomodoro_) {
                running_ = false;
                PushAlert(0, timer_title_, "countdown", TimeRingtone::Countdown);
            } else if (rest_ && round_ >= rounds_) {
                running_ = false;
                PushAlert(0, "Hoàn thành phiên Pomodoro!", "focus",
                          silent_pomodoro_ ? TimeRingtone::None : TimeRingtone::PomodoroComplete,
                          silent_pomodoro_ ? 6 : 120);
            } else {
                if (rest_) {
                    ++round_;
                    rest_ = false;
                    total_ = focus_;
                } else {
                    rest_ = true;
                    total_ = round_ >= rounds_ ? long_break_ : short_break_;
                }
                deadline_ = mono + total_;
                PushAlert(0, rest_ ? "Đến giờ nghỉ ngơi" : "Bắt đầu tập trung",
                          rest_ ? "break" : "focus",
                          silent_pomodoro_ ? TimeRingtone::None
                                           : rest_ ? TimeRingtone::BreakStart : TimeRingtone::FocusStart,
                          6);
            }
        }
        while (!alerts_.empty() && alerts_.front().until != 0 && mono >= alerts_.front().until)
            alerts_.pop_front();
        if (!alerts_.empty() && alerts_.front().until == 0)
            alerts_.front().until = mono + alerts_.front().duration;
        view_ = {};
        if (silent_pomodoro_ && running_ && !paused_)
            view_.focus_light = rest_ ? TimeView::FocusLight::Break : TimeView::FocusLight::Focus;
        else if (silent_pomodoro_ && !running_ && !alerts_.empty() &&
                 alerts_.front().id == 0 && alerts_.front().mode == "focus")
            view_.focus_light = TimeView::FocusLight::Complete;
        if (!alerts_.empty()) {
            const auto& a = alerts_.front();
            view_.visible = true;
            view_.alert = true;
            view_.mode = a.mode;
            view_.title = a.title;
            view_.digits = LocalTime(now).substr(11, 5);
            view_.subtitle = "Chạm để xác nhận";
            view_.progress = (mono % 2) ? 1000 : 960;
        } else if (running_) {
            view_.visible = visible_;
            view_.paused = paused_;
            view_.mode = pomodoro_ ? (rest_ ? "break" : "focus") : "countdown";
            view_.title = timer_title_;
            int64_t remain = std::max<int64_t>(0, paused_ ? remaining_ : deadline_ - mono);
            char digits[24];
            if (remain >= 3600)
                snprintf(digits, sizeof(digits), "%02lld:%02lld:%02lld", remain / 3600,
                         remain / 60 % 60, remain % 60);
            else
                snprintf(digits, sizeof(digits), "%02lld:%02lld", remain / 60, remain % 60);
            view_.digits = digits;
            view_.progress = total_ ? static_cast<int>((total_ - remain) * 1000 / total_) : 0;
            view_.subtitle =
                paused_     ? "Đang tạm dừng"
                : pomodoro_ ? "Vòng " + std::to_string(round_) + " / " + std::to_string(rounds_)
                            : "Từng giây đều đáng giá";
        }
    }
    if (!pending_.exchange(true)) {
        Application::GetInstance().Schedule([weak = weak_from_this()] {
            if (auto self = weak.lock()) {
                TimeView view;
                TimeRingtone ringtone = TimeRingtone::None;
                bool interrupt_media = false;
                {
                    std::lock_guard lock(self->mutex_);
                    view = self->view_;
                    const auto state = Application::GetInstance().GetDeviceState();
                    if (!self->alerts_.empty() &&
                        self->presented_alert_ != self->alerts_.front().serial) {
                        self->presented_alert_ = self->alerts_.front().serial;
                        interrupt_media = self->alerts_.front().ringtone != TimeRingtone::None;
                    }
                    if (!self->alerts_.empty() && view.alert &&
                        self->alerts_.front().ringtone != TimeRingtone::None &&
                        Mono() >= self->next_sound_ &&
                        state == kDeviceStateIdle) {
                        ringtone = self->alerts_.front().ringtone;
                        self->next_sound_ = Mono() + 10;
                    }
                }
                if (!self->stopping_) {
                    auto& app = Application::GetInstance();
                    if (interrupt_media) {
                        if (app.GetDeviceState() == kDeviceStateRadio)
                            app.RequestStopRadio();
                        if (app.GetDeviceState() == kDeviceStateNotifying)
                            app.RequestStopMedia();
                    }
                    self->present_(view, ringtone);
                }
                self->pending_ = false;
            }
        });
    }
}
}  // namespace kynangso
