#pragma once

#include <cJSON.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <array>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "features/time/vietnamese_lunar_calendar.h"

namespace kynangso {
struct TimeView {
    bool visible = false, alert = false, paused = false;
    std::string mode, title, subtitle, digits;
    int progress = 0;
    enum class FocusLight { None, Focus, Break, Complete };
    FocusLight focus_light = FocusLight::None;
};

struct UpcomingScheduleEvent {
    std::string date;
    std::string time;
    std::string title;
    std::string prepare_at;  // Local ISO date/time, when requested for today.
};

struct UpcomingScheduleList {
    bool clock_ready = false;
    std::vector<UpcomingScheduleEvent> events;
};

enum class TimeRingtone {
    None,
    Alarm,
    Reminder,
    Countdown,
    FocusStart,
    BreakStart,
    PomodoroComplete
};

// Board-local scheduler. Wall-clock appointments persist; session timers use
// monotonic time and deliberately end on power loss. All UI runs on Application.
class RobotTimeService : public std::enable_shared_from_this<RobotTimeService> {
public:
    enum class MediaActionResult { Complete, Retry, Failed };
    using Present = std::function<void(const TimeView&, TimeRingtone)>;
    using MediaAction = std::function<MediaActionResult(const std::string&, const std::string&,
                                                        const std::string&, std::string*)>;
    RobotTimeService(Present present, MediaAction media_action);
    ~RobotTimeService();
    bool Start();
    void Stop();
    std::string Command(const cJSON* request);
    UpcomingScheduleList UpcomingSchedules(bool today_only = false);
    bool DismissAlert();

private:
    struct Entry {
        int id = 0, hour = 0, minute = 0, days = 0;
        bool enabled = false;
        int64_t due = 0;
        std::string title;
        std::string kind = "reminder", media_id;
        std::string lottery_draw_date;
        int arrival_stage = 0;
        int travel = 0, prepare = 0, buffer = 0;
        int retry_count = 0;
        bool in_flight = false;
    };
    struct MediaJob {
        int id = 0;
        char kind[8] = {};
        char media_id[49] = {};
        char title[97] = {};
        char draw_date[11] = {};
    };
    struct MediaCompletion {
        int id = 0;
        MediaActionResult result = MediaActionResult::Failed;
        char media_id[49] = {};
        char draw_date[11] = {};
    };
    struct Alert {
        int id;
        std::string title, mode;
        int64_t until;
        uint32_t serial;
        int duration;
        TimeRingtone ringtone = TimeRingtone::None;
    };
    std::array<Entry, 8> entries_{};
    std::deque<Alert> alerts_;
    std::mutex mutex_;
    Present present_;
    MediaAction media_action_;
    TaskHandle_t task_ = nullptr;
    TaskHandle_t media_task_ = nullptr;
    QueueHandle_t media_queue_ = nullptr, completion_queue_ = nullptr;
    SemaphoreHandle_t stopped_ = nullptr, media_stopped_ = nullptr;
    std::atomic<bool> stopping_{false}, pending_{false};
    bool storage_ok_ = true, running_ = false, paused_ = false, pomodoro_ = false;
    bool rest_ = false, visible_ = true;
    bool silent_pomodoro_ = false;
    int focus_ = 1500, short_break_ = 300, long_break_ = 900, rounds_ = 4, round_ = 1;
    int64_t deadline_ = 0, remaining_ = 0, total_ = 0, next_sound_ = 0;
    std::string timer_title_;
    uint32_t alert_serial_ = 0, presented_alert_ = 0;
    TimeView view_;
    mutable int lunar_cache_key_ = 0;
    mutable bool lunar_cache_valid_ = false;
    mutable VietnameseLunarDate lunar_cache_;
    void Tick();
    static void MediaTask(void* context);
    void CompleteMediaJob(const MediaCompletion& completion);
    void Load();
    bool Save();
    std::string ArrivalCommand(const cJSON* command, const std::string& op);
    cJSON* EntriesJson(const char* scope = nullptr, bool include_details = true) const;
    int64_t NextAlarm(const Entry& entry, int64_t after) const;
    void PushAlert(int id, const std::string& title, const char* mode, TimeRingtone ringtone,
                   int seconds = 120);
    std::string Status(const char* error = nullptr, const char* scope = nullptr) const;
};
}  // namespace kynangso
