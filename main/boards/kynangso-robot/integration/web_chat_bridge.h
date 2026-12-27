#ifndef KYNANGSO_WEB_CHAT_BRIDGE_H_
#define KYNANGSO_WEB_CHAT_BRIDGE_H_

#include <cstdint>
#include <expected>
#include <memory>
#include <mutex>
#include <string>

namespace kynangso {

struct WebPromptQueueResult {
    enum class Error { None, Invalid, PromptPending, ConversationActive, RobotBusy, Unavailable };
    Error error = Error::None;
    uint32_t request_id = 0;
};

struct WebPromptStatus {
    uint32_t request_id = 0;
    std::string status = "idle";
    std::string error;
    bool pending = false;
    std::string reply;
};

// One text conversation shared by the HTTP input and MCP consume tool.
// Callbacks retain only shared state, never the board or an HTTP request.
class WebChatBridge {
public:
    WebPromptQueueResult Queue(std::string prompt);
    WebPromptStatus Status(uint32_t request_id = 0);
    std::expected<std::string, std::string> Consume();
    bool Cancel();

private:
    enum class Phase {
        Idle,
        Queued,
        TriggerSent,
        Consumed,
        Responding,
        Completed,
        Failed,
        Timeout
    };
    struct State {
        std::mutex mutex;
        std::string pending;
        std::string reply;
        Phase phase = Phase::Idle;
        int64_t started_us = 0;
        uint32_t id = 0;
        std::string error;
    };
    std::shared_ptr<State> state_ = std::make_shared<State>();
    static bool IsActive(Phase phase);
    static const char* PhaseName(Phase phase);
    static void Expire(State& state);
};

}  // namespace kynangso

#endif  // KYNANGSO_WEB_CHAT_BRIDGE_H_
