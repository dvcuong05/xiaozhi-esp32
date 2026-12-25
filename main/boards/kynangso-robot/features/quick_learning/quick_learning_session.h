#ifndef KYNANGSO_QUICK_LEARNING_SESSION_H_
#define KYNANGSO_QUICK_LEARNING_SESSION_H_

#include <cstdint>
#include <expected>
#include <mutex>
#include <string>
#include <string_view>

namespace kynangso {

struct LearningDisplay {
    std::string topic, progress, score, feedback;
    uint32_t accent = 0x5DE4FF;
    std::string question, hint;
    int number = 0;
    std::string display_title, display_content;
};

// Short quiz state is kept only in RAM. This session object does not retain
// learner answers. Only the current prompt and hint are kept.
class QuickLearningSession {
public:
    std::expected<std::string, std::string> Command(std::string_view action, std::string_view topic,
                                                    std::string_view difficulty,
                                                    std::string_view result,
                                                    std::string_view text = {});
    bool UpdateDisplayContent(std::string_view role, std::string_view content);

    LearningDisplay DisplayState() const;

private:
    const char* feedback_ = "Sẵn sàng";
    uint32_t accent_ = 0x5DE4FF;
    bool displaying_detail_ = false;
    std::string detail_title_, display_title_, display_content_;
    void Reset();
    void SetDetail(std::string_view title, std::string_view content = {});
    void ClearDetail();
    static std::expected<int, std::string> ParseDifficulty(std::string_view difficulty);
    static const char* DifficultyName(int difficulty);
    std::string Progress() const;

    mutable std::mutex mutex_;
    bool active_ = false;
    bool tutor_mode_ = false;
    bool awaiting_answer_ = false;
    std::string topic_, question_, hint_;
    int difficulty_ = 1;
    uint8_t questions_ = 0;
    uint8_t correct_ = 0;
    uint8_t incorrect_ = 0;
    uint8_t skipped_ = 0;
    uint32_t unclear_ = 0;
    uint8_t correct_streak_ = 0;
    uint8_t incorrect_streak_ = 0;
    uint8_t hints_for_question_ = 0;
};

}  // namespace kynangso

#endif  // KYNANGSO_QUICK_LEARNING_SESSION_H_
