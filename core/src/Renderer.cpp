#include "soundraw/Renderer.h"
#include <algorithm>

namespace soundraw {

AudioBuffer render(const AudioBuffer& dry, const std::vector<Region>&, RenderMode mode) {
    AudioBuffer out = dry;
    if (mode == RenderMode::Wet)
        for (auto& channel : out.channels)
            std::fill(channel.begin(), channel.end(), 0.0f);
    return out;
}

} // namespace soundraw
