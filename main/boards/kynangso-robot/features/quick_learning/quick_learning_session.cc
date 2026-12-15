#include "features/quick_learning/quick_learning_session.h"

#include <algorithm>
#include <initializer_list>

namespace kynangso {
namespace {

bool IsOneOf(std::string_view value, std::initializer_list<std::string_view> choices) {
    return std::find(choices.begin(), choices.end(), value) != choices.end();
}

bool IsValidTopic(std::string_view topic) {
    return !topic.empty() && topic.size() <= 96 &&
           std::all_of(topic.begin(), topic.end(), [](unsigned char value) {
               return value >= 0x20 && value != 0x7f;
           });
}

}  // namespace

LearningDisplay QuickLearningSession::DisplayState() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!active_) return {};
    const char* level = difficulty_ == 0 ? "Dễ" : difficulty_ == 1 ? "Vừa" : "Khó";
    return {topic_,
            "Câu " + std::to_string(questions_) + "/10 - " + level,
            "Đúng " + std::to_string(correct_) + "  Sai " + std::to_string(incorrect_) + "  Bỏ " +
                std::to_string(skipped_),
            feedback_,
            accent_,
            question_,
            hint_,
            questions_};
}

void QuickLearningSession::Reset() {
    feedback_ = "Sẵn sàng";
    accent_ = 0x5DE4FF;
    active_ = false;
    awaiting_answer_ = false;
    topic_.clear();
    question_.clear();
    hint_.clear();
    difficulty_ = 1;
    questions_ = 0;
    correct_ = 0;
    incorrect_ = 0;
    skipped_ = 0;
    unclear_ = 0;
    correct_streak_ = 0;
    incorrect_streak_ = 0;
    hints_for_question_ = 0;
}

std::expected<int, std::string> QuickLearningSession::ParseDifficulty(
    std::string_view difficulty) {
    if (IsOneOf(difficulty, {"easy", "beginner", "dễ"}))
        return 0;
    if (IsOneOf(difficulty, {"medium", "normal", "intermediate", "vừa", "trung bình"}))
        return 1;
    if (IsOneOf(difficulty, {"hard", "advanced", "khó"}))
        return 2;
    return std::unexpected("Mức độ chỉ nhận easy, medium hoặc hard.");
}

const char* QuickLearningSession::DifficultyName(int difficulty) {
    switch (difficulty) {
        case 0:
            return "easy";
        case 1:
            return "medium";
        default:
            return "hard";
    }
}

std::string QuickLearningSession::Progress() const {
    return "questions=" + std::to_string(questions_) + ", correct=" +
           std::to_string(correct_) + ", incorrect=" + std::to_string(incorrect_) +
           ", skipped=" + std::to_string(skipped_) + ", unclear=" +
           std::to_string(unclear_);
}

std::expected<std::string, std::string> QuickLearningSession::Command(std::string_view action,
                                                                      std::string_view topic,
                                                                      std::string_view difficulty,
                                                                      std::string_view result,
                                                                      std::string_view text) {
    if (text.size() > 240 || text.find_first_of("\r\n") != std::string_view::npos)
        return std::unexpected("Dùng text một dòng tối đa 240 byte.");
    std::lock_guard<std::mutex> lock(mutex_);

    if (action == "start") {
        if (active_)
            return std::unexpected("Đang có một phiên học. Hãy tiếp tục hoặc dừng phiên đó trước.");
        if (topic.empty() || difficulty.empty())
            return "Chưa bắt đầu. Hãy hỏi người dùng chủ đề hoặc mức độ còn thiếu (dễ, vừa, khó).";
        if (!IsValidTopic(topic))
            return std::unexpected("Chủ đề phải từ 1 đến 96 byte và không chứa ký tự điều khiển.");
        auto parsed_difficulty = ParseDifficulty(difficulty);
        if (!parsed_difficulty)
            return std::unexpected(parsed_difficulty.error());
        active_ = true;
        topic_ = topic;
        difficulty_ = *parsed_difficulty;
        return "Phiên học đã sẵn sàng; chủ đề do người dùng chọn đã được giữ trong phiên. "
               "Hãy gọi action=question kèm text chứa đề bài để hiển thị trước khi đọc.";
    }

    if (action == "status") {
        if (!active_)
            return "active=false";
        return std::string("active=true, topic=") + topic_ + ", difficulty=" +
               DifficultyName(difficulty_) +
               ", awaiting_answer=" + (awaiting_answer_ ? "true" : "false") + ", " + Progress();
    }

    if (!active_)
        return std::unexpected("Không có phiên học đang hoạt động.");

    if (action == "question") {
        if (awaiting_answer_)
            return std::unexpected("Câu trước chưa được trả lời hoặc bỏ qua.");
        if (questions_ >= 10)
            return "Đã đạt giới hạn 10 câu của một phiên. Hãy tổng kết rồi gọi action=stop.";
        if (text.find_first_not_of(" \t") == std::string_view::npos)
            return std::unexpected(
                "Gọi lại question với text là nguyên văn đề bài, chưa có đáp án.");
        question_ = text;
        hint_.clear();
        ++questions_;
        feedback_ = "Chờ trả lời";
        accent_ = 0x5DE4FF;
        awaiting_answer_ = true;
        hints_for_question_ = 0;
        return std::string("question=") + std::to_string(questions_) + ", topic=" + topic_ +
               ", difficulty=" + DifficultyName(difficulty_) +
               ". Hãy hỏi đúng một câu về chủ đề của phiên, rồi dừng để chờ trả lời.";
    }

    if (action == "hint") {
        if (!awaiting_answer_)
            return std::unexpected("Chưa có câu hỏi đang chờ gợi ý.");
        if (hints_for_question_ >= 2)
            return std::unexpected("Câu hỏi này đã nhận đủ hai gợi ý.");
        hint_ = text;
        ++hints_for_question_;
        feedback_ = hints_for_question_ == 1 ? "Gợi ý 1/2" : "Gợi ý 2/2";
        accent_ = 0xFFCE70;
        return "Hãy đưa một gợi ý ngắn, không tiết lộ đáp án, rồi hỏi lại cùng câu hỏi.";
    }

    if (action == "answer") {
        if (!awaiting_answer_)
            return std::unexpected("Không có câu trả lời nào đang chờ chấm.");
        if (result == "unclear") {
            ++unclear_;
            feedback_ = "Nói lại nhé";
            accent_ = 0xFFCE70;
            return "Câu trả lời chưa rõ; chưa tính đúng hoặc sai và câu hỏi vẫn đang mở. "
                   "Hãy diễn đạt lại hoặc hỏi một câu làm rõ ngắn, rồi chờ trả lời.";
        }
        if (result == "correct") {
            ++correct_;
            feedback_ = "Chính xác!";
            accent_ = 0x52EFAB;
            ++correct_streak_;
            incorrect_streak_ = 0;
            if (correct_streak_ >= 3 && difficulty_ < 2) {
                ++difficulty_;
                correct_streak_ = 0;
            }
        } else if (result == "incorrect" || result == "wrong") {
            ++incorrect_;
            feedback_ = "Chưa đúng";
            accent_ = 0xFFCE70;
            ++incorrect_streak_;
            correct_streak_ = 0;
            if (incorrect_streak_ >= 2 && difficulty_ > 0) {
                --difficulty_;
                incorrect_streak_ = 0;
            }
        } else {
            return std::unexpected("result chỉ nhận correct, incorrect hoặc unclear.");
        }
        awaiting_answer_ = false;
        const char* verdict = result == "correct" ? "Đã ghi nhận câu trả lời đúng." :
                                                     "Đã ghi nhận câu trả lời chưa đúng.";
        return std::string(verdict) + " " + Progress() + ", next_difficulty=" +
               DifficultyName(difficulty_) +
               ". Hãy phản hồi thân thiện, giải thích ngắn; sau đó gọi action=question nếu tiếp tục.";
    }

    if (action == "skip") {
        if (!awaiting_answer_)
            return std::unexpected("Không có câu hỏi nào để bỏ qua.");
        ++skipped_;
        feedback_ = "Đã bỏ qua";
        accent_ = 0xFFCE70;
        awaiting_answer_ = false;
        hints_for_question_ = 0;
        correct_streak_ = 0;
        incorrect_streak_ = 0;
        return "Đã ghi câu này là bỏ qua, không tính đúng hoặc sai. " + Progress() +
               ". Nếu biết chắc đáp án, hãy đọc đáp án và giải thích ngắn; không đoán. "
               "Gọi action=question để tiếp tục.";
    }

    if (action == "change_topic") {
        if (topic.empty())
            return "Hãy hỏi người dùng chủ đề mới; phiên hiện tại vẫn được giữ nguyên.";
        if (!IsValidTopic(topic))
            return std::unexpected("Chủ đề phải từ 1 đến 96 byte và không chứa ký tự điều khiển.");
        auto parsed_difficulty = difficulty.empty() ? std::expected<int, std::string>(difficulty_)
                                                    : ParseDifficulty(difficulty);
        if (!parsed_difficulty)
            return std::unexpected(parsed_difficulty.error());
        if (awaiting_answer_)
            ++skipped_;
        topic_ = topic;
        difficulty_ = *parsed_difficulty;
        awaiting_answer_ = false;
        question_.clear();
        hint_.clear();
        feedback_ = "Đổi chủ đề";
        accent_ = 0x5DE4FF;
        hints_for_question_ = 0;
        correct_streak_ = 0;
        incorrect_streak_ = 0;
        return std::string("Đã đổi chủ đề; giữ kết quả đã ghi nhận, mức độ hiện tại là ") +
               DifficultyName(difficulty_) + ". Gọi action=question để bắt đầu câu mới.";
    }

    if (action == "stop") {
        const std::string summary = "Đã kết thúc phiên học. " + Progress() +
                                    ", final_difficulty=" + DifficultyName(difficulty_) + ".";
        Reset();
        return summary;
    }

    return std::unexpected(
        "action chỉ nhận start, question, answer, hint, skip, change_topic, status hoặc stop.");
}

}  // namespace kynangso
