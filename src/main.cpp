// Resonanz Master - Masterizador de Audio Automatico (standalone, C++17)
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include "dsp.hpp"
#include "presets.hpp"

namespace fs = std::filesystem;

static void master(Audio& a, const Preset& p) {
    double sr = a.sampleRate;
    std::cout << "  Loudness original: " << measureLUFS(a) << " LUFS\n";
    applyFilter(a, Biquad::make(Biquad::HighPass, sr, 25, 0));            // limpeza sub-grave
    // ganho de entrada para nivel de trabalho consistente (-18 LUFS)
    double pre = dbToLin(-18 - measureLUFS(a));
    for (auto& c : a.ch) for (auto& s : c) s = (float)(s * pre);
    applyFilter(a, Biquad::make(Biquad::LowShelf, sr, 100, p.lowShelf));
    applyFilter(a, Biquad::make(Biquad::Peak, sr, 400, p.lowMidPeak, 0.9));
    applyFilter(a, Biquad::make(Biquad::Peak, sr, 3000, p.presence, 0.8));
    applyFilter(a, Biquad::make(Biquad::HighShelf, sr, 12000, p.air));
    if (p.expand > 0) upwardExpand(a, p.expand);
    compress(a, p.compThresh, p.compRatio, p.compAtt, p.compRel);
    if (p.satMix > 0) saturate(a, p.satDrive, p.satMix, p.satAsym);
    if (p.reverbMix > 0) reverb(a, p.reverbMix);
    stereoWidth(a, p.width);
    // normalizacao iterativa ate o alvo com limitador a -1 dBTP
    for (int it = 0; it < 3; ++it) {
        double g = dbToLin(p.targetLUFS - measureLUFS(a));
        for (auto& c : a.ch) for (auto& s : c) s = (float)(s * g);
        limit(a, -1.0);
    }
    std::cout << "  Loudness final:    " << measureLUFS(a) << " LUFS (teto -1 dBFS)\n";
}

static std::string lower(std::string s) { for (auto& ch : s) ch = (char)std::tolower((unsigned char)ch); return s; }

static void usage() {
    std::cout << "Uso: ResonanzMaster.exe <entrada.wav> [saida.wav] [--preset NOME]\n\nPresets:\n";
    int i = 1; for (auto& p : presets()) std::cout << "  " << i++ << ". " << p.name << " - " << p.desc << "\n";
}

int main(int argc, char** argv) {
    std::cout << "=== Resonanz Master - Masterizacao Automatica ===\n\n";
    std::string in, out, presetName;
    for (int i = 1; i < argc; ++i) {
        std::string s = argv[i];
        if ((s == "--preset" || s == "-p") && i + 1 < argc) presetName = argv[++i];
        else if (s == "-h" || s == "--help") { usage(); return 0; }
        else if (in.empty()) in = s; else out = s;
    }
    bool interactive = false;
    if (in.empty()) {
        interactive = true;
        std::cout << "Arraste o arquivo WAV aqui e pressione Enter: ";
        std::getline(std::cin, in);
        in.erase(std::remove(in.begin(), in.end(), '"'), in.end());
    }
    const Preset* chosen = nullptr;
    if (!presetName.empty()) {
        for (auto& p : presets()) if (lower(p.name) == lower(presetName)) chosen = &p;
        if (!chosen) { std::cerr << "Preset desconhecido: " << presetName << "\n"; usage(); return 1; }
    } else {
        usage();
        std::cout << "\nEscolha o preset (1-8) [1]: ";
        std::string l; std::getline(std::cin, l);
        int idx = 1; try { if (!l.empty()) idx = std::stoi(l); } catch (...) {}
        chosen = &presets()[std::clamp(idx, 1, 8) - 1];
        interactive = true;
    }
    if (out.empty()) {
        fs::path p(in);
        out = (p.parent_path() / (p.stem().string() + " - Resonanz Master (" + chosen->name + ").wav")).string();
    }
    int rc = 0;
    try {
        std::cout << "\nCarregando: " << in << "\n";
        Audio a = wav::load(in);
        std::cout << "  " << a.sampleRate << " Hz, " << a.channels << " canal(is), " << a.frames() / (double)a.sampleRate << " s\n";
        std::cout << "Masterizando com preset '" << chosen->name << "'...\n";
        master(a, *chosen);
        wav::save(out, a);
        std::cout << "\nPronto! Arquivo salvo: " << out << "\n";
    } catch (std::exception& e) { std::cerr << "Erro: " << e.what() << "\n"; rc = 1; }
    if (interactive) { std::cout << "\nPressione Enter para sair..."; std::string t; std::getline(std::cin, t); }
    return rc;
}
