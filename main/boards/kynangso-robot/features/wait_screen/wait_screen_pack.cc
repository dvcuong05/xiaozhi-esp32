#include "features/wait_screen/wait_screen_pack.h"

#include <cJSON.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <memory>

namespace kynangso {
namespace {
constexpr size_t kMaxThemeJsonBytes = 16 * 1024;
constexpr size_t kMaxArchiveEntries = 16;

uint16_t Read16(const uint8_t* data) {
    return static_cast<uint16_t>(data[0] | (static_cast<uint16_t>(data[1]) << 8));
}

uint32_t Read32(const uint8_t* data) {
    return static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) |
           (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
}

uint32_t Crc32(const uint8_t* data, size_t size) {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc & 1) ? 0xEDB88320 ^ (crc >> 1) : crc >> 1;
    }
    return crc ^ 0xFFFFFFFF;
}

bool SafeArchivePath(const uint8_t* name, size_t size) {
    if (size == 0 || size > 96 || name[0] == '/' || name[0] == '\\')
        return false;
    std::string path(reinterpret_cast<const char*>(name), size);
    if (path.find('\0') != std::string::npos || path.find('\\') != std::string::npos ||
        path.find(":") != std::string::npos)
        return false;
    size_t start = 0;
    while (start <= path.size()) {
        const size_t end = path.find('/', start);
        const auto part =
            path.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (part == ".." || part == ".")
            return false;
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return true;
}

bool ParseColor(const cJSON* value, uint32_t& color) {
    if (!cJSON_IsString(value) || value->valuestring == nullptr)
        return false;
    const char* text = value->valuestring;
    if (std::strlen(text) != 7 || text[0] != '#')
        return false;
    uint32_t parsed = 0;
    for (int i = 1; i < 7; ++i) {
        const char c = text[i];
        uint32_t digit = 0;
        if (c >= '0' && c <= '9')
            digit = static_cast<uint32_t>(c - '0');
        else if (c >= 'a' && c <= 'f')
            digit = static_cast<uint32_t>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F')
            digit = static_cast<uint32_t>(c - 'A' + 10);
        else
            return false;
        parsed = (parsed << 4) | digit;
    }
    color = parsed;
    return true;
}

bool IsDynamicElement(const char* id) {
    static constexpr const char* ids[] = {"time_group",  "date",     "location", "temp",
                                          "description", "humidity", "wind",     "greeting",
                                          "rainprob",    "amlich",   "dow"};
    return std::any_of(std::begin(ids), std::end(ids),
                       [id](const char* candidate) { return std::strcmp(id, candidate) == 0; });
}

bool ReadInteger(const cJSON* object, const char* key, int minimum, int maximum, int& output,
                 bool required = true) {
    const auto* value = cJSON_GetObjectItemCaseSensitive(object, key);
    if (!value)
        return !required;
    if (!cJSON_IsNumber(value) || value->valuedouble < minimum || value->valuedouble > maximum ||
        value->valuedouble != static_cast<double>(static_cast<int>(value->valuedouble)))
        return false;
    output = static_cast<int>(value->valuedouble);
    return true;
}

bool ParseTheme(const uint8_t* bytes, size_t size, const std::string& expected_id,
                const uint8_t* rgb565, WaitScreenPack& pack, std::string& error) {
    if (size == 0 || size > kMaxThemeJsonBytes)
        return false;
    std::string json(reinterpret_cast<const char*>(bytes), size);
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_ParseWithLength(json.c_str(), size),
                                                         cJSON_Delete);
    if (!root || !cJSON_IsObject(root.get()))
        return false;
    const auto* version = cJSON_GetObjectItemCaseSensitive(root.get(), "schema_version");
    const auto* screen = cJSON_GetObjectItemCaseSensitive(root.get(), "screen");
    const auto* elements = cJSON_GetObjectItemCaseSensitive(root.get(), "elements");
    const auto* clock_style = cJSON_GetObjectItemCaseSensitive(root.get(), "clock_style");
    if (!cJSON_IsNumber(version) || version->valuedouble != 1 || !cJSON_IsObject(screen) ||
        !cJSON_IsObject(elements) || cJSON_GetArraySize(elements) > 32) {
        error = "Theme cần schema_version 1, screen và elements.";
        return false;
    }
    if (clock_style && (!cJSON_IsString(clock_style) || clock_style->valuestring == nullptr ||
                        (std::strcmp(clock_style->valuestring, "standard") != 0 &&
                         std::strcmp(clock_style->valuestring, "flip") != 0))) {
        error = "Kiểu đồng hồ trong theme không hợp lệ.";
        return false;
    }
    pack.flip_clock =
        cJSON_IsString(clock_style) && std::strcmp(clock_style->valuestring, "flip") == 0;
    int width = 0, height = 0;
    if (!ReadInteger(screen, "width", kWaitScreenWidth, kWaitScreenWidth, width) ||
        !ReadInteger(screen, "height", kWaitScreenHeight, kWaitScreenHeight, height) ||
        !ParseColor(cJSON_GetObjectItemCaseSensitive(screen, "bg_color"), pack.background_color)) {
        error = "Theme phải dùng màn hình 240×240 và màu nền #RRGGBB.";
        return false;
    }

    const auto* name = cJSON_GetObjectItemCaseSensitive(root.get(), "name");
    if (cJSON_IsString(name) && name->valuestring && std::strlen(name->valuestring) <= 64)
        pack.name = name->valuestring;
    if (pack.name.empty())
        pack.name = expected_id;

    for (auto* item = elements->child; item; item = item->next) {
        if (!item->string || !IsDynamicElement(item->string))
            continue;
        const auto* enabled = cJSON_GetObjectItemCaseSensitive(item, "enabled");
        if (enabled && !cJSON_IsBool(enabled)) {
            error = "Trạng thái thành phần không hợp lệ.";
            return false;
        }
        if (cJSON_IsFalse(enabled))
            continue;
        WaitScreenElement element;
        element.id = item->string;
        if (!ReadInteger(item, "x", 0, kWaitScreenWidth - 1, element.x) ||
            !ReadInteger(item, "y", 0, kWaitScreenHeight - 1, element.y) ||
            !ReadInteger(item, "size", 8, 64, element.size) ||
            !ReadInteger(item, "w", 1, kWaitScreenWidth, element.width, false) ||
            !ParseColor(cJSON_GetObjectItemCaseSensitive(item, "color"), element.color)) {
            error =
                std::string("Vị trí, cỡ chữ hoặc màu của thành phần không hợp lệ: ") + item->string;
            return false;
        }
        const auto* text = cJSON_GetObjectItemCaseSensitive(item, "text");
        if (cJSON_IsString(text) && text->valuestring && std::strlen(text->valuestring) <= 64)
            element.text = text->valuestring;
        if (element.width == 0)
            element.width = kWaitScreenWidth - element.x;
        if (element.id == "time_group" || element.id == "date" || element.id == "location" ||
            element.id == "temp" || element.id == "description" || element.id == "greeting" ||
            element.id == "humidity" || element.id == "wind" || element.id == "rainprob" ||
            element.id == "amlich" || element.id == "dow")
            pack.elements.push_back(std::move(element));
    }

    const auto* weather = cJSON_GetObjectItemCaseSensitive(root.get(), "weather_icon");
    if (weather && cJSON_IsObject(weather)) {
        const auto* enabled = cJSON_GetObjectItemCaseSensitive(weather, "enabled");
        if (!cJSON_IsBool(enabled)) {
            error = "Cấu hình biểu tượng thời tiết không hợp lệ.";
            return false;
        }
        pack.weather_icon.enabled = cJSON_IsTrue(enabled);
        if (pack.weather_icon.enabled &&
            (!ReadInteger(weather, "x", 0, kWaitScreenWidth - 1, pack.weather_icon.x) ||
             !ReadInteger(weather, "y", 0, kWaitScreenHeight - 1, pack.weather_icon.y) ||
             !ReadInteger(weather, "size", 20, 96, pack.weather_icon.size))) {
            error = "Vị trí biểu tượng thời tiết không hợp lệ.";
            return false;
        }
    }
    pack.id = expected_id;
    pack.background_rgb565 = rgb565;
    pack.background_size = rgb565 ? kWaitScreenRgb565Bytes : 0;
    return true;
}
}  // namespace

bool ParseWaitScreenPack(std::shared_ptr<const uint8_t> archive, size_t archive_size,
                         const std::string& expected_id, WaitScreenPack& pack, std::string& error) {
    error = "Gói .packl không hợp lệ.";
    if (!archive || archive_size < 22 || archive_size > kWaitScreenPackMaxBytes ||
        expected_id.empty() || expected_id.size() > 32)
        return false;
    for (const unsigned char c : expected_id)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
            return false;

    const uint8_t* theme_json = nullptr;
    size_t theme_size = 0;
    const uint8_t* background = nullptr;
    size_t cursor = 0;
    size_t entries = 0;
    while (cursor + 4 <= archive_size) {
        const uint32_t signature = Read32(archive.get() + cursor);
        if (signature == 0x02014B50 || signature == 0x06054B50)
            break;
        if (signature != 0x04034B50 || cursor + 30 > archive_size ||
            ++entries > kMaxArchiveEntries) {
            error = "Gói ZIP có cấu trúc không được hỗ trợ.";
            return false;
        }
        const uint8_t* header = archive.get() + cursor;
        const uint16_t flags = Read16(header + 6);
        const uint16_t method = Read16(header + 8);
        const uint32_t crc = Read32(header + 14);
        const uint32_t compressed = Read32(header + 18);
        const uint32_t uncompressed = Read32(header + 22);
        const uint16_t name_size = Read16(header + 26);
        const uint16_t extra_size = Read16(header + 28);
        const size_t data_offset = cursor + 30u + name_size + extra_size;
        if ((flags & ~0x0800u) != 0 || method != 0 || compressed != uncompressed ||
            !SafeArchivePath(header + 30, name_size) || data_offset > archive_size ||
            compressed > archive_size - data_offset) {
            error = "Gói chỉ nhận ZIP STORE, đường dẫn an toàn và không mã hóa.";
            return false;
        }
        if (Crc32(archive.get() + data_offset, uncompressed) != crc) {
            error = "Dữ liệu bên trong .packl bị lỗi CRC.";
            return false;
        }
        const std::string path(reinterpret_cast<const char*>(header + 30), name_size);
        if (path == "theme.json") {
            if (theme_json != nullptr || uncompressed > kMaxThemeJsonBytes)
                return false;
            theme_json = archive.get() + data_offset;
            theme_size = uncompressed;
        } else if (path == "assets/runtime/bg.rgb565") {
            if (background != nullptr || uncompressed != kWaitScreenRgb565Bytes)
                return false;
            background = archive.get() + data_offset;
        }
        cursor = data_offset + compressed;
    }
    if (theme_json == nullptr || cursor + 4 > archive_size) {
        error = "Gói thiếu theme.json hoặc kết thúc ZIP không hợp lệ.";
        return false;
    }
    WaitScreenPack candidate;
    if (!ParseTheme(theme_json, theme_size, expected_id, background, candidate, error))
        return false;
    candidate.archive = std::move(archive);
    pack = std::move(candidate);
    error.clear();
    return true;
}

}  // namespace kynangso
