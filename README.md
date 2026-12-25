# Model 6 — by ECHOSCAPE

**Version 1.0.0** · by ECHOSCAPE

![Model 6](images/mpc-1-BOARD.png)

## Download

| File | For |
|---|---|
| [`Model-6-v1.0.0-MPC-32bit.zip`](https://github.com/Echoscape/MODEL-6-MPC-VST/raw/main/download/Model-6-v1.0.0-MPC-32bit.zip) | MPC X, X SE, Live, Live II, One, One+, Key 61, Key 37, Force (standalone) |
| [`Model-6-v1.0.0-MPC-64bit.zip`](https://github.com/Echoscape/MODEL-6-MPC-VST/raw/main/download/Model-6-v1.0.0-MPC-64bit.zip) | MPC Live III, XL, Sample (standalone) |
| [`Model-6-v1.0.0-Windows-VST2.zip`](https://github.com/Echoscape/MODEL-6-MPC-VST/raw/main/download/Model-6-v1.0.0-Windows-VST2.zip) | MPC desktop software on Windows |
| [`Model-6-v1.0.0-Windows-VST3.zip`](https://github.com/Echoscape/MODEL-6-MPC-VST/raw/main/download/Model-6-v1.0.0-Windows-VST3.zip) | Windows DAWs that load VST3 (x64 and ARM64), generic controls, no custom window |
| [`Model-6-v1.0.0-Windows-CLAP.zip`](https://github.com/Echoscape/MODEL-6-MPC-VST/raw/main/download/Model-6-v1.0.0-Windows-CLAP.zip) | Windows DAWs that load CLAP (x64, ARM64 in a subfolder), generic controls, no custom window |

Standalone MPC: unzip and copy the plugin folder into **VST2 Plugins** at the top of your USB drive or SD card, then restart (MPC OS 3.10.1 or later, External Plugin Support on in Preferences > Enhancements). Each zip has an INSTALL.txt.

## Screens

![](images/mpc-2-DIST.png)
![](images/desktop-page-1.png)

## Build from source

This folder is an [MPC Plugin SDK](https://github.com/Echoscape/mpc-sdk) project: put it in the SDK's `plugins/` folder and run `python tools/build.py "plugins/Model 6" --desktop`; `python tools/build_wrappers.py "plugins/Model 6"` makes the VST3 and CLAP builds.

A five-pedal modeling board for the Akai MPC: distortion, modulation, filter, delay and an amp
modeler, each with its own illustrated page. Original DSP and original artwork, inspired by the
classic family of green / purple / orange / yellow / blue modeling stomp boxes (no third-party
code, samples, impulse responses, logos or names).

Runs on standalone MPCs (MPC OS 3.10.1 or later, External Plugin Support turned on) and in the
MPC desktop software (3.10.2 or later, macOS and Windows). It's an effect, so it also runs on the
MPC Sample as Knob FX.

## Signal flow

```
in → Input → [Dist → Filter] or [Filter → Dist] (Order) → Amp → Mod → Delay → Mix with dry → Volume → out
```

Every pedal has an On switch; switching crossfades over a few ms so footswitches never click.
The delay keeps running while it's off, so its tail rings out naturally when you switch it off.

## Pages

| Page | Look | Controls |
|---|---|---|
| **BOARD** | Pedalboard: a mini amp head and four mini pedals that light up when on | Amp On, Input, Mix, Volume; Dist / Mod / Filter / Delay On |
| **DIST** | Grungy, rusted steel with bolts and hazard stripes | Dist Model, Drive, Dist Level, Dist Bass / Mid / Treble, Dist On |
| **MOD** | Liquid chrome swirl with an oil-slick sheen | Mod Model, Speed (or Mod Sync), Depth, Tweak, Mod Mix, Mod On |
| **FILTER** | Scratchy pen sketch with watercolour splashes | Filter Model, Freq, Q, Sens, Filt Speed, Filter Mix, Order, Filter On |
| **DELAY** | Psychedelic ripples with echo-trail shadows | Delay Model, Dly Sync, Time or Division, Repeats, Dly Tone, Dly Mod, Delay Mix, Delay On |
| **AMP** | Stencil graffiti on a whitewashed brick wall | Amp Model, Cab, Amp Drive, Amp Level, Bass, Middle, Treble, Presence, Reverb, Amp On |

## Models

- **Distortion (8):** Screamer, Blues OD, Grit, Crunch Box, Big Fuzz, Round Fuzz, Octave Fuzz, Bit Wreck
- **Modulation (9):** Chorus, Flanger, Phaser, Vibe, Tremolo, Vibrato, Rotary, Ring Mod, Auto Pan.
  *Tweak* is model-specific: feedback (flanger / phaser), lamp throb (vibe), square-ness (tremolo),
  horn / drum balance (rotary), carrier pitch (ring mod), shape (auto pan). *Mod Sync* locks the
  speed to the MPC tempo (1/1 … 1/16T).
- **Filter (8):** Env Up, Env Down, Auto Wah, Step Wah, Talk Box, Slow Sweep, Synth Oct, Throb.
  *Sens* is envelope sensitivity (or sweep width / volume swell, depending on the model);
  *Filt Speed* drives the LFO, step rate or sweep time.
- **Delay (9):** Digital, Tape Echo, Analog, Multi-Head, Ping Pong, Reverse, Lo-Res, Sweep, Ducking.
  Up to 4 s, free (ms) or synced to the MPC tempo. *Dly Mod* is model-specific (wow & flutter,
  head mix, crush amount, sweep depth, ducking amount).
- **Amp (8):** Jazz Clean, Black Panel, Tweed, Class A, Brit Crunch, Brit Lead, Modern Hi, Bass Amp,
  through No Cab / 1x12 / 2x12 / 4x10 / 4x12 (filter-modelled cabinets) and a small room reverb.

## Presets

Clean Slate, Hyperpop Crunch, Slushwave Haze, Funk Wah, Fuzz Wall, Talk Box Lead, Reverse Dream,
Chip Crush. They're level-matched to within about 1 dB.

## MPC Sample (Knob FX)

Knobs: **Drive** (Amp Drive), **Reverb**, **Echo** (Delay Mix).
SHIFT + knobs: **Amp** (Amp Model), **Repeats**, **Volume**.
On the MPC Sample only Amp and Delay are on (the defaults), since there are no on/off switches there.

## CPU

About 0.3–0.7 % of real time on a desktop CPU with every pedal on (host simulator). No oversampling;
the distortion and amp stages use gentle anti-fizz filtering instead.

## Not implemented (yet)

- No looper (the green delay pedal's famous looper isn't part of this version).
- No reverb pedal: the amp's Reverb is a small room only.
- Cabinets are filter models, not impulse responses.

## Files

- `src/` — the plugin: `Model6.cpp` (parameters, chain, presets) and one header per pedal
  (`dist.h`, `mod.h`, `filter.h`, `delay.h`, `amp.h`, shared bits in `common.h`). MIT licence.
- `ui.json` — the touch pages; `gui_layout.py` — the desktop window (`assets/GUI-Popout.json`).
- `art.py` + `art_lib.py` — paint every picture in `assets/` procedurally (`python3 art.py`).
- `art_fonts/` — display fonts used only while painting the art (SIL OFL / Apache 2.0, licences
  alongside); the plugin itself doesn't load them.
