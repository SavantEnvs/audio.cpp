// Config parsers: engine::io::json::parse / parse_jsonc (+ stringify round trip) and
// engine::io::yaml::parse_flattened_document / parse_scalar_mapping. The first byte selects one.
#include "engine/framework/io/json.h"
#include "engine/framework/io/yaml.h"
#include <cstdint>
#include <exception>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    if (size < 1) return -1;
    const uint8_t mode = data[0] & 3;
    std::string_view text(reinterpret_cast<const char *>(data) + 1, size - 1);
    try {
        switch (mode) {
        case 0: (void) engine::io::json::stringify(engine::io::json::parse(text)); break;
        case 1: (void) engine::io::json::stringify(engine::io::json::parse_jsonc(text)); break;
        case 2: (void) engine::io::yaml::parse_flattened_document(text); break;
        default: (void) engine::io::yaml::parse_scalar_mapping(text); break;
        }
    } catch (const std::exception &) {
    }
    return 0;
}
