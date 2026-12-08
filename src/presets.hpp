#pragma once
#include <string>
#include <vector>

struct Preset {
    std::string name, desc;
    double lowShelf, lowMidPeak, presence, air;   // EQ (dB): 100Hz, 400Hz, 3kHz, 12kHz
    double compThresh, compRatio, compAtt, compRel;
    double expand;
    double satDrive, satMix, satAsym;
    double width, reverbMix;
    double targetLUFS;
};

inline const std::vector<Preset>& presets() {
    static const std::vector<Preset> p = {
        // Universal mantido exatamente como no projeto original.
        {"Universal", "Dinamica natural e equilibrio tonal",                    1.0, -0.5, 0.5, 1.0, -18, 2.0, 20, 150, 0.0, 1.2, 0.10, 0.0, 1.10, 0.00, -11.0},
        {"Fire",      "Graves firmes, medios encorpados e calor harmonico",       2.6, -0.7, 1.4, 0.5, -20, 2.7, 14, 145, 0.0, 2.0, 0.18, 0.06, 1.08, 0.00,  -9.5},
        {"Tape",      "Glue estilo console SSL, fita e textura analogica",        1.4,  0.3, -0.3, -1.0, -20, 2.2, 30, 220, 0.0, 1.9, 0.24, 0.10, 1.00, 0.00, -11.0},
        {"Cinematic", "Saturacao intensa e distorcao harmonica",                2.5,  0.0, 1.0, 1.5, -22, 3.5, 15, 200, 0.0, 4.0, 0.60, 0.10, 1.25, 0.08, -10.0},
    };
    return p;
}
