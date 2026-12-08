# Resonanz Master (VST3, Windows x64)

Masterizador automático com modelagem física.

## Compilar no GitHub

1. Envie o conteúdo desta pasta para um repositório GitHub.
2. A Action **Build Windows VST3** executa automaticamente em `windows-2022`.
3. Em **Actions**, abra a execução concluída e baixe o artefato
   `ResonanzMaster-VST3-Windows-x64`.

O workflow configura o ambiente MSVC x64 explicitamente e usa o gerador
`Ninja Multi-Config`. Isso evita depender da detecção do gerador
`Visual Studio 17 2022` pelo CMake.

## Compilar localmente (Windows)

Com Visual Studio 2022 Build Tools e Ninja instalados, abra um terminal
de desenvolvedor x64 e execute:

```powershell
cmake -S . -B build -G "Ninja Multi-Config"
cmake --build build --config Release --parallel
```
