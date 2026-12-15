// GGUF model files (as `audiocpp_gguf --inspect` reads them): GgufMetadata, the embedded sidecar
// list and model spec, and open_tensor_source(.gguf) with tensor reads.
#include "engine/framework/assets/gguf_metadata.h"
#include "fuzz_tensor_source.h"
#include "fuzz_tmpfile.h"
#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    FuzzTempFile file(data, size, ".gguf");
    if (!file.ok()) return 0;
    try {
        engine::assets::GgufMetadata meta(file.path());
        (void) meta.tensor_count();
        (void) meta.find_string("general.architecture");
    } catch (const std::exception &) {
    }
    try { (void) engine::assets::gguf_embedded_sidecar_names(file.path()); } catch (const std::exception &) {}
    try { (void) engine::assets::read_gguf_embedded_model_spec(file.path()); } catch (const std::exception &) {}
    try {
        exercise_tensor_source(engine::assets::open_tensor_source(file.path()));
    } catch (const std::exception &) {
    }
    return 0;
}
