#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include "soundraw/Renderer.h"
#include "soundraw/Wav.h"

namespace fs = std::filesystem;
using namespace soundraw;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FALLITO riga %d: %s\n", __LINE__, #x); ++failures; } } while (0)

template <class F> static bool throws(F f) {
    try { f(); } catch (const std::runtime_error&) { return true; }
    return false;
}

static void writeText(const fs::path& p, const std::string& s) {
    std::ofstream(p, std::ios::binary) << s;
}

static std::string region(const std::string& id, const std::string& fx, long long s, long long e) {
    return "{\"id\":\"" + id + "\",\"effectType\":\"" + fx + "\",\"startSample\":" + std::to_string(s)
         + ",\"endSample\":" + std::to_string(e) + "}";
}

static std::string doc(const std::string& regions) { return "{\"version\":1,\"regions\":[" + regions + "]}"; }

// WAV PCM minimo scritto a mano, per provare la decodifica intera.
static void writePcm(const fs::path& p, int bits, const std::string& data) {
    auto le = [](unsigned v, int n) {
        std::string s;
        for (int i = 0; i < n; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF);
        return s;
    };
    const unsigned block = static_cast<unsigned>(bits / 8);
    const unsigned len = static_cast<unsigned>(data.size());
    writeText(p, "RIFF" + le(36 + len + (len & 1), 4) + "WAVEfmt " + le(16, 4) + le(1, 2) + le(1, 2)
                 + le(48000, 4) + le(48000 * block, 4) + le(block, 2) + le(static_cast<unsigned>(bits), 2)
                 + "data" + le(len, 4) + data + std::string(len & 1, '\0'));
}

int main() {
    const fs::path dir = fs::temp_directory_path() / "soundraw-tests";
    fs::create_directories(dir);
    const fs::path wav = dir / "a.wav", json = dir / "r.json";

    // Round trip float: bit identico, anche oltre 0 dBFS.
    AudioBuffer a;
    a.sampleRate = 44100;
    a.channels = {{0.0f, 1.5f, -1.0f, 1.0e-7f}, {0.25f, -0.5f, 0.75f, -0.125f}};
    writeWav(wav, a);
    const AudioBuffer b = readWav(wav);
    CHECK(b.sampleRate == 44100);
    CHECK(b.channels == a.channels);

    // PCM 16 e 24 bit: estremi esatti.
    writePcm(wav, 16, std::string("\x00\x80\xff\x7f\x00\x00", 6));
    const AudioBuffer p16 = readWav(wav);
    CHECK(p16.numFrames() == 3);
    CHECK(p16.channels[0][0] == -1.0f);
    CHECK(p16.channels[0][1] == 32767.0f / 32768.0f);
    writePcm(wav, 24, std::string("\x00\x00\x80\x01\x00\x00\xff\xff\xff", 9));
    const AudioBuffer p24 = readWav(wav);
    CHECK(p24.numFrames() == 3);
    CHECK(p24.channels[0][0] == -1.0f);
    CHECK(p24.channels[0][1] == 1.0f / 8388608.0f);
    CHECK(p24.channels[0][2] == -1.0f / 8388608.0f);

    // File corrotti: errore pulito, mai crash.
    writeWav(wav, a);
    fs::resize_file(wav, fs::file_size(wav) - 3);
    CHECK(throws([&] { readWav(wav); }));
    writeText(wav, "non un wav, solo testo");
    CHECK(throws([&] { readWav(wav); }));
    CHECK(throws([&] { readWav(dir / "non-esiste.wav"); }));

    // Regioni valide, anche sovrapposte e fino all'ultimo campione.
    writeText(json, doc(region("a", "throw", 0, 4) + "," + region("b", "reverse", 1, 4)));
    CHECK(loadRegions(json, 44100, 4).size() == 2);

    // Regioni non valide.
    for (const std::string& bad : {
             doc(region("a", "throw", 2, 2)), doc(region("a", "throw", -1, 2)),
             doc(region("a", "throw", 0, 5)), doc(region("a", "boh", 0, 2)),
             doc(region("", "throw", 0, 2)),
             doc(region("a", "throw", 0, 2) + "," + region("a", "stutter", 1, 3)),
             std::string("{\"version\":2,\"regions\":[]}"),
             std::string("{\"version\":1,\"sampleRate\":48000,\"regions\":[]}"),
             std::string("{rotto")}) {
        writeText(json, bad);
        CHECK(throws([&] { loadRegions(json, 44100, 4); }));
    }

    // Render: bounce = dry, wet = silenzio della stessa lunghezza.
    CHECK(render(a, {}, RenderMode::Bounce).channels == a.channels);
    const AudioBuffer wet = render(a, {}, RenderMode::Wet);
    CHECK(wet.numFrames() == a.numFrames() && wet.numChannels() == 2);
    CHECK(wet.channels[0] == std::vector<float>(4, 0.0f));

    fs::remove_all(dir);
    std::printf(failures == 0 ? "Tutti i test OK\n" : "%d test falliti\n", failures);
    return failures == 0 ? 0 : 1;
}
