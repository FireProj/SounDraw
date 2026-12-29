#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace soundraw {

// Audio planare: channels[canale][frame].
struct AudioBuffer {
    std::uint32_t sampleRate = 0;
    std::vector<std::vector<float>> channels;

    std::size_t numChannels() const { return channels.size(); }
    std::size_t numFrames() const { return channels.empty() ? 0 : channels.front().size(); }
};

} // namespace soundraw
