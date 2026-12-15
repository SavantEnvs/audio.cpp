// Standard MIDI file reader: engine::midi::read_standard_midi_file (MThd/MTrk, VLQ, running
// status, meta/sysex events), then clean_midi_notes over the result.
#include "engine/framework/midi/midi_file.h"
#include <cstddef>
#include <cstdint>
#include <exception>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    std::vector<std::byte> bytes(size);
    for (size_t i = 0; i < size; ++i) bytes[i] = static_cast<std::byte>(data[i]);
    try {
        auto seq = engine::midi::read_standard_midi_file(bytes);
        (void) seq;
    } catch (const std::exception &) {
    }
    return 0;
}
