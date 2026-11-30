# Alpha COX

**Professional VST3 / AU / Standalone compressor** for macOS (Apple Silicon + Intel) and 64-bit Windows.
Designed to work well in FL Studio, Ableton Live, Logic Pro, Cubase, Reaper, Studio One and in video editing
software (Premiere Pro, DaVinci Resolve, Final Cut Pro via AU).

![Build & Release](https://github.com/djfabiobachata/Alpha-COX/actions/workflows/build.yml/badge.svg)

![Alpha COX](docs/screenshot.png)

## Download

Go to **[Releases](https://github.com/djfabiobachata/Alpha-COX/releases/latest)** and download:

| System | File | Installs |
|---|---|---|
| macOS | `Alpha-COX-x.y.z-macOS.pkg` | VST3, Audio Unit, Standalone app |
| Windows | `Alpha-COX-x.y.z-Windows-Setup.exe` | VST3, Standalone app |

`.zip` archives are also available for manual installation.

> **macOS:** the installer is not notarized by Apple. On first launch **right-click the `.pkg` → Open**
> (or *System Settings → Privacy & Security → Open Anyway*).
> **Windows:** if SmartScreen appears, choose **More info → Run anyway**.

Install locations:
- Windows VST3: `C:\Program Files\Common Files\VST3\Alpha COX.vst3`
- macOS VST3: `/Library/Audio/Plug-Ins/VST3/Alpha COX.vst3`
- macOS AU: `/Library/Audio/Plug-Ins/Components/Alpha COX.component`

## Features

| Section | Controls |
|---|---|
| **Dynamics** | Threshold (−60…0 dB), Ratio (1:1…∞:1), Knee (0…72 dB), Range (maximum gain reduction) |
| **Timing** | Attack (0.01…250 ms), Release (5 ms…2.5 s), adaptive Auto Release, Hold, Lookahead up to 20 ms |
| **Style** | 8 algorithms: Clean, Classic, Opto, Vocal, Mastering, Bus, Punch, Pumping |
| **Sidechain** | Internal/external, HP and LP filters, bell EQ (boost/cut) for de-essing, sidechain listen |
| **Stereo** | Stereo Link 0…100 %, Mid/Side mode |
| **Character** | Warm (even harmonics) or Punch (soft-clip) saturation with Drive |
| **Output** | Input/Output gain, Auto Gain, Dry/Wet (parallel compression), latency-compensated Bypass |
| **Quality** | Oversampling Off / 2x / 4x (linear-phase filters) |
| **Display** | Real-time history of input, output and gain reduction with a **draggable threshold**, transfer curve, analogue GR needle meter, LED meters, status monitor |

Also:
- 19 factory presets (vocals, drums, mix bus, mastering, EDM pump, ducking, video dialogue, podcast).
- Resizable interface (drag the bottom-right corner); the size is saved with the project.
- Double-click a knob = default value, **Shift + drag** = fine adjustment.
- Latency reported to the DAW (lookahead + oversampling) and a time-aligned dry path for parallel mixing.
- Mono and stereo, any sample rate and buffer size.

### Styles

| Style | Character |
|---|---|
| Clean | Transparent feed-forward, all-purpose |
| Classic | 70s-style VCA feedback |
| Opto | Optical cell: release slows down as it compresses harder — vocals and bass |
| Vocal | Wide automatic knee and fast RMS detector: levels vocals |
| Mastering | Smooth RMS + adaptive release, maximum transparency |
| Bus | "Glue" for drum groups and the mix bus |
| Punch | Feedback design that lets transients through |
| Pumping | Linear-in-dB release: obvious EDM-style pumping |

## Sidechain in FL Studio

1. Insert Alpha COX on the mixer track you want to compress (e.g. the bass).
2. On the kick's mixer track: right-click the routing arrow to the bass track → **Sidechain to this track**.
3. In the plugin wrapper: gear menu ▸ **Processing** ▸ assign the *Sidechain* input to the kick track (if needed).
4. Turn on **EXTERNAL** in the Sidechain panel (or load the *EDM - Sidechain Pump* preset).

The status monitor below the display shows `EXTERNAL [LINKED]` when the sidechain signal is connected.

## Video software

- **Premiere Pro / DaVinci Resolve**: use the VST3. Try the *Video - Dialogue Leveler*, *Video - Loudness Tamer* and *Ducking - Music Under VO* presets.
- **Final Cut Pro / Logic / GarageBand**: use the Audio Unit (included in the Mac `.pkg`).

## Building from source

Requirements: CMake ≥ 3.22 and a C++17 compiler (Xcode on macOS, Visual Studio 2022 on Windows). JUCE is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release            # macOS: add -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release
ctest --test-dir build -C Release                    # DSP engine tests
```

The built plugins are in `build/AlphaCOX_artefacts/Release/`.

## Automatic releases

Every push to `main` builds the plugin and validates it on macOS, Windows and Linux with **pluginval**
(and **auval** for the Audio Unit). If the version number in the [`VERSION`](VERSION) file has no release yet,
CI automatically creates the `vX.Y.Z` release with the installers. To publish a new version, just bump
`VERSION` (e.g. `1.0.2`) and push.

## Project layout

```
Source/
  dsp/CompressorEngine.h   compression engine (plain C++, testable)
  PluginProcessor.*        routing, sidechain, oversampling, latency, presets, state
  PluginEditor.*           interface and layout
  gui/                     look & feel, knobs, displays, meters
  Parameters.h, Presets.h  parameters and factory presets
tests/DspTests.cpp         engine tests
scripts/, installer/       Mac (.pkg) and Windows (Inno Setup) installer packaging
.github/workflows/         build, validation and automatic releases
```

## Notes

Alpha COX is an independent project: all DSP code and graphics are original, and it contains no third-party
code, graphics or trademarks (apart from the JUCE framework mentioned below).

Built with [JUCE](https://juce.com) 8. JUCE is available under the AGPLv3 or a commercial licence
(the free *Starter* licence applies below a revenue threshold): if you distribute the plugin, make sure you
use the JUCE licence that fits your case.
