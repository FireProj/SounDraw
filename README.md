# SounDraw

Plugin VST3 per FL Studio: effetti vocali su regioni disegnate. Windows prima, Mac (VST3 e AU) dopo.

## Installazione (Windows 64 bit)

1. Apri [Actions](https://github.com/FireProj/SounDraw/actions), ultima build verde di `main` (serve l'accesso a GitHub).
2. In fondo, in **Artifacts**, scarica `SounDraw-Windows-VST3` ed estrai lo zip.
3. Copia l'intera cartella `SounDraw.vst3` in `C:\Program Files\Common Files\VST3\`.
4. In FL Studio: **Options > Manage plugins > Find installed plugins**.
5. In uno slot effetto del mixer scegli **SounDraw**.

## Uso

Per ora il plugin non fa nulla: l'audio passa invariato.

## Fasi

- [ ] 1. Plugin vuoto e build Windows (da provare in FL Studio)
- [ ] 2. Caricamento voce, waveform, play sincronizzato, regioni, salvataggio
- [ ] 3. Motore regioni, Throw, code, CLI offline
- [ ] 4. Reverse con pre-roll, Stutter
- [ ] 5. Export wet e bounce, trascinamento in playlist (fine V1)
- [ ] 6. Curve, duplica, CLEAR, bypass, snap, loop, traccia beat
- [ ] 7. Tape, Phone
- [ ] 8. Demon, Doubler
- [ ] 9. Harmony (opzionale)
- [ ] 10. Grafica
- [ ] 11. Mac: VST3 e AU, Apple Silicon e Intel

## Compilazione (solo per sviluppo)

    cmake -B build
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

## Licenza

[AGPLv3](LICENSE). Usa [JUCE](https://github.com/juce-framework/JUCE) 9 nella versione AGPLv3.
