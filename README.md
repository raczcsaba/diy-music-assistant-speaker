# DIY Music Assistant speaker (ESP32-S3 + ESPHome)

[![CI](https://github.com/raczcsaba/diy-music-assistant-speaker/actions/workflows/ci.yml/badge.svg)](https://github.com/raczcsaba/diy-music-assistant-speaker/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![ESPHome](https://img.shields.io/badge/ESPHome-%E2%89%A5%202026.9-000?logo=esphome)](https://esphome.io)
[![OpenSCAD](https://img.shields.io/badge/case-OpenSCAD-f9d72c)](case/smart-speaker.scad)

A 3D-printed Wi-Fi speaker that plays lossless audio from [Music Assistant](https://music-assistant.io)
and lives in Home Assistant. An ESP32-S3 receives FLAC over Sendspin, runs it through a custom DSP
component written in C++ and drives the DAC/amp over I2S. Every EQ setting is a slider in Home
Assistant, and two LED strips show a VU meter that is synced to the audio actually leaving the speaker.

The finished design is a 2-way active speaker (4" woofer + ¾" tweeter in a sealed, ported 5.2 L
PETG cabinet) with the crossover in the same DSP. The firmware runs today on a bench test rig;
the crossover and the final audio board are the next step (see [Status](#status-and-roadmap)).

<p align="center">
  <img src="case/renders/assembled-front.png" width="32%" alt="Assembled speaker, front">
  <img src="case/renders/exploded-front.png" width="32%" alt="Exploded view of the case parts">
  <img src="case/renders/body-section.png" width="32%" alt="Section through the body showing the port and ribs">
</p>
<p align="center"><sub>OpenSCAD renders: assembled, exploded, and a section through the body with the L-shaped port.</sub></p>

## Highlights

- **Lossless streaming**: Sendspin media source, FLAC/PCM only, 48 kHz / 24-bit (the ceiling of
  ESPHome's `speaker_source` media player; the DAC itself was verified up to 176.4 kHz / 32-bit).
- **Custom ESPHome DSP component** ([`esphome/components/dsp`](esphome/components/dsp)): a
  pass-through `speaker` that sits between the resampler and the I2S output and applies mono mix,
  per-channel gain and RBJ-cookbook bass/treble shelving biquads (transposed direct form II) on the
  32-bit stream. It pre-attenuates by the largest boost so the shelves can't clip, and settings
  change from the main loop while the audio task keeps running (atomic dirty flag).
- **Audio-synced LEDs**: the DSP keeps a short history of block levels with timestamps, so the VU
  effects can look up the level of the audio *currently* coming out of the speaker, compensating for
  what is still queued in the I2S buffer.
- **Home Assistant native**: amp limit, DSP gains, shelf frequencies, mono, VU sensitivity/range/delay
  and an amp status sensor are all entities, restored after reboot.
- **Parametric case**: one OpenSCAD file, 11 printable parts, driver cut-outs from the Dayton spec
  sheets, L-shaped port tuned to about 56 Hz, fit-test rings for both drivers.

## How it works

```mermaid
flowchart LR
    MA["Music Assistant<br/>server"] -- "Sendspin over Wi-Fi<br/>FLAC 48 kHz / 24-bit" --> ESP
    HA["Home Assistant"] <-- "ESPHome native API<br/>(EQ, limits, lights)" --> ESP
    subgraph ESP["ESP32-S3 (ESPHome)"]
        direction LR
        SRC["Sendspin source<br/>+ FLAC decode"] --> RS["Resampler<br/>(to 32-bit)"] --> DSP["DSP component<br/>mono · gain · bass/treble"] --> I2S["I2S output"]
        DSP -. "level history" .-> VU["LED effects"]
    end
    I2S -- "I2S" --> DAC["DAC + amp<br/>test rig: DigiAMP+ (TAS5756M)<br/>full build: PCM5102A + TPA3118D2"]
    ESP -- "I2C (test rig)" --> DAC
    DAC --> SPK["Woofer + tweeter"]
    VU --> LED["WS2815 strips<br/>VU halo + ambient glow"]
```

## Bill of materials

Taken from the firmware, the case file and the build guides. Two configurations exist: the bench
**test rig** the firmware currently targets, and the **full build** the case is designed around.

| Part | Role | Test rig | Full build |
|---|---|:-:|:-:|
| ESP32-S3-Zero | Controller (4 MB flash, 2 MB PSRAM) | ✓ | |
| ESP32-S3 N16R8 dev board | Controller (16 MB flash, 8 MB PSRAM, room for voice) | | ✓ |
| IQaudio Pi-DigiAMP+ (TAS5756M) | I2S DAC + stereo amp, configured over I2C | ✓ | |
| PCM5102A I2S DAC module | DAC | | ✓ |
| TPA3118D2 stereo amp board (2×30–45 W, 12–24 V) | One channel each for woofer and tweeter | | ✓ |
| Dayton Audio ND105-4 | 4" woofer, 4 Ω | | ✓ |
| Dayton Audio ND20FA-6 | ¾" tweeter, 6 Ω | | ✓ |
| WS2815 12 V LED strips (60 LED/m) | VU halo (top) and ambient glow (plinth) | ✓ | ✓ |
| 12 V buck converter | LED supply | ✓ | ✓ |
| XL4015 buck converter set to 5.0 V | ESP and sensor supply | | ✓ |
| 24 V 3 A power supply, DC-21SC panel jack, 3.15 A fuse | Main power | | ✓ |
| KY-040 rotary encoder, TTP223 touch pad | Volume / play-pause, Assist / mic mute | | planned |
| LD2410C radar, BH1750, AHT20 + BMP280, INMP441 mic | Presence, light, climate, voice | | planned |
| PETG filament (+ translucent for the light ring, TPU for the gasket), M3 heat-set inserts | Case | | ✓ |

Pinouts, power wiring and module jumper settings are in the guides under [`digiamp_test/`](digiamp_test).

## Repository layout

```
.
├── esphome/
│   ├── digiamp-player.yaml          # device config (test rig pinout in the header)
│   ├── secrets.example.yaml         # copy to secrets.yaml (gitignored)
│   └── components/dsp/speaker/      # custom DSP speaker component (Python schema + C++)
├── case/
│   ├── smart-speaker.scad           # parametric case, all parts in one file
│   ├── stl/                         # exported, ready-to-print parts
│   └── renders/                     # PNG renders
├── digiamp_test/
│   ├── build-guide.html             # acoustics, wiring, light effects, assembly
│   ├── wiring-guide.html            # ESP32-S3-Zero to DigiAMP+ test rig
│   ├── expansion-plan.html          # sensors, mic + echo cancellation, cheaper audio board
│   └── digiamp_test.ino             # Arduino beep test for the amp
├── board_selftest/                  # finds shorted pins / solder bridges on a bare S3-Zero
├── format_test/                     # cycles sample rates and bit depths against the TAS5756M
├── i2c_diag/                        # I2C wiring diagnostic for the DigiAMP+
└── .github/workflows/ci.yml         # ESPHome config validation + OpenSCAD render check
```

The HTML guides are standalone pages with no build step; open them from disk in a browser.

## Building it

### 1. Firmware

Needs ESPHome 2026.9 or newer (for the Sendspin media source).

```bash
pip install esphome
cd esphome
cp secrets.example.yaml secrets.yaml   # Wi-Fi, API encryption key, OTA and fallback AP passwords
esphome config digiamp-player.yaml     # validate
esphome run digiamp-player.yaml        # build and flash (USB the first time, OTA afterwards)
```

Home Assistant discovers the device. Add it, then pick it as a player in Music Assistant.
Set the LED counts and colour order in the `substitutions` block at the top of the YAML.

### 2. Bring-up sketches (optional)

Before flashing ESPHome on new hardware, the Arduino sketches help isolate problems:
`board_selftest` checks the bare board for shorts, `i2c_diag` checks the amp's I2C wiring,
`digiamp_test` plays a test tone and `format_test` finds which sample formats the DAC locks to.

### 3. Case

The STLs in `case/stl/` are exported from `case/smart-speaker.scad`. Print `woofer_fit` and
`tweeter_fit` first to confirm the driver cut-outs. To change a dimension and re-export a part:

```bash
openscad -D 'part="body"' -o body.stl case/smart-speaker.scad
```

Parts: `base`, `body`, `gasket`, `bay`, `light_ring` (translucent filament), `top_cap`,
`rear_plate`, `tray`, `knob`, `woofer_fit`, `tweeter_fit`. Outer size is 190 × 180 × 303 mm.

### 4. Wiring and assembly

Follow [`digiamp_test/wiring-guide.html`](digiamp_test/wiring-guide.html) for the test rig and
[`digiamp_test/build-guide.html`](digiamp_test/build-guide.html) for the full build. Set every buck
converter's output voltage with nothing connected before wiring the strips or the ESP.

## Status and roadmap

**Working (test rig: ESP32-S3-Zero + DigiAMP+)**
- [x] Sendspin FLAC playback from Music Assistant at 48 kHz / 24-bit
- [x] DSP component: mono mix, per-channel gain, bass and treble shelves, all tunable from Home Assistant
- [x] TAS5756M setup over I2C, amp limit, amp status sensor
- [x] Two LED strips with audio-synced VU and ambient effects

**Designed, not yet built**
- [x] Case modelled, STLs exported, acoustic design reviewed (box volume, port air speed, excursion) in the build guide
- [ ] Move to the full-build audio board (PCM5102A + TPA3118D2) and drop the TAS5756M-specific code
- [ ] Linkwitz-Riley 24 dB/oct crossover at about 3–3.5 kHz, tweeter attenuation, and a 42 Hz LR4
      high-pass to protect the woofer, all in the DSP component
- [ ] Knob, touch pad and sensors in the firmware
- [ ] Voice assistant with echo cancellation on the N16R8 (plan in the expansion guide)

**Tooling**
- [x] CI validates the ESPHome config and renders case parts with OpenSCAD
- [ ] Full ESPHome firmware compile in CI

## License

[MIT](LICENSE), covering the firmware, sketches, case design and guides.
