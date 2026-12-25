#include "features/quick_learning/quick_learning_session.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>

namespace kynangso {
namespace {

bool IsOneOf(std::string_view value, std::initializer_list<std::string_view> choices) {
    return std::find(choices.begin(), choices.end(), value) != choices.end();
}

bool IsValidTopic(std::string_view topic) {
    return !topic.empty() && topic.size() <= 96 &&
           std::all_of(topic.begin(), topic.end(),
                       [](unsigned char value) { return value >= 0x20 && value != 0x7f; });
}

bool IsAcknowledgement(std::string_view content) {
    std::string normalized;
    normalized.reserve(content.size());
    bool pending_space = false;
    for (unsigned char value : content) {
        if (value < 0x80 && std::isspace(value)) {
            pending_space = !normalized.empty();
            continue;
        }
        if (value < 0x80 && std::ispunct(value)) {
            pending_space = !normalized.empty();
            continue;
        }
        if (pending_space) {
            normalized.push_back(' ');
            pending_space = false;
        }
        normalized.push_back(value < 0x80 ? static_cast<char>(std::tolower(value))
                                          : static_cast<char>(value));
    }
    while (!normalized.empty() && normalized.back() == ' ')
        normalized.pop_back();

    return normalized == "ok" || normalized == "okay" || normalized == "oke" ||
           normalized == "ok rồi" || normalized == "ok nhé" || normalized == "ok tiếp tục" ||
           normalized == "được" || normalized == "Được" || normalized == "được rồi" ||
           normalized == "Được rồi" || normalized == "được nhé" || normalized == "Được nhé" ||
           normalized == "vâng" || normalized == "ừ" || normalized == "Ừ" ||
           normalized == "ừ rồi" || normalized == "Ừ rồi" || normalized == "đồng ý" ||
           normalized == "Đồng ý" || normalized == "rồi" || normalized == "Rồi" ||
           normalized == "tiếp tục";
}

std::string BoundedDisplayContent(std::string_view content) {
    constexpr size_t kMaxDisplayBytes = 240;
    size_t length = std::min(content.size(), kMaxDisplayBytes);
    while (length > 0 && length < content.size() &&
           (static_cast<unsigned char>(content[length]) & 0xC0) == 0x80) {
        --length;
    }
    if (length > 0 && length < content.size()) {
        const auto lead = static_cast<unsigned char>(content[length - 1]);
        if ((lead & 0xE0) == 0xC0 || (lead & 0xF0) == 0xE0 || (lead & 0xF8) == 0xF0)
            --length;
    }
    return std::string(content.substr(0, length));
}

}  // namespace

LearningDisplay QuickLearningSession::DisplayState() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!active_)
        return {};
    const char* level = difficulty_ == 0 ? "Dễ" : difficulty_ == 1 ? "Vừa" : "Khó";
    return {
        topic_,
        (tutor_mode_ ? "Gia sư · Câu " : "Câu ") + std::to_string(questions_) + "/10 - " + level,
        "Đúng " + std::to_string(correct_) + "  Sai " + std::to_string(incorrect_) + "  Bỏ " +
            std::to_string(skipped_),
        feedback_,
        accent_,
        question_,
        hint_,
        questions_,
        display_title_,
        display_content_};
}

bool QuickLearningSession::UpdateDisplayContent(std::string_view role, std::string_view content) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!active_ || !displaying_detail_ || content.empty() ||
        (role != "user" && role != "assistant"))
        return false;

    if (role == "user" && content.size() <= 64 && IsAcknowledgement(content)) {
        ClearDetail();
        return true;
    }

    display_title_ = role == "user" ? "BẠN HỎI" : detail_title_;
    display_content_ = BoundedDisplayContent(content);
    return true;
}

void QuickLearningSession::SetDetail(std::string_view title, std::string_view content) {
    displaying_detail_ = true;
    detail_title_ = title;
    display_title_ = detail_title_;
    display_content_ = BoundedDisplayContent(content);
}

void QuickLearningSession::ClearDetail() {
    displaying_detail_ = false;
    detail_title_.clear();
    display_title_.clear();
    display_content_.clear();
}

void QuickLearningSession::Reset() {
    feedback_ = "Sẵn sàng";
    accent_ = 0x5DE4FF;
    active_ = false;
    tutor_mode_ = false;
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
    ClearDetail();
}

std::expected<int, std::string> QuickLearningSession::ParseDifficulty(std::string_view difficulty) {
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
    return "questions=" + std::to_string(questions_) + ", correct=" + std::to_string(correct_) +
           ", incorrect=" + std::to_string(incorrect_) + ", skipped=" + std::to_string(skipped_) +
           ", unclear=" + std::to_string(unclear_);
}

std::expected<std::string, std::string> QuickLearningSession::Command(std::string_view action,
                                                                      std::string_view topic,
                                                                      std::string_view difficulty,
                                                                      std::string_view result,
                                                                      std::string_view text) {
    if (text.size() > 240 || text.find_first_of("\r\n") != std::string_view::npos)
        return std::unexpected("Dùng text một dòng tối đa 240 byte.");
    std::lock_guard<std::mutex> lock(mutex_);

    if (action == "start" || action == "start_tutor") {
        const bool tutor_mode = action == "start_tutor";
        if (active_)
            return std::unexpected("Đang có một phiên học. Hãy tiếp tục hoặc dừng phiên đó trước.");
        if (topic.empty())
            return tutor_mode
                       ? "Chưa bắt đầu Gia sư. Hãy hỏi người dùng môn, chủ đề và lớp hoặc trình độ "
                         "muốn học."
                       : "Chưa bắt đầu. Hãy hỏi người dùng chủ đề hoặc mức độ còn thiếu (dễ, vừa, "
                         "khó).";
        if (!IsValidTopic(topic))
            return std::unexpected("Chủ đề phải từ 1 đến 96 byte và không chứa ký tự điều khiển.");
        auto parsed_difficulty = tutor_mode && difficulty.empty()
                                     ? std::expected<int, std::string>(1)
                                     : ParseDifficulty(difficulty);
        if (!parsed_difficulty)
            return std::unexpected(parsed_difficulty.error());
        active_ = true;
        ClearDetail();
        tutor_mode_ = tutor_mode;
        topic_ = topic;
        difficulty_ = *parsed_difficulty;
        if (tutor_mode_)
            return "Đã bắt đầu Gia sư, phạm vi " + topic_ + ", mức " +
                   std::string(DifficultyName(difficulty_)) +
                   ". Giao diện Gia sư đã bật. Gọi "
                   "action=question với một bài tập ngắn phù hợp; không đưa đáp án vào đề. Sau "
                   "đó giảng một ý nhỏ bằng ví dụ cụ thể rồi mời người học trả lời.";
        return "Phiên học đã sẵn sàng; chủ đề do người dùng chọn đã được giữ trong phiên. "
               "Hãy gọi action=question kèm text chứa đề bài để hiển thị trước khi đọc.";
    }

    if (action == "status") {
        if (!active_)
            return "active=false";
        return std::string("active=true, mode=") + (tutor_mode_ ? "tutor" : "quick") +
               ", topic=" + topic_ + ", difficulty=" + DifficultyName(difficulty_) +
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
        ClearDetail();
        ++questions_;
        feedback_ = "Chờ trả lời";
        accent_ = 0x5DE4FF;
        awaiting_answer_ = true;
        hints_for_question_ = 0;
        return std::string("question=") + std::to_string(questions_) + ", topic=" + topic_ +
               ", difficulty=" + DifficultyName(difficulty_) +
               (tutor_mode_
                    ? ". Gia sư: hỏi đúng một bài ngắn theo môn, chủ đề và lớp/trình độ trong "
                      "phiên; "
                      "không kèm đáp án, dừng để chờ người học trả lời."
                    : ". Hãy hỏi đúng một câu về chủ đề của phiên, rồi dừng để chờ trả lời.");
    }

    if (action == "hint") {
        if (!awaiting_answer_)
            return std::unexpected("Chưa có câu hỏi đang chờ gợi ý.");
        if (hints_for_question_ >= 2)
            return std::unexpected("Câu hỏi này đã nhận đủ hai gợi ý.");
        hint_ = text;
        ++hints_for_question_;
        SetDetail("GỢI Ý", text);
        feedback_ = hints_for_question_ == 1 ? "Gợi ý 1/2" : "Gợi ý 2/2";
        accent_ = 0xFFCE70;
        return tutor_mode_
                   ? "Đưa một gợi ý sư phạm ngắn, từng bước, không tiết lộ đáp án cuối; hỏi lại "
                     "cùng bài và chờ học sinh."
                   : "Hãy đưa một gợi ý ngắn, không tiết lộ đáp án, rồi hỏi lại cùng câu hỏi.";
    }

    if (action == "answer") {
        if (!awaiting_answer_)
            return std::unexpected("Không có câu trả lời nào đang chờ chấm.");
        if (result == "unclear") {
            ClearDetail();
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
        SetDetail(result == "correct" ? "GIẢI THÍCH" : "TRAO ĐỔI");
        // In tutor mode, keep a wrong answer on the same exercise so the learner
        // can retry without opening another question or losing the TFT prompt.
        awaiting_answer_ = tutor_mode_ && result != "correct";
        const char* verdict = result == "correct" ? "Đã ghi nhận câu trả lời đúng."
                                                  : "Đã ghi nhận câu trả lời chưa đúng.";
        return std::string(verdict) + " " + Progress() +
               ", next_difficulty=" + DifficultyName(difficulty_) +
               (tutor_mode_ && result != "correct"
                    ? ". Câu hỏi vẫn đang mở để người học thử lại. Phản hồi nhẹ nhàng, không nêu "
                      "đáp án ngay; có thể gọi hint trước khi chờ câu trả lời mới. Không gọi "
                      "action=question cho tới khi câu này được trả lời đúng hoặc bỏ qua."
                : tutor_mode_
                    ? ". Câu này đã đóng. Phản hồi như gia sư, giải thích bước đúng bằng lời đơn "
                      "giản và thân thiện; hỏi người dùng có muốn học tiếp không. Chỉ sau khi họ "
                      "đồng ý mới gọi action=question để mở câu mới trước khi đọc câu đó."
                    : ". Hãy phản hồi thân thiện, giải thích ngắn; sau đó gọi action=question nếu "
                      "tiếp tục.");
    }

    if (action == "skip") {
        if (!awaiting_answer_)
            return std::unexpected("Không có câu hỏi nào để bỏ qua.");
        ++skipped_;
        feedback_ = "Đã bỏ qua";
        accent_ = 0xFFCE70;
        awaiting_answer_ = false;
        SetDetail("ĐÁP ÁN", text);
        hints_for_question_ = 0;
        correct_streak_ = 0;
        incorrect_streak_ = 0;
        return "Đã ghi câu này là bỏ qua, không tính đúng hoặc sai. " + Progress() +
               (tutor_mode_
                    ? ". Nếu chắc chắn, hướng dẫn cách giải từng bước ngắn và nêu đáp án; nếu "
                      "không "
                      "chắc, nói rõ chưa xác minh. Hỏi người dùng muốn tiếp tục rồi gọi "
                      "action=question."
                    : ". Nếu biết chắc đáp án, hãy đọc đáp án và giải thích ngắn; không đoán. "
                      "Gọi action=question để tiếp tục.");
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
        ClearDetail();
        feedback_ = "Đổi chủ đề";
        accent_ = 0x5DE4FF;
        hints_for_question_ = 0;
        correct_streak_ = 0;
        incorrect_streak_ = 0;
        return std::string("Đã đổi chủ đề; giữ kết quả đã ghi nhận, mức độ hiện tại là ") +
               DifficultyName(difficulty_) +
               (tutor_mode_ ? ". Giữ chế độ Gia sư; dùng môn/chủ đề/lớp-trình độ mới đã chọn. Gọi "
                              "action=question để tạo bài mới phù hợp."
                            : ". Gọi action=question để bắt đầu câu mới.");
    }

    if (action == "stop") {
        const std::string summary =
            std::string(tutor_mode_ ? "Đã kết thúc buổi Gia sư. " : "Đã kết thúc phiên học. ") +
            Progress() + ", final_difficulty=" + DifficultyName(difficulty_) + ".";
        Reset();
        return summary;
    }

    if (action == "display") {
        if (text.find_first_not_of(" \t") == std::string_view::npos)
            return std::unexpected("Gửi nội dung ngắn cần hiển thị qua text.");
        SetDetail("GIẢI ĐÁP", text);
        return "Đã đưa nội dung giải đáp lên OLED phụ. Có thể gọi question để trở lại tiến độ.";
    }

    return std::unexpected(
        "action chỉ nhận start, start_tutor, question, answer, hint, skip, "
        "display, change_topic, status hoặc stop.");
}

}  // namespace kynangso
