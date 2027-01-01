# SounDraw

Plugin VST3 per FL Studio: effetti vocali su regioni disegnate. Windows prima, Mac (VST3 e AU) dopo.

## Installazione (Windows 64 bit)

1. Apri [Actions](https://github.com/FireProj/SounDraw/actions), ultima build verde di `main` (serve l'accesso a GitHub).
2. In fondo, in **Artifacts**, scarica `SounDraw-Windows-VST3` ed estrai lo zip.
3. Copia l'intera cartella `SounDraw.vst3` in `C:\Program Files\Common Files\VST3\`.
4. In FL Studio: **Options > Manage plugins > Find installed plugins**.
5. In uno slot effetto del mixer scegli **SounDraw**.

## Uso

1. Metti SounDraw su un inserto vuoto del mixer (o sul canale della voce, con la clip in playlist mutata).
2. **Carica voce** (WAV, AIFF o FLAC, mono o stereo, massimo 20 minuti) o trascina il file sulla finestra.
3. **Inizio a battuta**: la battuta della playlist in cui parte la voce.
4. Premi play in FL: la voce segue il transport. A FL fermo usa **Play** nel plugin; clic sulla striscia in alto per scegliere il punto.
5. Scegli l'effetto e trascina sulla waveform per disegnare una regione.
   - Trascina la regione per spostarla, i bordi per ridimensionarla.
   - Tasto destro, **Cancella** o Canc per eliminarla.
   - Shift + trascina per disegnare sopra un'altra regione.

### Esportare

Trascina **Trascina Bounce** (voce + effetti) o **Trascina Effetti** (solo effetti) nella playlist.
La finestra indica a quale battuta mettere la clip; poi **disattiva SounDraw**, altrimenti senti doppio.
Un clic, invece del trascinamento, salva il file e lo mostra. I file restano in `Documenti\SounDraw`
(WAV 32 bit float): non cancellarli finché il progetto li usa.

Con **Trascina Effetti** lascia suonare anche la voce originale. Con gli Stutter, che sostituiscono la voce,
taglia l'originale in quei punti oppure usa il Bounce.

La voce si somma all'audio in ingresso. Il progetto salva regioni e percorso del file, non l'audio:
se sposti il file, ricaricalo e le regioni restano.

Clic su una regione per regolarla:

| Effetto | Cosa fa | Controlli |
|---|---|---|
| **Throw** | Eco a tempo che continua oltre la regione (max 30 s); la voce resta. | tempo eco, ripetizioni, volume |
| **Reverse** | Riverbero al contrario che cresce e arriva sull'attacco della regione, senza spostarlo. | durata ingresso (1-8 battiti), volume |
| **Stutter** | Ripete a tempo l'inizio della regione al posto della voce. | passo (1/4-1/32), mix |

Un Reverse su una parola all'inizio del file comincia prima della voce: in FL si sente solo se
**Inizio a battuta** è almeno 2 (la finestra lo segnala).

**Limiti attuali:** BPM fisso (niente automazione del tempo).

## Fasi

- [x] 1. Plugin vuoto e build Windows
- [x] 2. Caricamento voce, waveform, play sincronizzato, regioni, salvataggio
- [x] 3. Motore regioni, Throw, code, CLI offline
- [x] 4. Reverse con pre-roll, Stutter
- [ ] 5. Export wet e bounce, trascinamento in playlist, fine V1 (da provare)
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

Render offline (stesso motore del plugin), con `--wet` per i soli effetti:

    soundraw-cli voce.wav regioni.json uscita.wav

    { "bpm": 120, "regions": [ { "effect": "throw", "start": 48000, "end": 72000,
                                 "division": "1/8", "feedback": 0.4, "mix": 0.6 } ] }

`effect`: `throw`, `reverse`, `stutter`. Se un Reverse richiede anticipo, l'uscita inizia prima della voce
(il numero di campioni viene stampato).

## Licenza

[AGPLv3](LICENSE). Usa [JUCE](https://github.com/juce-framework/JUCE) 9 nella versione AGPLv3.
