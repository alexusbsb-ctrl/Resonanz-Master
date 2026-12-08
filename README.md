# Resonanz Master (VST3, Windows x64)

Masterizador automático com modelagem física (circuito de diodos resolvido por Newton-Raphson,
histerese magnética de fita estilo Jiles-Atherton e ressonadores modais massa-mola).

Estilos: Universal, Fire, Clarity, Tape, Natural, Spatial, Cinematic, Punch.

Cadeia: análise automática (balanço espectral + loudness) → EQ corretiva/estilo → corpo modal →
saturação física 4x oversampling → compressão/expansão → M/S + reverb → ganho automático →
limiter lookahead + soft clipper de segurança → proteção NaN/Inf/denormal.

## Compilar no GitHub
1. Crie um repositório e envie esta pasta.
2. A Action `Build Windows VST3` roda sozinha (ou em Actions → Run workflow).
3. Baixe o artefato `ResonanzMaster-VST3-Windows-x64` e copie `Resonanz Master.vst3` para
   `C:\Program Files\Common Files\VST3`.

## Compilar localmente (Windows)
```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
