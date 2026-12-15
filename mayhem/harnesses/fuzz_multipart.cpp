// Server multipart/form-data parser (uploads to /v1/audio/*): the first line of the input is the
// Content-Type header value, the rest is the request body.
#include "multipart.h"
#include <cstdint>
#include <exception>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    std::string in(reinterpret_cast<const char *>(data), size);
    const size_t nl = in.find('\n');
    std::string content_type = nl == std::string::npos ? in : in.substr(0, nl);
    std::string body = nl == std::string::npos ? std::string() : in.substr(nl + 1);
    try {
        auto boundary = minitts::server::extract_multipart_boundary(content_type);
        auto parts = minitts::server::parse_multipart_body(body, boundary ? *boundary : std::string("b"));
        (void) parts;
    } catch (const std::exception &) {
    }
    return 0;
}
