// Model package spec (JSON shipped with, or embedded in, a downloaded model): parse_jsonc then
// engine::model_spec::validate_spec, the schema validator every spec load goes through.
#include "engine/framework/io/json.h"
#include "engine/framework/model_spec/schema.h"
#include <cstdint>
#include <exception>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    try {
        const auto spec = engine::io::json::parse_jsonc(std::string_view(reinterpret_cast<const char *>(data), size));
        engine::model_spec::validate_spec(spec, "fuzz");
    } catch (const std::exception &) {
    }
    return 0;
}
