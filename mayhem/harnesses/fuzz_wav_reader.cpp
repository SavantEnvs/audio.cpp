// WAV decoder: engine::audio::read_wav_f32 over the raw bytes (RIFF/RF64 chunk walk, fmt,
// PCM/float/mu-law/A-law decode). Errors are reported by std::exception.
#include "engine/framework/audio/wav_reader.h"
#include <cstdint>
#include <exception>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    try {
        auto wav = engine::audio::read_wav_f32(std::string_view(reinterpret_cast<const char *>(data), size));
        volatile float sink = 0.0f;
        for (float s : wav.samples) sink += s;
        (void) sink;
    } catch (const std::exception &) {
    }
    return 0;
}
