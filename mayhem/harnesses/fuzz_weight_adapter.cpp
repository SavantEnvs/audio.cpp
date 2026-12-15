// LoRA / PEFT / LoKr adapter files: engine::assets::read_weight_adapter(path) on the input as a
// .safetensors adapter (key parsing, rank/alpha/shape handling).
#include "engine/framework/assets/weight_adapter.h"
#include "fuzz_tmpfile.h"
#include <cstdint>
#include <exception>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    FuzzTempFile file(data, size, ".safetensors");
    if (!file.ok()) return 0;
    try {
        auto adapter = engine::assets::read_weight_adapter(file.path());
        (void) adapter;
    } catch (const std::exception &) {
    }
    return 0;
}
