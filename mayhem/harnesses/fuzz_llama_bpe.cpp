// Llama/GPT-2 style BPE tokenizer: LlamaBpeTokenizer built from a tokenizer.json (model vocab,
// merges, added tokens), then encode + decode. Input = tokenizer.json, a NUL byte, one byte that
// picks the pre-tokenizer, then the text.
#include "engine/framework/tokenizers/llama_bpe.h"
#include "fuzz_tmpfile.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <exception>
#include <string>

using engine::tokenizers::LlamaBpePreTokenizer;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    static constexpr std::array<LlamaBpePreTokenizer, 6> kPre = {
        LlamaBpePreTokenizer::Gpt2, LlamaBpePreTokenizer::Llama3, LlamaBpePreTokenizer::Qwen2,
        LlamaBpePreTokenizer::Gpt4o, LlamaBpePreTokenizer::DeepseekLlm, LlamaBpePreTokenizer::Tekken};
    size_t json_size = size;
    LlamaBpePreTokenizer pre = LlamaBpePreTokenizer::Gpt2;
    std::string text = "Hello world 123!";
    const void * nul = size ? std::memchr(data, 0, size) : nullptr;
    if (nul != nullptr) {
        json_size = static_cast<const uint8_t *>(nul) - data;
        size_t rest = size - json_size - 1;
        const uint8_t * p = data + json_size + 1;
        if (rest > 0) {
            pre = kPre[p[0] % kPre.size()];
            text.assign(reinterpret_cast<const char *>(p + 1), rest - 1);
        }
    }
    FuzzTempFile file(data, json_size, ".json");
    if (!file.ok()) return 0;
    try {
        engine::tokenizers::LlamaBpeTokenizerSpec spec({}, {}, {}, file.path(), pre);
        engine::tokenizers::LlamaBpeTokenizer tok(spec);
        auto ids = tok.encode(text, true);
        (void) tok.decode(ids);
        (void) tok.decode(ids, true);
    } catch (const std::exception &) {
    }
    return 0;
}
