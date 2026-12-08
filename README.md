# Resonanz Master

Masterizador de áudio automático standalone para Windows (C++17, sem dependências).
Recebe um WAV, masteriza e devolve um WAV 24-bit masterizado.

## Presets
1. **Universal** – Dinâmica natural e equilíbrio tonal
2. **Fire** – Graves incisivos e clareza nos médios
3. **Clarity** – Agudos impecáveis com expansão dinâmica leve
4. **Tape** – Saturação acolhedora com dinâmica analógica
5. **Natural** – Dinâmica equilibrada e compressão sutil
6. **Spatial** – Reverberação atmosférica e largura estéreo aprimorada
7. **Cinematic** – Saturação intensa e distorção harmônica
8. **Punch** – Graves dinâmicos combinados com agudos reforçados

## Uso
- **Arrastar e soltar:** arraste um `.wav` sobre `ResonanzMaster.exe` e escolha o preset (1–8).
- **Linha de comando:**
  ```
  ResonanzMaster.exe musica.wav --preset Fire
  ResonanzMaster.exe musica.wav saida.wav -p Spatial
  ```
Saída padrão: `musica - Resonanz Master (Fire).wav` na mesma pasta.

Entrada: WAV PCM 16/24/32-bit ou float 32-bit, mono ou estéreo, qualquer taxa.

## Cadeia de processamento
Filtro passa-altas 25 Hz → ganho de entrada → EQ 4 bandas → expansor (Clarity/Punch) →
compressor com joelho suave → saturação → reverb (Spatial/Cinematic) → largura estéreo M/S
(graves mono) → normalização por loudness (ITU-R BS.1770) → limitador lookahead a -1 dBFS → dither TPDF 24-bit.

## Compilar no GitHub
Envie este repositório ao GitHub. O workflow `.github/workflows/build-windows.yml` compila
no Windows (MSVC x64) a cada push; baixe o `.exe` em **Actions → Build Windows → Artifacts**.
Criando uma tag `v1.0.0`, o `.exe` é anexado automaticamente a uma Release.

## Compilar localmente (Windows)
```
cmake -S . -B build -A x64
cmake --build build --config Release
```
