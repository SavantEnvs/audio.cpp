// Server and CLI request JSON: the body of POST /v1/audio/speech, /v1/audio/transcriptions,
// /v1/models/load (and a CLI/workflow request file). The input is the request body text.
// It goes through the server's own parse_request_body, then each reader of the parsed body:
// build_speech_request (voice_ref base64 WAVs, options, speed), build_openai_transcription_request,
// model_config_from_json and cli::build_request_from_json (base64 / data-URI artifacts).
// File paths in the body resolve against a base directory that does not exist; nothing is written.
#include "server_protocol.h"
#include "../cli/request.h"

#include <cstdint>
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    namespace server = minitts::server;
    const std::filesystem::path base("/nonexistent-mayhem-request-base");
    engine::io::json::Value body;
    try {
        body = server::parse_request_body(std::string_view(reinterpret_cast<const char *>(data), size));
    } catch (const std::exception &) {
        return 0;
    }
    const std::optional<std::filesystem::path> voice_dir;
    const std::unordered_map<std::string, server::RuntimeVoicePreset> presets;
    const std::optional<server::RuntimeVoicePreset> default_preset;
    const std::unordered_map<std::string, std::string> default_options;
    const server::SpeechRequestContext context{base, voice_dir, presets, default_preset, true, true, true,
                                               default_options};
    try {
        (void) server::require_request_model_id(body);
    } catch (const std::exception &) {
    }
    try {
        (void) server::build_speech_request(body, context);
    } catch (const std::exception &) {
    }
    try {
        (void) server::build_openai_transcription_request(body, base, true, nullptr);
    } catch (const std::exception &) {
    }
    try {
        (void) server::model_config_from_json(body, base, true);
    } catch (const std::exception &) {
    }
    try {
        (void) server::parse_busy_timeout_override(body);
    } catch (const std::exception &) {
    }
    try {
        (void) minitts::cli::build_request_from_json(body, base);
    } catch (const std::exception &) {
    }
    return 0;
}
