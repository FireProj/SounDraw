#pragma once
#include <filesystem>
#include "soundraw/Audio.h"

namespace soundraw {

// Legge WAV PCM 16/24/32 bit e float 32/64 bit, mono o stereo.
// Lancia std::runtime_error su file non validi.
AudioBuffer readWav(const std::filesystem::path& path);

// Scrive sempre float 32 bit: esatto per sorgenti 16/24 bit e float 32.
void writeWav(const std::filesystem::path& path, const AudioBuffer& audio);

} // namespace soundraw
