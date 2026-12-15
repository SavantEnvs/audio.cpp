// safetensors weights through engine::assets::open_tensor_source(.safetensors): header parsing
// plus dtype/shape/byte-size validation and tensor reads / f32 conversion.
#include "fuzz_tensor_source.h"
#include "fuzz_tmpfile.h"
#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    FuzzTempFile file(data, size, ".safetensors");
    if (!file.ok()) return 0;
    try {
        exercise_tensor_source(engine::assets::open_tensor_source(file.path()));
    } catch (const std::exception &) {
    }
    return 0;
}
