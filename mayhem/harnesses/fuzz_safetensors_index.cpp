// safetensors header parser: engine::io::load_safetensors_index(path) on the input written to a
// scratch .safetensors file (u64 header length, JSON header, dtype/shape/offset validation).
#include "engine/framework/io/safetensors.h"
#include "fuzz_tmpfile.h"
#include <cstdint>
#include <exception>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    FuzzTempFile file(data, size, ".safetensors");
    if (!file.ok()) return 0;
    try {
        auto index = engine::io::load_safetensors_index(file.path());
        (void) index;
    } catch (const std::exception &) {
    }
    return 0;
}
