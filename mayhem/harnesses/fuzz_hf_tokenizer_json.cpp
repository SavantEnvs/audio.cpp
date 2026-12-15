// Hugging Face tokenizer.json loader: engine::tokenizers::load_huggingface_tokenizer_json(path)
// (vocab / added_tokens / decoder parsing, id_to_token sizing), then decode_ids over ids taken
// from the last bytes of the input.
#include "engine/framework/tokenizers/hf_tokenizer_json.h"
#include "fuzz_tmpfile.h"
#include <cstdint>
#include <cstring>
#include <exception>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    // Trailer: up to 16 bytes after the last NUL (if any) are 4-byte token ids for decode_ids.
    size_t json_size = size;
    std::vector<int32_t> ids;
    const void * nul = size ? std::memchr(data, 0, size) : nullptr;
    if (nul != nullptr) {
        json_size = static_cast<const uint8_t *>(nul) - data;
        const uint8_t * p = data + json_size + 1;
        size_t rest = size - json_size - 1;
        for (size_t i = 0; i + 4 <= rest && ids.size() < 4; i += 4) {
            int32_t v;
            std::memcpy(&v, p + i, 4);
            ids.push_back(v);
        }
    }
    FuzzTempFile file(data, json_size, ".json");
    if (!file.ok()) return 0;
    try {
        auto tok = engine::tokenizers::load_huggingface_tokenizer_json(file.path());
        if (tok) {
            const auto n = static_cast<int32_t>(tok->id_to_token().size());
            std::vector<int32_t> in_range;
            for (int32_t i = 0; i < n && i < 8; ++i) in_range.push_back(i);
            (void) tok->decode_ids(in_range);
            (void) tok->decode_ids(ids);
            for (int32_t id : ids) (void) tok->is_special_token_id(id);
        }
    } catch (const std::exception &) {
    }
    return 0;
}
