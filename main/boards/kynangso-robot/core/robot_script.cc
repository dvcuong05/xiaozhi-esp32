#include "core/robot_controller.h"

#include <algorithm>
#include <chrono>
#include <memory>

#include "application.h"
#include "display/tft/kynangso_robot_display.h"
#include "features/storage/sd_storage.h"

namespace kynangso {
namespace {
using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;
constexpr char kScriptFolder[] = "/robot/scripts";
constexpr int kScriptMotorLeaseMs = 9000;
constexpr int kScriptMotorRenewalMs = 8000;

std::string ScriptPath(const std::string& name) {
    if (name.empty() || name.size() > 24 ||
        !std::all_of(name.begin(), name.end(), [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
        }))
        return {};
    return std::string(kScriptFolder) + "/" + name + ".json";
}

std::string Reply(const std::string& message, bool ok = false, cJSON* data = nullptr) {
    Json result(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddBoolToObject(result.get(), "ok", ok);
    cJSON_AddStringToObject(result.get(), "message", message.c_str());
    if (data)
        cJSON_AddItemToObject(result.get(), "data", data);
    char* raw = cJSON_PrintUnformatted(result.get());
    std::string reply = raw ? raw : "{\"ok\":false}";
    cJSON_free(raw);
    return reply;
}
}  // namespace

bool RobotController::DecodeScript(const cJSON* steps, std::vector<ScriptStep>& decoded) {
    if (!cJSON_IsArray(steps) || cJSON_GetArraySize(steps) < 1 || cJSON_GetArraySize(steps) > 24)
        return false;
    const cJSON* item = nullptr;
    int total = 0;
    cJSON_ArrayForEach(item, steps) {
        const char* action = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(item, "action"));
        const auto* value = cJSON_GetObjectItemCaseSensitive(item, "value");
        const auto* duration = cJSON_GetObjectItemCaseSensitive(item, "duration");
        if (!action || !cJSON_IsNumber(value) || !cJSON_IsNumber(duration) ||
            value->valuedouble != value->valueint || duration->valuedouble != duration->valueint ||
            duration->valueint < 100 || duration->valueint > 30000)
            return false;
        const int index = value->valueint;
        const int ms = duration->valueint;
        const std::string kind(action);
        if (!((kind == "move" && index >= 0 && index < 4 && ms <= 30000) ||
              (kind == "face" && index >= 0 && index < kFaceEmotionCount && ms <= 5000) ||
              (kind == "light" && index >= 0 && index < 3 && ms <= 5000) ||
              (kind == "wait" && index == 0 && ms <= 5000)))
            return false;
        total += ms;
        if (total > 60000)
            return false;
        decoded.push_back({kind, index, ms});
    }
    return true;
}

std::string RobotController::PlayScript(const std::string& name) {
    Json request(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddStringToObject(request.get(), "op", "play");
    cJSON_AddStringToObject(request.get(), "name", name.c_str());
    return ScriptCommand(request.get());
}

std::string RobotController::ScriptCommand(const cJSON* request) {
    const char* operation = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(request, "op"));
    const char* name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(request, "name"));
    const std::string op = operation ? operation : "";
    if (op == "stop") {
        Stop();
        return Reply("Đã dừng.", true);
    }
    if (op == "preview") {
        std::vector<ScriptStep> decoded;
        if (!DecodeScript(cJSON_GetObjectItemCaseSensitive(request, "steps"), decoded))
            return Reply("Cần 1–24 khối hợp lệ, tổng thời lượng tối đa 60 giây.");
        return StartScript(std::move(decoded));
    }
    if (op == "list") {
        SdStorage::Listing listing;
        auto result = storage_.List(kScriptFolder, 0, listing);
        auto* names = cJSON_CreateArray();
        for (const auto& entry : listing.entries) {
            if (!entry.directory && entry.name.ends_with(".json"))
                cJSON_AddItemToArray(names, cJSON_CreateString(
                    entry.name.substr(0, entry.name.size() - 5).c_str()));
        }
        return Reply(result.message, result || result.code == SdStorage::Code::NotFound, names);
    }
    auto path = ScriptPath(name ? name : "");
    if (path.empty())
        return Reply("Mã kịch bản gồm 1–24 chữ thường, số hoặc dấu gạch ngang.");
    if (op == "save") {
        const auto* steps = cJSON_GetObjectItemCaseSensitive(request, "steps");
        std::vector<ScriptStep> decoded;
        if (!DecodeScript(steps, decoded))
            return Reply("Kiểm tra các khối và thời lượng kịch bản.");
        const auto dir = storage_.MakeDirectory(kScriptFolder);
        if (!dir && dir.code != SdStorage::Code::Exists)
            return Reply(dir.message);
        char* serialized = cJSON_PrintUnformatted(steps);
        if (!serialized)
            return Reply("Không đủ bộ nhớ.");
        const auto size = std::char_traits<char>::length(serialized);
        if (size > 4096) {
            cJSON_free(serialized);
            return Reply("Tệp kịch bản vượt quá 4 KiB.");
        }
        const auto saved = storage_.Upload(path, 0, size, serialized, size);
        cJSON_free(serialized);
        return saved ? Reply("Đã lưu vào thẻ nhớ.", true) : Reply(saved.message);
    }
    if (op != "load" && op != "play")
        return Reply("Lệnh kịch bản không hợp lệ.");
    std::string content;
    const auto loaded = storage_.Download(path, [&content](const char* data, size_t size) {
        if (size > 4096 - content.size())
            return false;
        content.append(data, size);
        return true;
    });
    if (!loaded)
        return Reply(loaded.message);
    Json steps(cJSON_ParseWithLength(content.c_str(), content.size() + 1), cJSON_Delete);
    std::vector<ScriptStep> decoded;
    if (!DecodeScript(steps.get(), decoded))
        return Reply("Tệp kịch bản không hợp lệ.");
    if (op == "load")
        return Reply("Đã mở kịch bản.", true, steps.release());
    return StartScript(std::move(decoded));
}

std::string RobotController::StartScript(std::vector<ScriptStep> steps) {
    std::lock_guard launch(script_launch_mutex_);
    std::unique_lock lock(script_mutex_);
    if (script_running_ || IsRoutineRunning())
        return Reply("Robot đang chạy hành vi khác.");
    if (script_worker_.joinable()) {
        lock.unlock();
        script_worker_.join();
        lock.lock();
    }
    touch_stop_doubletap_consumed_.store(false);
    script_running_ = true;
    script_worker_ = std::thread([this, steps = std::move(steps)] {
            std::unique_lock guard(script_mutex_);
            for (const auto& step : steps) {
                if (!script_running_)
                    break;
                if (step.action == "move") {
                    int remaining_ms = step.duration;
                    bool move_failed = false;
                    while (script_running_ && remaining_ms > 0) {
                        const int command_ms = std::min(remaining_ms, kScriptMotorLeaseMs);
                        const int run_ms = std::min(remaining_ms, kScriptMotorRenewalMs);
                        if (!drive_.Move(static_cast<RobotDrive::Direction>(step.value), command_ms,
                                         1)) {
                            move_failed = true;
                            break;
                        }
                        if (script_wake_.wait_for(guard, std::chrono::milliseconds(run_ms),
                                                  [this] { return !script_running_; }))
                            break;
                        remaining_ms -= run_ms;
                    }
                    if (move_failed || !script_running_)
                        break;
                    continue;
                }
                if (step.action == "face") {
                    Application::GetInstance().Schedule([this, step] {
                        std::lock_guard lock(script_mutex_);
                        if (script_running_)
                            display_.PreviewFaceEmotion(kFaceEmotions[step.value], step.duration);
                    });
                }
                if (step.action == "light")
                    edison_.Play(static_cast<RobotEdison::Effect>(step.value));
                script_wake_.wait_for(guard, std::chrono::milliseconds(step.duration),
                                      [this] { return !script_running_; });
            }
            if (script_running_)
                drive_.Stop();
            script_running_ = false;
    });
    return Reply("Đang phát kịch bản.", true);
}

void RobotController::StopScript() {
    std::lock_guard lock(script_mutex_);
    if (script_running_) {
        script_running_ = false;
        drive_.Stop();
        script_wake_.notify_all();
    }
}
}  // namespace kynangso
