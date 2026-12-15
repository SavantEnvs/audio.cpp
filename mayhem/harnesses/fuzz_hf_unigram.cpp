// Hugging Face Unigram tokenizer: load_huggingface_unigram_tokenizer(path) (model JSON, scores,
// added tokens) and encode(text). Input = tokenizer JSON, a NUL byte, then the text to encode.
#include "engine/framework/tokenizers/hf_unigram.h"
#include "fuzz_tmpfile.h"
#include <cstdint>
#include <cstring>
#include <exception>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    size_t json_size = size;
    std::string_view text = "Hello world";
    const void * nul = size ? std::memchr(data, 0, size) : nullptr;
    if (nul != nullptr) {
        json_size = static_cast<const uint8_t *>(nul) - data;
        text = std::string_view(reinterpret_cast<const char *>(data) + json_size + 1, size - json_size - 1);
    }
    FuzzTempFile file(data, json_size, ".json");
    if (!file.ok()) return 0;
    try {
        auto tok = engine::tokenizers::load_huggingface_unigram_tokenizer(file.path());
        if (tok) {
            auto ids = tok->encode(text);
            (void) ids;
        }
    } catch (const std::exception &) {
    }
    return 0;
}
