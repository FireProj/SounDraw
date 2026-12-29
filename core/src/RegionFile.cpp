#include "soundraw/Region.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <set>
#include <stdexcept>
#include <nlohmann/json.hpp>

namespace soundraw {
namespace {

using nlohmann::json;

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error("Regioni: " + what); }

constexpr std::array<const char*, 8> kEffects{
    "throw", "reverse", "stutter", "tape", "demon", "doubler", "phone", "harmony"};

std::int64_t integer(const json& object, const char* key) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_integer()) fail(std::string("'") + key + "' deve essere un intero");
    return it->get<std::int64_t>();
}

std::string text(const json& object, const char* key) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) fail(std::string("'") + key + "' deve essere una stringa");
    return it->get<std::string>();
}

} // namespace

std::vector<Region> loadRegions(const std::filesystem::path& path,
                                std::uint32_t sampleRate,
                                std::int64_t numFrames) {
    std::ifstream in(path, std::ios::binary);
    if (!in) fail("impossibile aprire il file");
    const json root = json::parse(in, nullptr, false);
    if (root.is_discarded() || !root.is_object()) fail("JSON non valido");
    if (integer(root, "version") != 1) fail("versione non supportata");
    if (root.contains("sampleRate") && integer(root, "sampleRate") != static_cast<std::int64_t>(sampleRate))
        fail("sampleRate diverso da quello del WAV");
    const auto list = root.find("regions");
    if (list == root.end() || !list->is_array()) fail("manca l'array 'regions'");

    std::vector<Region> regions;
    std::set<std::string> ids;
    for (const auto& item : *list) {
        if (!item.is_object()) fail("ogni regione deve essere un oggetto");
        Region r{text(item, "id"), text(item, "effectType"),
                 integer(item, "startSample"), integer(item, "endSample")};
        if (r.id.empty() || !ids.insert(r.id).second) fail("id vuoto o duplicato: '" + r.id + "'");
        if (std::find(kEffects.begin(), kEffects.end(), r.effectType) == kEffects.end())
            fail("effectType sconosciuto: '" + r.effectType + "'");
        if (r.startSample < 0 || r.endSample <= r.startSample || r.endSample > numFrames)
            fail("intervallo non valido nella regione '" + r.id + "'");
        regions.push_back(std::move(r));
    }
    return regions;
}

} // namespace soundraw
