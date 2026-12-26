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

void WebChatBridge::Expire(State& state) {
    if ((state.phase == Phase::Queued || state.phase == Phase::TriggerSent) &&
        esp_timer_get_time() - state.started_us > kPromptConsumeTimeoutUs) {
        state.pending.clear();
        state.phase = Phase::Timeout;
        state.error = "mcp_timeout";
    }
}

WebPromptQueueResult WebChatBridge::Queue(std::string prompt) {
    if (prompt.empty() || prompt.size() > 1000 || prompt.find('\0') != std::string::npos)
        return {WebPromptQueueResult::Error::Invalid, 0};

    const bool device_idle = Application::GetInstance().GetDeviceState() == kDeviceStateIdle;
    uint32_t id;
    const auto state = state_;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        Expire(*state);
        if (IsActive(state->phase)) {
            const bool interrupted_response = state->phase != Phase::Queued && device_idle;
            if (interrupted_response) {
                ESP_LOGW("RobotWebChat",
                         "Releasing a stale web prompt after the robot returned to idle");
                state->pending.clear();
                state->phase = Phase::Failed;
                state->error = "conversation_cancelled";
            } else {
                const auto error = !state->pending.empty()
                                       ? WebPromptQueueResult::Error::PromptPending
                                       : WebPromptQueueResult::Error::ConversationActive;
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
    const bool queued = Application::GetInstance().StartTextBridgeConversation(
        [state, id](bool ready) {
            std::lock_guard<std::mutex> lock(state->mutex);
            Expire(*state);
            if (id != state->id || state->phase != Phase::Queued)
                return;
            state->phase = ready ? Phase::TriggerSent : Phase::Failed;
            if (!ready) {
                state->pending.clear();
                state->error = "session_start_failed";
            }
        },
        [state, id](Application::TextBridgeEvent event, const std::string& sentence) {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (id != state->id)
                return;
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
                    break;
                case Application::TextBridgeEvent::Completed:
                    state->phase = Phase::Completed;
                    state->error.clear();
                    break;
                case Application::TextBridgeEvent::TimedOut: {
                    const auto timed_out_phase = state->phase;
                    state->phase = Phase::Timeout;
                    if (state->error != "mcp_timeout") {
                        state->error = timed_out_phase == Phase::Responding ? "response_timeout"
                                       : state->pending.empty()             ? "assistant_timeout"
                                                                            : "mcp_timeout";
                    }
                    break;
                }
                case Application::TextBridgeEvent::Failed:
                    state->phase = Phase::Failed;
                    state->error =
                        state->pending.empty() ? "conversation_failed" : "prompt_not_consumed";
                    break;
                case Application::TextBridgeEvent::Cancelled:
                    state->phase = Phase::Failed;
                    state->error = "conversation_cancelled";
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
                return {WebPromptQueueResult::Error::RobotBusy, id};
            }
            state->error = "service_unavailable";
            return {WebPromptQueueResult::Error::Unavailable, id};
        }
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
                                    state_->phase != Phase::TriggerSent && !response_started))
        return std::unexpected("No pending Web UI prompt");
    std::string prompt = std::move(state_->pending);
    state_->pending.clear();
    if (!response_started)
        state_->phase = Phase::Consumed;
    ESP_LOGI("RobotWebChat",
             "Web prompt consumed by assistant tool (%u bytes, response_started=%d)",
             static_cast<unsigned>(prompt.size()), response_started);
    return prompt;
}

bool WebChatBridge::Cancel() {
    const auto state = state_;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        Expire(*state);
        if (!IsActive(state->phase))
            return false;
        state->pending.clear();
        state->phase = Phase::Failed;
        state->error = "conversation_cancelled";
    }
    ESP_LOGI("RobotWebChat", "Web text conversation canceled by touch input");
    Application::GetInstance().CancelTextBridgeConversation();
    return true;
}

}  // namespace kynangso
