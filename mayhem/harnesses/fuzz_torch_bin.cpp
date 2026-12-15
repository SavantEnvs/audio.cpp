// PyTorch checkpoint reader: engine::assets::open_torch_bin_tensor_source(path) on the input as a
// .pth file (ZIP central directory, pickle VM, storage/shape/stride decode), then tensor reads.
#include "engine/framework/assets/torch_bin.h"
#include "fuzz_tensor_source.h"
#include "fuzz_tmpfile.h"
#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    FuzzTempFile file(data, size, ".pth");
    if (!file.ok()) return 0;
    try {
        exercise_tensor_source(engine::assets::open_torch_bin_tensor_source(file.path()));
    } catch (const std::exception &) {
    }
    return 0;
}
