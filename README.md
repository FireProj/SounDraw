# SounDraw
Plugin per FL Studio: effetti vocali a regioni disegnate. Windows prima, Mac dopo.

## Stato
Task 1: core C++, CLI offline, test. Nessun effetto ancora.

## Build (Windows)
Servono Visual Studio con "Sviluppo di applicazioni desktop con C++" e CMake >= 3.21.
La prima configurazione scarica nlohmann/json 3.12.0 da GitHub.

    cmake -S . -B build
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

L'eseguibile e' in `build\Release\soundraw-cli.exe`.

## CLI

    soundraw-cli gen prova.wav
    soundraw-cli render --input prova.wav --regions examples/regioni.json --output bounce.wav
    soundraw-cli null prova.wav bounce.wav

Input: WAV mono/stereo, PCM 16/24/32 o float 32/64. Output: sempre float 32 bit
(esatto per 16/24 bit e float 32; PCM 32 e float 64 perdono precisione).
Posizioni regione in campioni: `startSample` incluso, `endSample` escluso.
