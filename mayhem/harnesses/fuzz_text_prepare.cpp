// Text clean-up helpers applied to synthesis text before the model frontends: prepare_text with
// options from the first two bytes, Unicode normalization, the English / Japanese / Chinese
// normalizers, ASCII transliteration and Hangul romanization; then the TTS request chunker
// (split_text_chunks, reached from runtime/session.cpp chunk_text_request on every speech request)
// with a codepoint budget from the third byte, in every TextChunkMode.
#include "engine/framework/text/chinese_normalization.h"
#include "engine/framework/text/chunking.h"
#include "engine/framework/text/preparation.h"
#include "engine/framework/text/text_normalization.h"
#include "engine/framework/text/transliteration/ascii.h"
#include "engine/framework/text/transliteration/korean_hangul.h"
#include <cstdint>
#include <exception>
#include <string>
#include <string_view>

using namespace engine::text;
using namespace engine::text::normalization;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    if (size < 3) return -1;
    const uint8_t a = data[0], b = data[1];
    // The budget is positive: parse_text_chunk_size_override rejects values <= 0 before any caller
    // reaches split_text_chunks.
    const int64_t budget = 1 + static_cast<int64_t>(data[2]);
    std::string_view text(reinterpret_cast<const char *>(data) + 3, size - 3);
    try {
        PreparationOptions opt;
        opt.unicode = static_cast<UnicodeForm>(a % 5);
        opt.whitespace = static_cast<Whitespace>((a / 5) % 7);
        opt.letter_case = static_cast<LetterCase>(b % 5);
        opt.quotes = static_cast<Quotes>((b / 5) % 3);
        (void) prepare_text(text, opt);
        switch ((b / 15) % 7) {
        case 0: (void) normalize_english_text(text); break;
        case 1: (void) normalize_japanese_text(text); break;
        case 2: (void) normalize_chinese_text(text); break;
        case 3: (void) transliterate_ascii(text); break;
        case 4: (void) hangul_to_latin(text); break;
        case 5: (void) normalize_english_numbers(std::string(text)); break;
        default: (void) engine::text::normalization::normalize_unicode(text, UnicodeForm::NFKD); break;
        }
        for (TextChunkMode mode : {TextChunkMode::Default, TextChunkMode::TagAware,
                                   TextChunkMode::Japanese, TextChunkMode::Endline}) {
            (void) split_text_chunks(text, budget, mode);
        }
    } catch (const std::exception &) {
    }
    return 0;
}
