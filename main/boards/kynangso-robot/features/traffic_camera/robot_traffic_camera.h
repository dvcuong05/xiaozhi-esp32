#ifndef KYNANGSO_ROBOT_TRAFFIC_CAMERA_H_
#define KYNANGSO_ROBOT_TRAFFIC_CAMERA_H_

#include <atomic>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

class Application;
class KyNangSoRobotDisplay;
namespace kynangso {
class SecondaryDisplay;
}

namespace kynangso {

// Video-only camera viewer. The server resolves camera IDs and serves a bounded
// JPEG capability; this controller never accepts a public/upstream image URL.
class RobotTrafficCamera {
public:
    RobotTrafficCamera(Application& application, KyNangSoRobotDisplay& display,
                       SecondaryDisplay& secondary);
    ~RobotTrafficCamera();

    bool HandleCommand(const std::string& payload, std::string* result, std::string* error);
    bool HandleSelectionTap();
    bool HandleSelectionConfirm();
    bool HandleSelectionCancel();
    bool IsActive() const { return active_.load(); }
    void Stop(bool notify_backend = false);
    void StopFromDisplay();

private:
    struct Session {
        std::string title;
        std::string location;
        std::string session_id;
        std::string camera_id;
        std::string snapshot_url;
        std::string snapshot_token;
        uint32_t interval_seconds = 15;
        bool quality_high = false;
    };

    struct Choice {
        std::string id;
        std::string name;
        std::string location;
    };

    static void TaskEntry(void* context);
    static void SelectionTimeout(void* context);
    void Run();
    bool FetchAndPresent(const Session& session, uint8_t* jpeg, size_t capacity,
                         size_t* jpeg_size);
    void ShowSession(const Session& session);
    bool PresentSelection(const std::vector<Choice>& choices, size_t selected);
    void ClearSelection();
    bool ReportSelection(const std::string& selection_id, const std::string& camera_id,
                         bool cancelled);
    void SetLastError(const char* message);
    std::string StatusJson();

    Application& application_;
    KyNangSoRobotDisplay& display_;
    SecondaryDisplay& secondary_;
    mutable std::mutex mutex_;
    Session session_;
    Session pending_session_;
    std::string last_error_;
    std::vector<Choice> choices_;
    std::string selection_id_;
    size_t selected_choice_ = 0;
    bool selection_active_ = false;
    bool pending_session_valid_ = false;
    std::atomic<bool> active_{false};
    std::atomic<bool> notify_backend_on_stop_{false};
    std::atomic<TaskHandle_t> task_{nullptr};
    esp_timer_handle_t selection_timer_ = nullptr;
};

}  // namespace kynangso

#endif  // KYNANGSO_ROBOT_TRAFFIC_CAMERA_H_
