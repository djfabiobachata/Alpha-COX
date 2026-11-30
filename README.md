# Alpha COX

**Compressore professionale VST3 / AU / Standalone** per macOS (Apple Silicon + Intel) e Windows 64 bit.
Pensato per funzionare bene in FL Studio, Ableton Live, Logic Pro, Cubase, Reaper, Studio One e nei software di
montaggio video (Premiere Pro, DaVinci Resolve, Final Cut Pro tramite AU).

![Build & Release](https://github.com/djfabiobachata/Alpha-COX/actions/workflows/build.yml/badge.svg)

![Alpha COX](docs/screenshot.png)

## Download

Vai su **[Releases](https://github.com/djfabiobachata/Alpha-COX/releases/latest)** e scarica:

| Sistema | File | Cosa installa |
|---|---|---|
| macOS | `Alpha-COX-x.y.z-macOS.pkg` | VST3, Audio Unit, app Standalone |
| Windows | `Alpha-COX-x.y.z-Windows-Setup.exe` | VST3, app Standalone |

Sono disponibili anche gli `.zip` per l'installazione manuale.

> **Mac:** il pacchetto non è firmato da Apple. Al primo avvio fai **clic destro sul `.pkg` → Apri**
> (oppure *Impostazioni di Sistema → Privacy e sicurezza → Apri comunque*).
> **Windows:** se compare SmartScreen scegli **Ulteriori informazioni → Esegui comunque**.

Percorsi di installazione:
- Windows VST3: `C:\Program Files\Common Files\VST3\Alpha COX.vst3`
- macOS VST3: `/Library/Audio/Plug-Ins/VST3/Alpha COX.vst3`
- macOS AU: `/Library/Audio/Plug-Ins/Components/Alpha COX.component`

## Funzioni

| Sezione | Controlli |
|---|---|
| **Dynamics** | Threshold (−60…0 dB), Ratio (1:1…∞:1), Knee (0…72 dB), Range (limite massimo di riduzione) |
| **Timing** | Attack (0.01…250 ms), Release (5 ms…2.5 s), Auto Release adattivo, Hold, Lookahead fino a 20 ms |
| **Style** | 8 algoritmi: Clean, Classic, Opto, Vocal, Mastering, Bus, Punch, Pumping |
| **Sidechain** | Interno/esterno, filtri HP e LP, campana EQ (boost/cut) per de-essing, ascolto del sidechain |
| **Stereo** | Stereo Link 0…100 %, modalità Mid/Side |
| **Character** | Saturazione Warm (armoniche pari) o Punch (soft-clip) con Drive |
| **Output** | Input/Output gain, Auto Gain, Dry/Wet (compressione parallela), Bypass con latenza compensata |
| **Qualità** | Oversampling Off / 2x / 4x (filtri a fase lineare) |
| **Display** | Cronologia in tempo reale di ingresso, uscita e riduzione di guadagno con **soglia trascinabile**, curva di trasferimento, VU meter analogico di gain reduction, meter LED, monitor di stato |

Altro:
- 19 preset di fabbrica (voce, batteria, mix bus, mastering, EDM pump, ducking, dialoghi video, podcast).
- Interfaccia ridimensionabile (trascina l'angolo in basso a destra); la dimensione viene ricordata nel progetto.
- Doppio click su una manopola = valore di default, **Shift + trascinamento** = regolazione fine.
- Latenza riportata alla DAW (lookahead + oversampling) e percorso dry allineato per il mix parallelo.
- Mono e stereo, qualsiasi sample rate e dimensione di buffer.

### Gli stili

| Stile | Carattere |
|---|---|
| Clean | Feed-forward trasparente, per qualsiasi uso |
| Classic | Feedback stile VCA anni '70 |
| Opto | Cella ottica: release più lento quando comprime di più — voce e basso |
| Vocal | Knee ampio automatico e rilevatore RMS veloce: livella la voce |
| Mastering | RMS morbido + release adattivo, massima trasparenza |
| Bus | "Colla" per gruppi di batteria e mix bus |
| Punch | Feedback che lascia passare i transienti |
| Pumping | Release lineare in dB: pompaggio evidente stile EDM |

## Sidechain in FL Studio

1. Inserisci Alpha COX sul canale del mixer da comprimere (es. il basso).
2. Sul canale della cassa: clic destro sulla freccia di routing verso il canale del basso → **Sidechain to this track**.
3. Nel plugin: menu ingranaggio ▸ **Processing** ▸ imposta l'ingresso *Sidechain* sulla traccia della cassa (se richiesto).
4. Attiva **EXTERNAL** nel pannello Sidechain (oppure carica il preset *EDM - Sidechain Pump*).

Il monitor in basso al display indica `EXTERNAL [LINKED]` quando il segnale sidechain è collegato.

## Software video

- **Premiere Pro / DaVinci Resolve**: usano il VST3. Prova i preset *Video - Dialogue Leveler*, *Video - Loudness Tamer* e *Ducking - Music Under VO*.
- **Final Cut Pro / Logic / GarageBand**: usano l'Audio Unit (incluso nel `.pkg` per Mac).

## Compilare dal sorgente

Requisiti: CMake ≥ 3.22, un compilatore C++17 (Xcode su Mac, Visual Studio 2022 su Windows). JUCE viene scaricato automaticamente.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release            # Mac: aggiungi -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release
ctest --test-dir build -C Release                    # test del motore DSP
```

I plugin compilati si trovano in `build/AlphaCOX_artefacts/Release/`.

## Release automatiche

Ogni push su `main` compila e valida il plugin su macOS, Windows e Linux con **pluginval** (e **auval** per l'AU).
Se il numero di versione nel file [`VERSION`](VERSION) non ha ancora una release, la CI crea
automaticamente la release `vX.Y.Z` con gli installer. Per pubblicare una nuova versione basta quindi
aggiornare `VERSION` (es. `1.0.1`) e fare push.

## Struttura

```
Source/
  dsp/CompressorEngine.h   motore di compressione (C++ puro, testabile)
  PluginProcessor.*        routing, sidechain, oversampling, latenza, preset, stato
  PluginEditor.*           interfaccia e layout
  gui/                     look & feel, manopole, display, meter
  Parameters.h, Presets.h  parametri e preset di fabbrica
tests/DspTests.cpp         test del motore
scripts/, installer/       creazione degli installer Mac (.pkg) e Windows (Inno Setup)
.github/workflows/         build, validazione e release automatiche
```

## Note

Alpha COX è un progetto indipendente: offre un set di funzioni paragonabile ai compressori professionali
moderni ma non contiene codice, grafica o marchi di terze parti e non è affiliato a FabFilter.

Costruito con [JUCE](https://juce.com) 8. JUCE è disponibile con licenza AGPLv3 oppure con licenza commerciale
(la licenza *Starter* è gratuita sotto una certa soglia di fatturato): se distribuisci il plugin, verifica
la licenza JUCE adatta al tuo caso.
