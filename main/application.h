#ifndef _APPLICATION_H_
#define _APPLICATION_H_

#include <esp_timer.h>
#include <cJSON.h>
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <freertos/task.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "audio_service.h"
#include "boot_sequence.h"
#include "device_state.h"
#include "device_state_machine.h"
#include "media/media_metadata.h"
#include "notify/notify_player.h"
#include "ota.h"
#include "protocol.h"
#include "protocols/device_bridge_client.h"
#include "stream/continuous_stream_player.h"

// Main event bits
#define MAIN_EVENT_SCHEDULE (1 << 0)
#define MAIN_EVENT_SEND_AUDIO (1 << 1)
#define MAIN_EVENT_WAKE_WORD_DETECTED (1 << 2)
#define MAIN_EVENT_VAD_CHANGE (1 << 3)
#define MAIN_EVENT_ERROR (1 << 4)
#define MAIN_EVENT_ACTIVATION_DONE (1 << 5)
#define MAIN_EVENT_CLOCK_TICK (1 << 6)
#define MAIN_EVENT_NETWORK_CONNECTED (1 << 7)
#define MAIN_EVENT_NETWORK_DISCONNECTED (1 << 8)
#define MAIN_EVENT_TOGGLE_CHAT (1 << 9)
#define MAIN_EVENT_START_LISTENING (1 << 10)
#define MAIN_EVENT_STOP_LISTENING (1 << 11)
#define MAIN_EVENT_STATE_CHANGED (1 << 12)
#define MAIN_EVENT_PLAYBACK_DRAINED (1 << 13)
#define MAIN_EVENT_BOOT_EVENT (1 << 14)
#define MAIN_EVENT_STARTUP_HINT_TIMEOUT (1 << 15)
#define MAIN_EVENT_AUDIO_VISUALIZER (1 << 16)

enum AecMode {
    kAecOff,
    kAecOnDeviceSide,
    kAecOnServerSide,
};

class Application {
public:
    enum class TextBridgeEvent {
        Sentence,
        ResponseStarted,
        Completed,
        Failed,
        Cancelled,
        TimedOut
    };

    static Application& GetInstance() {
        static Application instance;
        return instance;
    }
    // Delete copy constructor and assignment operator
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    /**
     * Initialize the application
     * This sets up display, audio, network callbacks, etc.
     * Network connection starts asynchronously.
     */
    void Initialize();

    /**
     * Run the main event loop
     * This function runs in the main task and never returns.
     * It handles all events including network, state changes, and user interactions.
     */
    void Run();

    DeviceState GetDeviceState() const { return state_machine_.GetState(); }
    bool RequestService(const std::string& payload, std::string* result, std::string* error) {
        if (device_bridge_client_)
            return device_bridge_client_->Request(payload, result, error);
        if (error)
            *error = "MCP server chưa được cấu hình.";
        return false;
    }
    NotifyPlayer::PlaybackStatus GetStreamPlaybackStatus() const {
        return GetDeviceState() == kDeviceStateRadio ? continuous_stream_player_.GetPlaybackStatus()
                                                     : notify_player_.GetPlaybackStatus();
    }
    bool IsDeviceBridgeConnected() const {
        return device_bridge_client_ != nullptr && device_bridge_client_->IsConnected();
    }
    bool IsVoiceDetected() const { return audio_service_.IsVoiceDetected(); }

    /**
     * Request state transition
     * Returns true if transition was successful
     */
    bool SetDeviceState(DeviceState state);

    /**
     * Schedule a callback to be executed in the main task
     */
    void Schedule(std::function<void()>&& callback);

    /**
     * Alert with status, message, emotion and optional sound
     */
    void Alert(const char* status, const char* message, const char* emotion = "",
               const std::string_view& sound = "");
    void DismissAlert();

    void AbortSpeaking(AbortReason reason);

    /**
     * Toggle chat state (event-based, thread-safe)
     * Sends MAIN_EVENT_TOGGLE_CHAT to be handled in Run()
     */
    void ToggleChatState();

    /**
     * Start listening (event-based, thread-safe)
     * Sends MAIN_EVENT_START_LISTENING to be handled in Run()
     */
    void StartListening();

    /**
     * Stop listening (event-based, thread-safe)
     * Sends MAIN_EVENT_STOP_LISTENING to be handled in Run()
     */
    void StopListening();

    void Reboot();
    void WakeWordInvoke(const std::string& wake_word);
    bool StartTextBridgeConversation(
        std::function<void(bool)> on_ready,
        std::function<void(TextBridgeEvent, const std::string&)> on_event);
    void CancelTextBridgeConversation();
    void TextBridgePromptConsumed();
    void RequestNotification(std::string audio_url, std::vector<NotifySubtitle> subtitles);
    void RequestMedia(std::string audio_url, MediaPlaybackMetadata metadata,
                      std::vector<NotifySubtitle> subtitles);
    void RequestLocalMedia(MediaPlaybackMetadata metadata, NotifyPlayer::InputFactory input,
                           NotifyPlayer::FinishedCallback finished_callback = {});
    NotifyPlayer::PlaybackStatus GetLocalMediaPlaybackStatus() const;
    void RequestStopNotification();
    void RequestRadio(std::string audio_url, MediaPlaybackMetadata metadata = {},
                      StreamPlaybackOptions options = {});
    void RequestStopMedia();
    bool SkipOnlinePlaylistTrack();  // Application task only.
    void RequestStopRadio();
    bool IsRadioActive() const;
    MediaPlaybackMetadata GetActiveRadioMetadata() const;
    bool HandleDeviceBridgeCommand(const std::string& payload_json, std::string* result_json,
                                   std::string* error);
    bool UpgradeFirmware(const std::string& url, const std::string& version = "",
                         const std::string& expected_sha256 = "", size_t expected_size = 0,
                         std::function<void(int)> on_progress = {});
    bool CanEnterSleepMode();
    void SendMcpMessage(const std::string& payload);
    void RegisterMcpBroadcastCallback(std::function<void(const std::string&)> callback);
    void SetAecMode(AecMode mode);
    AecMode GetAecMode() const { return aec_mode_; }
    void PlaySound(const std::string_view& sound);
    AudioService& GetAudioService() { return audio_service_; }
    void ReportBootEvent(BootStage stage, const std::string& detail = "");
    void SetBootAudioConfig(bool enabled, int volume);
    bool BootAudioEnabled() const { return boot_audio_enabled_; }
    int BootAudioVolume() const { return boot_audio_volume_; }

    /**
     * Reset protocol resources (thread-safe)
     * Can be called from any task to release resources allocated after network connected
     * This includes closing audio channel, resetting protocol and ota objects
     */
    void ResetProtocol();

private:
    Application();
    ~Application();

    std::mutex mutex_;
    mutable std::mutex radio_metadata_mutex_;
    std::deque<std::function<void()>> main_tasks_;
    std::unique_ptr<Protocol> protocol_;
    std::unique_ptr<DeviceBridgeClient> device_bridge_client_;
    EventGroupHandle_t event_group_ = nullptr;
    esp_timer_handle_t clock_timer_handle_ = nullptr;
    esp_timer_handle_t startup_wake_word_hint_timer_ = nullptr;
    esp_timer_handle_t audio_visualizer_timer_ = nullptr;
    // Only the main task starts/stops the one-shot visualizer timer.
    bool audio_visualizer_timer_armed_ = false;
    DeviceStateMachine state_machine_;
    ListeningMode listening_mode_ = kListeningModeAutoStop;
    AecMode aec_mode_ = kAecOff;
    std::string last_error_message_;
    std::string startup_wake_word_hint_message_;
    AudioService audio_service_;
    NotifyPlayer notify_player_;
    ContinuousStreamPlayer continuous_stream_player_;
    uint32_t notification_playback_id_ = 0;
    uint32_t radio_playback_id_ = 0;
    MediaPlaybackMetadata active_radio_metadata_;
    // A radio request can arrive while the assistant is still speaking. Keep
    // it until the conversation channel has returned the device to idle.
    std::string pending_radio_url_;
    MediaPlaybackMetadata pending_radio_metadata_;
    StreamPlaybackOptions pending_radio_options_;
    std::string pending_media_url_;
    MediaPlaybackMetadata pending_media_metadata_;
    std::vector<NotifySubtitle> pending_media_subtitles_;
    NotifyPlayer::InputFactory pending_media_input_;
    NotifyPlayer::FinishedCallback pending_media_finished_callback_;
    bool pending_media_local_ = false;
    struct OnlineTrack {
        std::string url;
        std::string title;
        std::string artist;
    };
    std::deque<OnlineTrack> pending_online_playlist_;
    std::deque<OnlineTrack> online_playlist_;
    bool online_playlist_active_ = false;
    bool online_playlist_advancing_ = false;
    AudioPlaybackSource finite_audio_source_ = AudioPlaybackSource::Notification;
    std::unique_ptr<Ota> ota_;

    std::function<void(const std::string&)> mcp_broadcast_callback_;

    bool has_server_time_ = false;
    bool startup_completed_ = false;
    bool pending_startup_wake_word_hint_ = false;
    bool aborted_ = false;
    bool assets_version_checked_ = false;
    bool play_popup_on_listening_ =
        false;  // Flag to play popup sound after state changes to listening
    bool pending_listening_start_ =
        false;  // Waiting for playback to drain before starting listening (auto mode)
    bool text_bridge_active_ = false;
    bool text_bridge_response_active_ = false;
    std::atomic_bool text_bridge_prompt_consumed_{false};
    int64_t text_bridge_response_started_us_ = 0;
    ListeningMode text_bridge_previous_listening_mode_ = kListeningModeAutoStop;
    std::function<void(TextBridgeEvent, const std::string&)> text_bridge_event_callback_;
    bool boot_audio_enabled_ = false;
    int boot_audio_volume_ = 45;
    bool boot_audio_volume_active_ = false;
    int boot_audio_restore_volume_ = 0;
    bool boot_sequence_active_ = true;
    uint32_t boot_event_sequence_ = 0;
    uint32_t boot_audio_stage_mask_ = 0;
    std::array<BootEvent, 32> boot_event_ring_{};
    size_t boot_event_ring_head_ = 0;
    size_t boot_event_ring_count_ = 0;
    std::mutex boot_event_mutex_;
    // Latest-frame mailbox shared with audio callbacks. Never hold this mutex
    // while calling display hooks; only the main task consumes the mailbox.
    std::mutex audio_visualizer_mutex_;
    AudioPlaybackFrame audio_visualizer_frame_{};
    uint32_t audio_visualizer_generation_ = 0;
    bool audio_visualizer_frame_pending_ = false;
    bool audio_visualizer_stop_pending_ = false;
    int64_t audio_visualizer_last_frame_us_ = -40000;
    std::atomic<int32_t> last_media_progress_second_{-1};
    std::atomic_bool media_progress_update_queued_{false};
    std::atomic<int64_t> last_tts_audio_us_{0};
    std::atomic_bool tts_audio_seen_{false};
    int64_t text_bridge_started_us_ = 0;
    int clock_ticks_ = 0;
    TaskHandle_t activation_task_handle_ = nullptr;

    // Event handlers
    void HandleStateChangedEvent();
    void HandleToggleChatEvent();
    void HandleStartListeningEvent();
    void HandleStopListeningEvent();
    void HandleNetworkConnectedEvent();
    void HandleNetworkDisconnectedEvent();
    void HandleActivationDoneEvent();
    void HandleWakeWordDetectedEvent();
    void FinishTextBridge(TextBridgeEvent event);
    void ContinueOpenAudioChannel(ListeningMode mode);
    void BeginWakeWordInvoke(const std::string& wake_word);
    void ContinueWakeWordInvoke(const std::string& wake_word);
    void StartListeningAudio();
    void ConfigureWakeWordForListening();
    void ShowStartupWakeWordHint();
    void HideStartupWakeWordHint();
    void StartNotification(std::string audio_url, std::vector<NotifySubtitle> subtitles);
    void StartMedia(std::string audio_url, MediaPlaybackMetadata metadata,
                    std::vector<NotifySubtitle> subtitles,
                    NotifyPlayer::InputFactory input_factory = {},
                    NotifyPlayer::FinishedCallback finished_callback = {});
    void StartFiniteAudio(std::string audio_url, std::vector<NotifySubtitle> subtitles,
                          AudioPlaybackSource source, MediaPlaybackMetadata metadata,
                          NotifyPlayer::InputFactory input_factory = {},
                          NotifyPlayer::FinishedCallback finished_callback = {},
                          bool continue_playlist = false);
    void QueueMedia(std::string audio_url, MediaPlaybackMetadata metadata,
                    std::vector<NotifySubtitle> subtitles,
                    NotifyPlayer::InputFactory input_factory = {},
                    NotifyPlayer::FinishedCallback finished_callback = {},
                    std::deque<OnlineTrack> playlist = {});
    void ClearOnlinePlaylist();
    void TryAdvanceOnlinePlaylist();
    bool HandleStreamPlaybackCommand(const cJSON* root, std::string* error);
    void TryStartPendingMedia();
    void StopNotification();
    void HandleNotificationFinished(uint32_t playback_id, bool success);
    void StartRadio(std::string audio_url, MediaPlaybackMetadata metadata,
                    StreamPlaybackOptions options);
    void TryStartPendingRadio();
    void StopRadio();
    void HandleRadioFinished(uint32_t playback_id, bool success);
    void HandleBootEvents();
    void PlayBootStageSound(const BootEvent& event);
    void EnsureBootAudioVolume();
    void RestoreBootAudioVolume();
    void LoadBootAudioConfig();
    void QueueAudioVisualizerFrame(const int16_t* pcm, size_t count, int sample_rate,
                                   uint32_t playback_id, AudioPlaybackSource source);
    void HandleAudioVisualizerEvent();

    // Activation task (runs in background)
    void ActivationTask();

    // Helper methods
    void CheckAssetsVersion();
    void CheckNewVersion();
    void InitializeProtocol();
    void ShowActivationCode(const std::string& code, const std::string& message);
    void SetListeningMode(ListeningMode mode);
    ListeningMode GetDefaultListeningMode() const;

    // State change handler called by state machine
    void OnStateChanged(DeviceState old_state, DeviceState new_state);
};

class TaskPriorityReset {
public:
    TaskPriorityReset(BaseType_t priority) {
        original_priority_ = uxTaskPriorityGet(NULL);
        vTaskPrioritySet(NULL, priority);
    }
    ~TaskPriorityReset() { vTaskPrioritySet(NULL, original_priority_); }

private:
    BaseType_t original_priority_;
};

#endif  // _APPLICATION_H_
