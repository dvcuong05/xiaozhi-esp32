#include "integration/web_chat_bridge.h"

#include "application.h"

#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>

#include <utility>

namespace kynangso {

constexpr int64_t kPromptConsumeTimeoutUs = 30000000;

bool WebChatBridge::IsActive(Phase phase) {
    return phase == Phase::Queued || phase == Phase::TriggerSent || phase == Phase::Consumed ||
           phase == Phase::Responding;
}

const char* WebChatBridge::PhaseName(Phase phase) {
    switch (phase) {
        case Phase::Idle:
            return "idle";
        case Phase::Queued:
            return "queued";
        case Phase::TriggerSent:
            return "trigger_sent";
        case Phase::Consumed:
            return "consumed";
        case Phase::Responding:
            return "responding";
        case Phase::Completed:
            return "completed";
        case Phase::Failed:
            return "failed";
        case Phase::Timeout:
            return "timeout";
    }
    return "unknown";
}

void WebChatBridge::Expire(State& state) {
    const auto age_us = esp_timer_get_time() - state.started_us;
    if ((state.phase == Phase::Queued || state.phase == Phase::TriggerSent) &&
        age_us > kPromptConsumeTimeoutUs) {
        ESP_LOGW("RobotWebChat",
                 "request_id=%u expired waiting_for_mcp phase=%s age_ms=%lld pending_bytes=%u",
                 state.id, PhaseName(state.phase), static_cast<long long>(age_us / 1000),
                 static_cast<unsigned>(state.pending.size()));
        state.pending.clear();
        state.phase = Phase::Timeout;
        state.error = "mcp_timeout";
    }
}

WebPromptQueueResult WebChatBridge::Queue(std::string prompt) {
    if (prompt.empty() || prompt.size() > 1000 || prompt.find('\0') != std::string::npos) {
        ESP_LOGW("RobotWebChat", "Prompt rejected before queueing bytes=%u empty=%d too_large=%d",
                 static_cast<unsigned>(prompt.size()), prompt.empty(), prompt.size() > 1000);
        return {WebPromptQueueResult::Error::Invalid, 0};
    }

    const bool device_idle = Application::GetInstance().GetDeviceState() == kDeviceStateIdle;
    uint32_t id;
    const auto prompt_bytes = static_cast<unsigned>(prompt.size());
    const auto state = state_;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        Expire(*state);
        if (IsActive(state->phase)) {
            const bool interrupted_response = state->phase != Phase::Queued && device_idle;
            if (interrupted_response) {
                ESP_LOGW("RobotWebChat",
                         "request_id=%u releasing stale prompt phase=%s pending_bytes=%u "
                         "reason=robot_idle",
                         state->id, PhaseName(state->phase),
                         static_cast<unsigned>(state->pending.size()));
                state->pending.clear();
                state->phase = Phase::Failed;
                state->error = "conversation_cancelled";
            } else {
                const auto error = !state->pending.empty()
                                       ? WebPromptQueueResult::Error::PromptPending
                                       : WebPromptQueueResult::Error::ConversationActive;
                ESP_LOGW("RobotWebChat",
                         "Prompt rejected request_id=%u reason=%s phase=%s pending_bytes=%u "
                         "device_idle=%d",
                         state->id,
                         !state->pending.empty() ? "prompt_pending" : "conversation_active",
                         PhaseName(state->phase), static_cast<unsigned>(state->pending.size()),
                         device_idle);
                return {error, state->id};
            }
        }
        state->pending = std::move(prompt);
        state->phase = Phase::Queued;
        state->started_us = esp_timer_get_time();
        state->error.clear();
        state->reply.clear();
        do {
            id = esp_random();
        } while (!id || id == state->id);
        state->id = id;
    }
    ESP_LOGI("RobotWebChat", "request_id=%u queued prompt_bytes=%u", id, prompt_bytes);
    const bool queued = Application::GetInstance().StartTextBridgeConversation(
        [state, id](bool ready) {
            std::lock_guard<std::mutex> lock(state->mutex);
            Expire(*state);
            if (id != state->id || state->phase != Phase::Queued) {
                ESP_LOGW("RobotWebChat",
                         "request_id=%u start callback ignored current_request_id=%u phase=%s", id,
                         state->id, PhaseName(state->phase));
                return;
            }
            state->phase = ready ? Phase::TriggerSent : Phase::Failed;
            if (!ready) {
                state->pending.clear();
                state->error = "session_start_failed";
            }
            ESP_LOGI("RobotWebChat", "request_id=%u trigger_%s pending_bytes=%u", id,
                     ready ? "sent" : "failed", static_cast<unsigned>(state->pending.size()));
        },
        [state, id](Application::TextBridgeEvent event, const std::string& sentence) {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (id != state->id) {
                ESP_LOGW(
                    "RobotWebChat",
                    "Late conversation event ignored request_id=%u current_request_id=%u event=%d",
                    id, state->id, static_cast<int>(event));
                return;
            }
            const auto previous_phase = state->phase;
            const auto elapsed_ms = (esp_timer_get_time() - state->started_us) / 1000;
            switch (event) {
                case Application::TextBridgeEvent::Sentence: {
                    // Bound the last turn and truncate only at UTF-8 boundaries.
                    constexpr size_t limit = 4096;
                    auto& reply = state->reply;
                    if (state->phase != Phase::Responding || reply.size() >= limit ||
                        sentence.empty())
                        break;
                    if (!reply.empty() && sentence.front() != ' ' && reply.back() != ' ')
                        reply += ' ';
                    size_t count = limit - reply.size();
                    if (sentence.size() <= count) {
                        reply += sentence;
                    } else {
                        while (count && (sentence[count] & 0xc0) == 0x80)
                            --count;
                        reply.append(sentence, 0, count);
                        reply += "… [rút gọn]";
                    }
                    break;
                }
                case Application::TextBridgeEvent::ResponseStarted:
                    if (state->phase == Phase::Consumed || state->phase == Phase::TriggerSent)
                        state->phase = Phase::Responding;
                    if (!state->pending.empty()) {
                        ESP_LOGI("RobotWebChat",
                                 "request_id=%u assistant_tts_started_before_mcp_consume "
                                 "phase=%s elapsed_ms=%lld pending_bytes=%u",
                                 id, PhaseName(state->phase), static_cast<long long>(elapsed_ms),
                                 static_cast<unsigned>(state->pending.size()));
                    } else {
                        ESP_LOGI("RobotWebChat",
                                 "request_id=%u assistant_tts_started phase=%s elapsed_ms=%lld", id,
                                 PhaseName(state->phase), static_cast<long long>(elapsed_ms));
                    }
                    break;
                case Application::TextBridgeEvent::Completed:
                    state->phase = Phase::Completed;
                    state->error.clear();
                    ESP_LOGI("RobotWebChat",
                             "request_id=%u completed elapsed_ms=%lld reply_bytes=%u", id,
                             static_cast<long long>(elapsed_ms),
                             static_cast<unsigned>(state->reply.size()));
                    break;
                case Application::TextBridgeEvent::TimedOut: {
                    const auto timed_out_phase = state->phase;
                    state->phase = Phase::Timeout;
                    if (state->error != "mcp_timeout") {
                        state->error = timed_out_phase == Phase::Responding ? "response_timeout"
                                       : state->pending.empty()             ? "assistant_timeout"
                                                                            : "mcp_timeout";
                    }
                    ESP_LOGW("RobotWebChat",
                             "request_id=%u timeout previous_phase=%s error=%s elapsed_ms=%lld "
                             "pending_bytes=%u",
                             id, PhaseName(timed_out_phase), state->error.c_str(),
                             static_cast<long long>(elapsed_ms),
                             static_cast<unsigned>(state->pending.size()));
                    break;
                }
                case Application::TextBridgeEvent::Failed:
                    state->phase = Phase::Failed;
                    state->error =
                        state->pending.empty() ? "conversation_failed" : "prompt_not_consumed";
                    ESP_LOGE("RobotWebChat",
                             "request_id=%u failed previous_phase=%s error=%s elapsed_ms=%lld "
                             "pending_bytes=%u",
                             id, PhaseName(previous_phase), state->error.c_str(),
                             static_cast<long long>(elapsed_ms),
                             static_cast<unsigned>(state->pending.size()));
                    break;
                case Application::TextBridgeEvent::Cancelled:
                    state->phase = Phase::Failed;
                    state->error = "conversation_cancelled";
                    ESP_LOGW("RobotWebChat",
                             "request_id=%u cancelled previous_phase=%s elapsed_ms=%lld "
                             "pending_bytes=%u",
                             id, PhaseName(previous_phase), static_cast<long long>(elapsed_ms),
                             static_cast<unsigned>(state->pending.size()));
                    break;
            }
            if (state->phase == Phase::Failed || state->phase == Phase::Timeout)
                state->pending.clear();
        });
    if (!queued) {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (id == state->id) {
            state->pending.clear();
            state->phase = Phase::Failed;
            const auto device_state = Application::GetInstance().GetDeviceState();
            if (device_state != kDeviceStateIdle) {
                state->error = "robot_busy";
                ESP_LOGE("RobotWebChat", "request_id=%u start failed error=%s", id,
                         state->error.c_str());
                return {WebPromptQueueResult::Error::RobotBusy, id};
            }
            state->error = "service_unavailable";
            ESP_LOGE("RobotWebChat", "request_id=%u start failed error=%s", id,
                     state->error.c_str());
            return {WebPromptQueueResult::Error::Unavailable, id};
        }
        ESP_LOGW("RobotWebChat", "request_id=%u start failed because request was superseded", id);
        return {WebPromptQueueResult::Error::Unavailable, id};
    }
    return {WebPromptQueueResult::Error::None, id};
}

WebPromptStatus WebChatBridge::Status(uint32_t request_id) {
    std::lock_guard<std::mutex> lock(state_->mutex);
    Expire(*state_);
    if (request_id != 0 && request_id != state_->id)
        return {request_id, "superseded", "request_superseded", false, {}};

    const char* phase = "idle";
    switch (state_->phase) {
        case Phase::Idle:
            phase = "idle";
            break;
        case Phase::Queued:
            phase = "queued";
            break;
        case Phase::TriggerSent:
            phase = "trigger_sent";
            break;
        case Phase::Consumed:
            phase = "consumed";
            break;
        case Phase::Responding:
            phase = "responding";
            break;
        case Phase::Completed:
            phase = "completed";
            break;
        case Phase::Failed:
            phase = "failed";
            break;
        case Phase::Timeout:
            phase = "timeout";
            break;
    }
    return {request_id, phase, state_->error, !state_->pending.empty(),
            request_id ? state_->reply : std::string{}};
}

std::expected<std::string, std::string> WebChatBridge::Consume() {
    std::lock_guard<std::mutex> lock(state_->mutex);
    Expire(*state_);
    const bool response_started = state_->phase == Phase::Responding;
    if (state_->pending.empty() || (state_->phase != Phase::Queued &&
                                    state_->phase != Phase::TriggerSent && !response_started)) {
        const auto age_ms = (esp_timer_get_time() - state_->started_us) / 1000;
        ESP_LOGW("RobotWebChat",
                 "consume_pending rejected request_id=%u phase=%s pending_bytes=%u age_ms=%lld",
                 state_->id, PhaseName(state_->phase),
                 static_cast<unsigned>(state_->pending.size()), static_cast<long long>(age_ms));
        return std::unexpected("No pending Web UI prompt");
    }
    std::string prompt = std::move(state_->pending);
    state_->pending.clear();
    if (!response_started)
        state_->phase = Phase::Consumed;
    const auto age_ms = (esp_timer_get_time() - state_->started_us) / 1000;
    ESP_LOGI("RobotWebChat",
             "request_id=%u consume_pending succeeded bytes=%u response_started=%d age_ms=%lld",
             state_->id, static_cast<unsigned>(prompt.size()), response_started,
             static_cast<long long>(age_ms));
    return prompt;
}

bool WebChatBridge::Cancel() {
    const auto state = state_;
    uint32_t id;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        Expire(*state);
        if (!IsActive(state->phase))
            return false;
        id = state->id;
        state->pending.clear();
        state->phase = Phase::Failed;
        state->error = "conversation_cancelled";
    }
    ESP_LOGI("RobotWebChat", "request_id=%u cancellation requested", id);
    Application::GetInstance().CancelTextBridgeConversation();
    return true;
}

}  // namespace kynangso
