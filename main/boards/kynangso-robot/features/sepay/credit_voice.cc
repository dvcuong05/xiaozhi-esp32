#include "features/sepay/credit_voice.h"

#include <atomic>
#include <cstring>

#include "application.h"

#include "assets/lang_config.h"
#include "esp_heap_caps.h"
#include "esp_crc.h"
#include "features/storage/sd_storage.h"

namespace kynangso {
namespace {
enum Token : uint8_t {
    Ten = 10, Tens, Mot, Lam, Hundred, Odd, Thousand, Million, Billion, Dong, Intro, Hidden, Demo
};

struct Phrase {
    // Five groups of at most five words, six scale words, intro, demo and currency.
    uint8_t words[36];
    int count;
    uint32_t generation;

    void Add(int token) { words[count++] = static_cast<uint8_t>(token); }

    void Compose(const std::string& digits, bool demo) {
        count = 0;
        if (demo)
            Add(Demo);
        if (digits.empty()) {
            Add(Hidden);
            return;
        }
        Add(Intro);
        std::string padded((3 - digits.size() % 3) % 3, '0');
        padded += digits;
        for (size_t i = 0; i < padded.size(); i += 3) {
            const int h = padded[i] - '0', t = padded[i + 1] - '0', u = padded[i + 2] - '0';
            const int scale = (padded.size() - i) / 3 - 1;
            if (!h && !t && !u) {
                // 1,000,000,000,000 is “một nghìn tỷ”.
                if (scale == 3)
                    Add(Billion);
                continue;
            }
            if (h || i) {
                Add(h);
                Add(Hundred);
            }
            if (t > 1) {
                Add(t);
                Add(Tens);
            } else if (t == 1) {
                Add(Ten);
            } else if (u && (h || i)) {
                Add(Odd);
            }
            if (u)
                Add(u == 1 && t > 1 ? Mot : u == 5 && t ? Lam : static_cast<Token>(u));
            if (scale == 4 || scale == 1)
                Add(Thousand);
            else if (scale == 3)
                Add(Billion);
            else if (scale == 2)
                Add(Million);
        }
        Add(Dong);
    }

    void Play(SdStorage& storage) const {
        auto& app = Application::GetInstance();
        auto& audio = app.GetAudioService();
        FILE* file = nullptr;
        constexpr size_t limit = 65536;
        size_t size = 0;
        std::unique_ptr<uint8_t, decltype(&heap_caps_free)> pack(nullptr, heap_caps_free);
        if (storage.OpenAudioFile("/robot/sounds/banking/sepay_vi.pack", file)) {
            pack.reset(static_cast<uint8_t*>(heap_caps_malloc(limit, MALLOC_CAP_SPIRAM)));
            if (pack && !storage.ReadAudioFile(file, reinterpret_cast<char*>(pack.get()), limit, size))
                size = 0;
            storage.CloseAudioFile(file);
        }
        const auto* data = pack.get();
        uint32_t crc = 0;
        if (size >= 100)
            std::memcpy(&crc, data + size - 4, 4);
        if (size < 100 || size == limit || esp_crc32_le(0, data, size - 4) != crc) {
            if (app.GetDeviceState() == kDeviceStateIdle && audio.IsPlaybackIdle() &&
                audio.GetPlaybackGeneration() == generation)
                audio.PlaySound(Lang::Sounds::OGG_POPUP);
            return;
        }
        size -= 4;
        for (int i = 0; i < count; ++i) {
            uint32_t offsets[2];
            std::memcpy(offsets, data + words[i] * 4, sizeof(offsets));
            if (offsets[0] >= offsets[1] || offsets[1] > static_cast<uint32_t>(size))
                return;
            auto pos = offsets[0];
            while (pos < offsets[1]) {
                if (app.GetDeviceState() != kDeviceStateIdle || offsets[1] - pos < 2)
                    return;
                const int length = data[pos] | (data[pos + 1] << 8);
                pos += 2;
                if (!length || length > 1275 || pos + length > offsets[1])
                    return;
                auto packet = std::make_unique<AudioStreamPacket>();
                packet->sample_rate = 16000;
                packet->frame_duration = 60;
                packet->source = AudioPlaybackSource::Effect;
                packet->payload.assign(data + pos, data + pos + length);
                if (!audio.PushPacketToDecodeQueue(std::move(packet), true, generation))
                    return;
                pos += length;
                vTaskDelay(pdMS_TO_TICKS(55));
            }
        }
    }
};

std::atomic<bool> speaking{false};
Phrase phrase{};
}  // namespace

bool SpeakCredit(SdStorage& storage, const std::string& digits, bool demo) {
    if (digits.size() > 15 || digits.find_first_not_of("0123456789") != std::string::npos)
        return false;
    auto& audio = Application::GetInstance().GetAudioService();
    if (!audio.IsPlaybackIdle() || speaking.exchange(true))
        return true;  // Skip overlapping announcements.
    phrase.Compose(digits, demo);
    phrase.generation = audio.GetPlaybackGeneration();
    auto task = [](void* arg) {
        phrase.Play(*static_cast<SdStorage*>(arg));
        speaking.store(false);
        vTaskDelete(nullptr);
    };
    if (xTaskCreate(task, "credit_voice", 5120, &storage, 3, nullptr) == pdPASS)
        return true;
    speaking.store(false);
    return false;
}
}  // namespace kynangso
