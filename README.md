# Resonanz Master

Masterizador de áudio standalone para Windows (C++17), agora com interface gráfica nativa, moderna e sem dependências externas. Recebe arquivos WAV e exporta a masterização em WAV PCM 24-bit.

## Interface gráfica
- Seleção do WAV de entrada e do destino do arquivo final.
- Escolha entre os oito presets originais.
- Processamento em segundo plano para manter a interface responsiva.
- Indicadores de estado e confirmação ao concluir.

## Presets
1. **Universal** – Dinâmica natural e equilíbrio tonal
2. **Fire** – Graves incisivos e clareza nos médios
3. **Clarity** – Agudos impecáveis com expansão dinâmica leve
4. **Tape** – Saturação acolhedora com dinâmica analógica
5. **Natural** – Dinâmica equilibrada e compressão sutil
6. **Spatial** – Reverberação atmosférica e largura estéreo aprimorada
7. **Cinematic** – Saturação intensa e distorção harmônica
8. **Punch** – Graves dinâmicos combinados com agudos reforçados

## Cadeia de masterização
A cadeia DSP e os valores dos presets foram preservados: filtro passa-altas 25 Hz → ganho de entrada → EQ 4 bandas → expansor (Clarity/Punch) → compressor com joelho suave → saturação → reverb (Spatial/Cinematic) → largura estéreo M/S (graves mono) → normalização por loudness (ITU-R BS.1770) → limitador lookahead a -1 dBFS → dither TPDF 24-bit.

**A interface gráfica não altera os parâmetros nem a ordem do processamento de áudio.**

## Compilar no GitHub
Envie este repositório ao GitHub. O workflow `.github/workflows/build-windows.yml` compila no Windows (MSVC x64) a cada push. Baixe `ResonanzMaster.exe` em **Actions → Build Windows → Artifacts**. Criando uma tag `v1.0.0`, o executável é anexado automaticamente a uma Release.

## Compilar localmente (Windows)
```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```
O executável estará em `build/Release/ResonanzMaster.exe`.
