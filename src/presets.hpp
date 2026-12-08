#pragma once
#include <string>
#include <vector>

struct Preset {
    std::string name, desc;
    double lowShelf, lowMidPeak, presence, air;   // EQ (dB): 100Hz, 400Hz, 3kHz, 12kHz
    double compThresh, compRatio, compAtt, compRel;
    double expand;        // expansao dinamica
    double satDrive, satMix, satAsym;
    double width, reverbMix;
    double targetLUFS;
};

inline const std::vector<Preset>& presets() {
    static const std::vector<Preset> p = {
        //  nome         descricao                                               low  lmid pres air   thr  rat  att rel  exp   drv  mix  asym  wid  rev    lufs
        {"Universal", "Dinamica natural e equilibrio tonal",                   1.0, -0.5, 0.5, 1.0, -18, 2.0, 20, 150, 0.0, 1.2, 0.10, 0.0, 1.10, 0.00, -11.0},
        {"Fire",      "Graves incisivos e clareza nos medios",                 3.0, -1.5, 2.0, 1.0, -20, 3.0, 10, 120, 0.0, 1.8, 0.20, 0.0, 1.10, 0.00,  -9.5},
        {"Clarity",   "Agudos impecaveis com expansao dinamica leve",          0.0, -1.0, 1.5, 3.5, -16, 1.6, 25, 180, 0.15, 1.0, 0.05, 0.0, 1.15, 0.00, -12.0},
        {"Tape",      "Saturacao acolhedora com dinamica analogica",           1.5,  0.5, -0.5, -1.5, -20, 2.5, 30, 250, 0.0, 2.5, 0.45, 0.15, 1.00, 0.00, -11.0},
        {"Natural",   "Dinamica equilibrada e compressao sutil",               0.5,  0.0, 0.3, 0.5, -14, 1.4, 30, 200, 0.0, 1.0, 0.00, 0.0, 1.00, 0.00, -13.0},
        {"Spatial",   "Reverberacao atmosferica e largura estereo aprimorada", 0.5, -1.0, 0.5, 2.0, -18, 2.0, 20, 200, 0.0, 1.2, 0.10, 0.0, 1.45, 0.18, -12.0},
        {"Cinematic", "Saturacao intensa e distorcao harmonica",               2.5,  0.0, 1.0, 1.5, -22, 3.5, 15, 200, 0.0, 4.0, 0.60, 0.10, 1.25, 0.08, -10.0},
        {"Punch",     "Graves dinamicos combinados com agudos reforcados",     3.5, -2.0, 1.0, 3.0, -16, 2.5, 35, 100, 0.10, 1.5, 0.15, 0.0, 1.10, 0.00,  -9.5},
    };
    return p;
}
