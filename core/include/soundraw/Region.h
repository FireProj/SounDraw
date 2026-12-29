#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace soundraw {

// Versione minima. Parametri, shapeCurve, bypass e CRUD arrivano nel Task 2.
struct Region {
    std::string id;
    std::string effectType;
    std::int64_t startSample = 0; // incluso
    std::int64_t endSample = 0;   // escluso
};

// Legge e valida il file regioni rispetto all'audio a cui si applica.
// Lancia std::runtime_error con un messaggio leggibile.
std::vector<Region> loadRegions(const std::filesystem::path& path,
                                std::uint32_t sampleRate,
                                std::int64_t numFrames);

} // namespace soundraw
