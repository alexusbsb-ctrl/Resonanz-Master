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
        {"Fire",      "Graves incisivos e clareza nos medios",                  3.0, -1.5, 2.0, 1.0, -20, 3.0, 10, 120, 0.0, 1.8, 0.20, 0.0, 1.10, 0.00,  -9.5},
        {"Tape",      "Saturacao acolhedora com dinamica analogica",             1.5,  0.5, -0.5, -1.5, -20, 2.5, 30, 250, 0.0, 2.5, 0.45, 0.15, 1.00, 0.00, -11.0},
        {"Cinematic", "Saturacao intensa e distorcao harmonica",                2.5,  0.0, 1.0, 1.5, -22, 3.5, 15, 200, 0.0, 4.0, 0.60, 0.10, 1.25, 0.08, -10.0},
    };
    return p;
}
