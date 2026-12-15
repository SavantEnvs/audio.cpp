// TTS text normalizer: engine::text::normalization::Frontend::normalize / analyze for one of the
// built-in languages (first byte), over the rest of the input as UTF-8 text.
#include "engine/framework/text/TN/frontend.h"
#include "engine/framework/text/TN/languages.h"
#include <array>
#include <cstdint>
#include <exception>
#include <memory>
#include <string_view>
#include <vector>

namespace {
constexpr std::array<const char *, 17> kTags = {"en", "zh", "ja", "da", "fr", "de", "es", "ko", "ru",
                                                 "it", "tr", "nl", "hu", "cs", "vi", "hi", "ar"};
// Frontends are built once and only read afterwards (normalize/analyze are const).
const std::vector<std::unique_ptr<engine::text::normalization::Frontend>> & frontends() {
    static const auto all = [] {
        std::vector<std::unique_ptr<engine::text::normalization::Frontend>> v;
        for (const char * tag : kTags) {
            v.push_back(std::make_unique<engine::text::normalization::Frontend>(
                engine::text::normalization::make_language(tag)));
        }
        return v;
    }();
    return all;
}
}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    if (size < 1) return -1;
    const auto & fe = *frontends()[data[0] % kTags.size()];
    std::string_view text(reinterpret_cast<const char *>(data) + 1, size - 1);
    try {
        if (data[0] & 0x80) {
            (void) fe.analyze(text);
        } else {
            (void) fe.normalize(text);
        }
    } catch (const std::exception &) {
    }
    return 0;
}
