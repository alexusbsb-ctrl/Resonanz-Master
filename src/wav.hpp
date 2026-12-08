#pragma once
#include <cstdint>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

struct Audio {
    int sampleRate = 44100;
    int channels = 2;
    std::vector<std::vector<float>> ch; // ch[c][n]
    size_t frames() const { return ch.empty() ? 0 : ch[0].size(); }
};

namespace wav {
inline uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
inline uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }

inline Audio load(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("Nao foi possivel abrir: " + path);
    std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {});
    if (d.size() < 12 || memcmp(d.data(), "RIFF", 4) || memcmp(d.data() + 8, "WAVE", 4))
        throw std::runtime_error("Arquivo nao e WAV valido");
    size_t pos = 12; int fmt = 0, chn = 0, sr = 0, bits = 0; const uint8_t* data = nullptr; size_t dataLen = 0;
    while (pos + 8 <= d.size()) {
        uint32_t len = rd32(&d[pos + 4]);
        const uint8_t* c = &d[pos + 8];
        if (!memcmp(&d[pos], "fmt ", 4)) {
            fmt = rd16(c); chn = rd16(c + 2); sr = (int)rd32(c + 4); bits = rd16(c + 14);
            if (fmt == 0xFFFE && len >= 26) fmt = rd16(c + 24); // WAVE_FORMAT_EXTENSIBLE
        } else if (!memcmp(&d[pos], "data", 4)) {
            data = c; dataLen = std::min<size_t>(len, d.size() - pos - 8);
        }
        pos += 8 + len + (len & 1);
    }
    if (!data || !chn) throw std::runtime_error("WAV sem chunk fmt/data");
    if (!((fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) || (fmt == 3 && bits == 32)))
        throw std::runtime_error("Formato WAV nao suportado (use PCM 16/24/32 ou float 32)");
    Audio a; a.sampleRate = sr; a.channels = chn; int bps = bits / 8;
    size_t n = dataLen / (bps * chn);
    a.ch.assign(chn, std::vector<float>(n));
    for (size_t i = 0; i < n; ++i)
        for (int c = 0; c < chn; ++c) {
            const uint8_t* p = data + (i * chn + c) * bps; float v;
            if (fmt == 3) { uint32_t u = rd32(p); memcpy(&v, &u, 4); }
            else if (bits == 16) v = (int16_t)rd16(p) / 32768.f;
            else if (bits == 24) { int32_t s = (p[0] << 8) | (p[1] << 16) | (p[2] << 24); v = (s >> 8) / 8388608.f; }
            else v = (int32_t)rd32(p) / 2147483648.f;
            a.ch[c][i] = v;
        }
    return a;
}

inline void save(const std::string& path, const Audio& a) { // 24-bit PCM com dither TPDF
    std::ofstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("Nao foi possivel gravar: " + path);
    uint32_t n = (uint32_t)a.frames(), chn = a.channels, bps = 3, dataLen = n * chn * bps;
    auto w32 = [&](uint32_t v) { f.put(v & 255); f.put((v >> 8) & 255); f.put((v >> 16) & 255); f.put((v >> 24) & 255); };
    auto w16 = [&](uint16_t v) { f.put(v & 255); f.put(v >> 8); };
    f.write("RIFF", 4); w32(36 + dataLen); f.write("WAVEfmt ", 8); w32(16); w16(1); w16((uint16_t)chn);
    w32(a.sampleRate); w32(a.sampleRate * chn * bps); w16((uint16_t)(chn * bps)); w16(24);
    f.write("data", 4); w32(dataLen);
    uint32_t seed = 12345; auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.f; };
    std::vector<char> buf(dataLen); size_t k = 0;
    for (uint32_t i = 0; i < n; ++i)
        for (uint32_t c = 0; c < chn; ++c) {
            float v = a.ch[c][i] * 8388607.f + (rnd() - rnd());
            if (v > 8388607.f) v = 8388607.f; if (v < -8388608.f) v = -8388608.f;
            int32_t s = (int32_t)(v < 0 ? v - 0.5f : v + 0.5f);
            buf[k++] = s & 255; buf[k++] = (s >> 8) & 255; buf[k++] = (s >> 16) & 255;
        }
    f.write(buf.data(), buf.size());
}
}
