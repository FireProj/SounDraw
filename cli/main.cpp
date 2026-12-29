#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "soundraw/Renderer.h"
#include "soundraw/Wav.h"

namespace fs = std::filesystem;
using namespace soundraw;

namespace {

const char* kUsage =
    "Uso:\n"
    "  soundraw-cli gen <out.wav>\n"
    "  soundraw-cli render --input <voce.wav> --regions <regioni.json> --output <out.wav> [--mode bounce|wet]\n"
    "  soundraw-cli null <a.wav> <b.wav>\n";

// Segnale di prova: 2 s, 48 kHz, stereo, burst sinusoidali di ampiezza nota.
void generate(const fs::path& out) {
    AudioBuffer a;
    a.sampleRate = 48000;
    a.channels.assign(2, std::vector<float>(96000, 0.0f));
    const double twoPi = 6.283185307179586;
    for (std::size_t i = 0; i < 96000; ++i) {
        const std::size_t inBeat = i % 24000;
        if (inBeat >= 12000) continue;
        const double env = std::sin(twoPi * 0.5 * static_cast<double>(inBeat) / 12000.0);
        for (std::size_t c = 0; c < 2; ++c) {
            const double hz = c == 0 ? 220.0 : 330.0;
            a.channels[c][i] = static_cast<float>(0.5 * env * std::sin(twoPi * hz * static_cast<double>(i) / 48000.0));
        }
    }
    writeWav(out, a);
}

int renderCommand(const std::vector<fs::path>& args) {
    std::map<std::string, fs::path> opt;
    for (std::size_t i = 1; i < args.size(); i += 2) {
        const std::string key = args[i].string();
        if (key != "--input" && key != "--regions" && key != "--output" && key != "--mode")
            throw std::runtime_error("opzione sconosciuta: " + key);
        if (i + 1 >= args.size()) throw std::runtime_error("manca il valore di " + key);
        opt[key] = args[i + 1];
    }
    for (const char* key : {"--input", "--regions", "--output"})
        if (!opt.count(key)) throw std::runtime_error(std::string("manca ") + key);
    const std::string mode = opt.count("--mode") ? opt["--mode"].string() : "bounce";
    if (mode != "bounce" && mode != "wet") throw std::runtime_error("--mode deve essere bounce o wet");

    std::error_code ec;
    for (const char* key : {"--input", "--regions"})
        if (fs::equivalent(opt[key], opt["--output"], ec))
            throw std::runtime_error(std::string("l'output non puo' sovrascrivere ") + key);

    const AudioBuffer dry = readWav(opt["--input"]);
    const auto regions = loadRegions(opt["--regions"], dry.sampleRate,
                                     static_cast<std::int64_t>(dry.numFrames()));
    writeWav(opt["--output"], render(dry, regions, mode == "wet" ? RenderMode::Wet : RenderMode::Bounce));
    std::printf("OK: %s, %zu frame, %zu canali, %u Hz, %zu regioni (effetti non ancora implementati)\n",
                mode.c_str(), dry.numFrames(), dry.numChannels(), dry.sampleRate, regions.size());
    return 0;
}

int nullCommand(const fs::path& first, const fs::path& second) {
    const AudioBuffer a = readWav(first);
    const AudioBuffer b = readWav(second);
    if (a.sampleRate != b.sampleRate || a.numChannels() != b.numChannels() || a.numFrames() != b.numFrames()) {
        std::printf("FAIL: formato o lunghezza diversi (%zu vs %zu frame)\n", a.numFrames(), b.numFrames());
        return 1;
    }
    double peak = 0.0;
    for (std::size_t c = 0; c < a.numChannels(); ++c)
        for (std::size_t i = 0; i < a.numFrames(); ++i)
            peak = std::max(peak, std::abs(static_cast<double>(a.channels[c][i]) - b.channels[c][i]));
    if (peak == 0.0) {
        std::printf("PASS: identici al campione (differenza zero)\n");
        return 0;
    }
    std::printf("FAIL: picco differenza %.1f dBFS\n", 20.0 * std::log10(peak));
    return 1;
}

int run(const std::vector<fs::path>& args) {
    try {
        const std::string command = args.empty() ? "" : args[0].string();
        if (command == "gen" && args.size() == 2) { generate(args[1]); return 0; }
        if (command == "render") return renderCommand(args);
        if (command == "null" && args.size() == 3) return nullCommand(args[1], args[2]);
        std::fputs(kUsage, stderr);
        return 2;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Errore: %s\n", e.what());
        return 2;
    }
}

} // namespace

// Su Windows argomenti wide, per percorsi con caratteri non ASCII.
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) { return run({argv + 1, argv + argc}); }
#else
int main(int argc, char** argv) { return run({argv + 1, argv + argc}); }
#endif
