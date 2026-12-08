#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "wav.hpp"

constexpr double PI = 3.14159265358979323846;

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    enum Type { LowShelf, HighShelf, Peak, HighPass, LowPass };
    static Biquad make(Type t, double sr, double f, double gainDb, double q = 0.707) {
        Biquad b; double A = std::pow(10, gainDb / 40), w = 2 * PI * f / sr, cs = std::cos(w), sn = std::sin(w);
        double al = sn / (2 * q), a0 = 1; double sa = 2 * std::sqrt(A) * al;
        switch (t) {
        case Peak: b.b0 = 1 + al * A; b.b1 = -2 * cs; b.b2 = 1 - al * A; a0 = 1 + al / A; b.a1 = -2 * cs; b.a2 = 1 - al / A; break;
        case LowShelf: b.b0 = A * ((A + 1) - (A - 1) * cs + sa); b.b1 = 2 * A * ((A - 1) - (A + 1) * cs); b.b2 = A * ((A + 1) - (A - 1) * cs - sa);
            a0 = (A + 1) + (A - 1) * cs + sa; b.a1 = -2 * ((A - 1) + (A + 1) * cs); b.a2 = (A + 1) + (A - 1) * cs - sa; break;
        case HighShelf: b.b0 = A * ((A + 1) + (A - 1) * cs + sa); b.b1 = -2 * A * ((A - 1) + (A + 1) * cs); b.b2 = A * ((A + 1) + (A - 1) * cs - sa);
            a0 = (A + 1) - (A - 1) * cs + sa; b.a1 = 2 * ((A - 1) - (A + 1) * cs); b.a2 = (A + 1) - (A - 1) * cs - sa; break;
        case HighPass: b.b0 = (1 + cs) / 2; b.b1 = -(1 + cs); b.b2 = (1 + cs) / 2; a0 = 1 + al; b.a1 = -2 * cs; b.a2 = 1 - al; break;
        case LowPass: b.b0 = (1 - cs) / 2; b.b1 = 1 - cs; b.b2 = (1 - cs) / 2; a0 = 1 + al; b.a1 = -2 * cs; b.a2 = 1 - al; break;
        }
        b.b0 /= a0; b.b1 /= a0; b.b2 /= a0; b.a1 /= a0; b.a2 /= a0; return b;
    }
    inline float process(float x) { double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return (float)y; }
};

inline void applyFilter(Audio& a, Biquad proto) {
    for (auto& c : a.ch) { Biquad b = proto; for (auto& s : c) s = b.process(s); }
}

inline double dbToLin(double db) { return std::pow(10.0, db / 20.0); }
inline double linToDb(double l) { return 20.0 * std::log10(std::max(l, 1e-12)); }

// Loudness integrada (ITU-R BS.1770, K-weighting + gating)
inline double measureLUFS(const Audio& in) {
    Audio a = in; double sr = a.sampleRate;
    applyFilter(a, Biquad::make(Biquad::HighShelf, sr, 1681.97, 4.0, 0.7071));
    applyFilter(a, Biquad::make(Biquad::HighPass, sr, 38.13, 0, 0.5003));
    size_t blk = (size_t)(0.4 * sr), hop = (size_t)(0.1 * sr), n = a.frames();
    std::vector<double> e;
    for (size_t s = 0; s + blk <= n; s += hop) {
        double sum = 0;
        for (auto& c : a.ch) for (size_t i = s; i < s + blk; ++i) sum += (double)c[i] * c[i];
        e.push_back(sum / blk);
    }
    if (e.empty()) return -70;
    auto L = [](double x) { return -0.691 + 10 * std::log10(std::max(x, 1e-12)); };
    double sum = 0; int cnt = 0;
    for (double x : e) if (L(x) > -70) { sum += x; ++cnt; }
    if (!cnt) return -70;
    double rel = L(sum / cnt) - 10; sum = 0; cnt = 0;
    for (double x : e) if (L(x) > rel) { sum += x; ++cnt; }
    return cnt ? L(sum / cnt) : -70;
}

// Compressor/expansor feed-forward com link estereo
inline void compress(Audio& a, double threshDb, double ratio, double attMs, double relMs, double kneeDb = 6, double makeupDb = 0) {
    double sr = a.sampleRate, at = std::exp(-1.0 / (attMs * 0.001 * sr)), rt = std::exp(-1.0 / (relMs * 0.001 * sr)), env = 0;
    for (size_t i = 0; i < a.frames(); ++i) {
        double pk = 0; for (auto& c : a.ch) pk = std::max(pk, (double)std::fabs(c[i]));
        double x = linToDb(pk), over = x - threshDb, gr;
        if (2 * over < -kneeDb) gr = 0;
        else if (2 * std::fabs(over) <= kneeDb) gr = (1 / ratio - 1) * (over + kneeDb / 2) * (over + kneeDb / 2) / (2 * kneeDb);
        else gr = (1 / ratio - 1) * over;
        env = gr < env ? at * env + (1 - at) * gr : rt * env + (1 - rt) * gr;
        double g = dbToLin(env + makeupDb);
        for (auto& c : a.ch) c[i] = (float)(c[i] * g);
    }
}

// Expansao dinamica leve acima do limiar (realca transientes)
inline void upwardExpand(Audio& a, double amount) {
    double sr = a.sampleRate, fa = std::exp(-1 / (0.002 * sr)), sa = std::exp(-1 / (0.05 * sr)), ef = 0, es = 0;
    for (size_t i = 0; i < a.frames(); ++i) {
        double pk = 0; for (auto& c : a.ch) pk = std::max(pk, (double)std::fabs(c[i]));
        ef = fa * ef + (1 - fa) * pk; es = sa * es + (1 - sa) * pk;
        double diff = linToDb(ef) - linToDb(es);
        double g = dbToLin(std::clamp(diff * amount, 0.0, 6.0));
        for (auto& c : a.ch) c[i] = (float)(c[i] * g);
    }
}

// Saturacao: drive, mistura e assimetria (harmonicos pares estilo fita)
inline void saturate(Audio& a, double drive, double mix, double asym = 0) {
    double norm = std::tanh(drive);
    for (auto& c : a.ch) for (auto& s : c) {
        double x = s, y = (std::tanh(drive * (x + asym)) - std::tanh(drive * asym)) / norm;
        s = (float)(x * (1 - mix) + y * mix);
    }
}

// Largura estereo via M/S (somente graves abaixo de ~150Hz permanecem mono)
inline void stereoWidth(Audio& a, double width) {
    if (a.channels < 2) return;
    Biquad lp = Biquad::make(Biquad::LowPass, a.sampleRate, 150, 0);
    for (size_t i = 0; i < a.frames(); ++i) {
        double m = 0.5 * (a.ch[0][i] + a.ch[1][i]), s = 0.5 * (a.ch[0][i] - a.ch[1][i]);
        double sl = lp.process((float)s); s = sl + (s - sl) * width;
        a.ch[0][i] = (float)(m + s); a.ch[1][i] = (float)(m - s);
    }
}

// Reverb Freeverb simplificado (8 combs + 4 allpass por canal)
inline void reverb(Audio& a, double mix, double room = 0.82, double damp = 0.4) {
    static const int combT[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617}, apT[4] = {556, 441, 341, 225};
    double sc = a.sampleRate / 44100.0;
    for (int c = 0; c < a.channels; ++c) {
        int spread = c * 23;
        std::vector<std::vector<float>> cb(8), ap(4); std::vector<size_t> ci(8, 0), ai(4, 0); std::vector<float> fs(8, 0);
        for (int k = 0; k < 8; ++k) cb[k].assign((size_t)((combT[k] + spread) * sc), 0.f);
        for (int k = 0; k < 4; ++k) ap[k].assign((size_t)((apT[k] + spread) * sc), 0.f);
        Biquad hp = Biquad::make(Biquad::HighPass, a.sampleRate, 250, 0);
        for (auto& s : a.ch[c]) {
            float in = hp.process(s) * 0.015f, out = 0;
            for (int k = 0; k < 8; ++k) {
                float y = cb[k][ci[k]]; fs[k] = (float)(y * (1 - damp) + fs[k] * damp);
                cb[k][ci[k]] = in + (float)(fs[k] * room); if (++ci[k] >= cb[k].size()) ci[k] = 0; out += y;
            }
            for (int k = 0; k < 4; ++k) {
                float b = ap[k][ai[k]]; ap[k][ai[k]] = out + b * 0.5f; out = b - out; if (++ai[k] >= ap[k].size()) ai[k] = 0;
            }
            s = (float)(s + out * mix);
        }
    }
}

// Limitador brickwall com lookahead
inline void limit(Audio& a, double ceilingDb, double relMs = 80) {
    double ceil = dbToLin(ceilingDb), sr = a.sampleRate; size_t la = (size_t)(0.005 * sr), n = a.frames();
    std::vector<float> need(n, 1.f);
    for (size_t i = 0; i < n; ++i) { double pk = 0; for (auto& c : a.ch) pk = std::max(pk, (double)std::fabs(c[i])); if (pk > ceil) need[i] = (float)(ceil / pk); }
    // minimo deslizante (gain deve baixar antes do pico)
    std::vector<float> g(n, 1.f); std::vector<size_t> dq; size_t h = 0;
    for (size_t i = 0; i < n + la; ++i) {
        if (i < n) { while (dq.size() > h && need[dq.back()] >= need[i]) dq.pop_back(); dq.push_back(i); }
        if (i >= la) { size_t o = i - la; while (dq[h] + la < o) ++h; g[o] = need[dq[h]]; }
    }
    double rel = std::exp(-1 / (relMs * 0.001 * sr)), att = std::exp(-1 / (la / 2.0 + 1)), cur = 1;
    std::vector<float> sm(n);
    for (size_t i = 0; i < n; ++i) { cur = g[i] < cur ? att * cur + (1 - att) * g[i] : rel * cur + (1 - rel) * g[i]; sm[i] = (float)std::min<double>(cur, g[i] < cur ? cur : cur); }
    for (size_t i = 0; i < n; ++i) for (auto& c : a.ch) { float v = c[i] * sm[i]; c[i] = std::clamp(v, (float)-ceil, (float)ceil); }
}
