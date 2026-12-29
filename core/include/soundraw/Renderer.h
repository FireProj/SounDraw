#pragma once
#include <vector>
#include "soundraw/Audio.h"
#include "soundraw/Region.h"

namespace soundraw {

enum class RenderMode { Bounce, Wet };

// Task 1: nessun effetto. Bounce = dry identico, Wet = silenzio.
AudioBuffer render(const AudioBuffer& dry, const std::vector<Region>& regions, RenderMode mode);

} // namespace soundraw
