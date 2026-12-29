#include "soundraw/Wav.h"
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>

namespace soundraw {
namespace {

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error("WAV: " + what); }

std::uint32_t readLE(const unsigned char* p, int bytes) {
    std::uint32_t v = 0;
    for (int i = 0; i < bytes; ++i) v |= static_cast<std::uint32_t>(p[i]) << (8 * i);
    return v;
}

void putLE(std::vector<unsigned char>& out, std::uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) out.push_back(static_cast<unsigned char>(v >> (8 * i)));
}

void putTag(std::vector<unsigned char>& out, const char* tag) {
    out.insert(out.end(), tag, tag + 4);
}

float decode(const unsigned char* p, bool isFloat, int bits) {
    if (isFloat && bits == 32) {
        const std::uint32_t raw = readLE(p, 4);
        float f;
        std::memcpy(&f, &raw, sizeof f);
        return f;
    }
    if (isFloat) {
        const std::uint64_t raw = readLE(p, 4) | (static_cast<std::uint64_t>(readLE(p + 4, 4)) << 32);
        double d;
        std::memcpy(&d, &raw, sizeof d);
        return static_cast<float>(d);
    }
    // PCM con segno, little endian: estensione del segno e scala a [-1, 1).
    std::int64_t v = readLE(p, bits / 8);
    const std::int64_t half = std::int64_t{1} << (bits - 1);
    if (v >= half) v -= half * 2;
    return static_cast<float>(static_cast<double>(v) / static_cast<double>(half));
}

} // namespace

AudioBuffer readWav(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) fail("impossibile aprire il file di input");
    const auto size = static_cast<std::uint64_t>(in.tellg());
    if (size < 12 || size > std::numeric_limits<std::uint32_t>::max()) fail("dimensione non valida");
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    in.seekg(0);
    in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size));
    if (!in) fail("lettura incompleta");
    if (std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
        fail("non e' un file RIFF/WAVE");

    std::uint32_t format = 0, channels = 0, rate = 0, blockAlign = 0, bits = 0;
    const unsigned char* data = nullptr;
    std::size_t dataSize = 0;

    for (std::size_t pos = 12; pos + 8 <= bytes.size();) {
        const unsigned char* header = bytes.data() + pos;
        const std::size_t chunkSize = readLE(header + 4, 4);
        pos += 8;
        if (chunkSize > bytes.size() - pos) fail("file troncato");
        const unsigned char* body = bytes.data() + pos;
        if (std::memcmp(header, "fmt ", 4) == 0) {
            if (chunkSize < 16) fail("chunk fmt troppo corto");
            format = readLE(body, 2);
            channels = readLE(body + 2, 2);
            rate = readLE(body + 4, 4);
            blockAlign = readLE(body + 12, 2);
            bits = readLE(body + 14, 2);
            if (format == 0xFFFE) { // WAVE_FORMAT_EXTENSIBLE
                if (chunkSize < 40) fail("chunk fmt esteso troppo corto");
                format = readLE(body + 24, 2);
            }
        } else if (std::memcmp(header, "data", 4) == 0) {
            data = body;
            dataSize = chunkSize;
        }
        pos += chunkSize + (chunkSize & 1); // i chunk sono allineati a 2 byte
    }

    const bool isFloat = format == 3;
    const bool pcmOk = format == 1 && (bits == 16 || bits == 24 || bits == 32);
    const bool floatOk = isFloat && (bits == 32 || bits == 64);
    if (!pcmOk && !floatOk) fail("formato non supportato (usa PCM 16/24/32 o float 32/64)");
    if (channels < 1 || channels > 2) fail("solo mono o stereo");
    if (rate < 8000 || rate > 384000) fail("sample rate fuori range");
    if (blockAlign != channels * bits / 8) fail("blockAlign incoerente");
    if (data == nullptr || dataSize % blockAlign != 0) fail("chunk data mancante o incompleto");

    const std::size_t frames = dataSize / blockAlign;
    AudioBuffer audio;
    audio.sampleRate = rate;
    audio.channels.assign(channels, std::vector<float>(frames));
    for (std::size_t f = 0; f < frames; ++f)
        for (std::size_t c = 0; c < channels; ++c) {
            const float s = decode(data + f * blockAlign + c * (bits / 8), isFloat, static_cast<int>(bits));
            if (!std::isfinite(s)) fail("il file contiene NaN o infinito");
            audio.channels[c][f] = s;
        }
    return audio;
}

void writeWav(const std::filesystem::path& path, const AudioBuffer& audio) {
    const auto channels = static_cast<std::uint32_t>(audio.numChannels());
    const std::size_t frames = audio.numFrames();
    if (channels < 1 || channels > 2) fail("solo mono o stereo");
    const std::uint64_t dataSize64 = static_cast<std::uint64_t>(frames) * channels * 4;
    if (dataSize64 > std::numeric_limits<std::uint32_t>::max() - 100) fail("audio troppo lungo per WAV");
    const auto dataSize = static_cast<std::uint32_t>(dataSize64);

    std::vector<unsigned char> out;
    out.reserve(dataSize + 58);
    putTag(out, "RIFF");
    putLE(out, 50 + dataSize, 4);
    putTag(out, "WAVE");
    putTag(out, "fmt ");
    putLE(out, 18, 4);
    putLE(out, 3, 2); // IEEE float
    putLE(out, channels, 2);
    putLE(out, audio.sampleRate, 4);
    putLE(out, audio.sampleRate * channels * 4, 4);
    putLE(out, channels * 4, 2);
    putLE(out, 32, 2);
    putLE(out, 0, 2);
    putTag(out, "fact");
    putLE(out, 4, 4);
    putLE(out, static_cast<std::uint32_t>(frames), 4);
    putTag(out, "data");
    putLE(out, dataSize, 4);
    for (std::size_t f = 0; f < frames; ++f)
        for (std::uint32_t c = 0; c < channels; ++c) {
            std::uint32_t raw;
            std::memcpy(&raw, &audio.channels[c][f], sizeof raw);
            putLE(out, raw, 4);
        }

    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) fail("impossibile creare il file di output");
    file.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    file.close();
    if (!file) fail("scrittura fallita");
}

} // namespace soundraw
