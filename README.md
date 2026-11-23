# DIY Music Assistant speaker (ESP32-S3 + ESPHome)

A 3D-printed Wi-Fi speaker that plays lossless audio from [Music Assistant](https://music-assistant.io)
and lives in Home Assistant: an ESP32-S3 streams FLAC over Sendspin, applies EQ in software and
drives the amp over I2S. The full build is a 2-way active speaker with the crossover planned in the
same DSP. Light strips, a volume knob, a touch pad and room
sensors come along for the ride.

![Assembled speaker, front](case/renders/assembled-front.png)

## What's here

| Folder | What it is |
|---|---|
| [`esphome/`](esphome) | ESPHome firmware: `digiamp-player.yaml` plus a custom `dsp` speaker component (per-channel gain, bass and treble shelving filters, mono mix), every setting adjustable from Home Assistant |
| [`case/`](case) | Parametric OpenSCAD case (`smart-speaker.scad`), ready-to-print STLs and renders. 190×180×303 mm, PETG, sealed 5.2 L chamber for a Dayton ND105-4 woofer and ND20FA-6 tweeter |
| [`digiamp_test/`](digiamp_test) | Build guides as standalone HTML pages: **build guide** (wiring, light effects, assembly), **wiring guide** (ESP32-S3-Zero to IQaudio DigiAMP+), **expansion plan** (sensors, mic + echo cancellation, cheaper PCM5102A + TPA3118 audio board), plus an Arduino beep test for the amp |
| [`board_selftest/`](board_selftest) | Arduino sketch that finds shorted pins and solder bridges on a bare ESP32-S3-Zero |
| [`format_test/`](format_test) | Cycles sample rates and bit depths to see what the TAS5756M DAC locks to |
| [`i2c_diag/`](i2c_diag) | I2C wiring diagnostic for the DigiAMP+ |

Open the HTML guides straight from disk in a browser; they have no build step.

## Hardware

- **Controller:** ESP32-S3 (S3-Zero for the test rig, N16R8 dev board for the full build)
- **Audio, test rig:** IQaudio Pi-DigiAMP+ (TAS5756M) over I2S, controlled over I2C
- **Audio, full build:** PCM5102A DAC + TPA3118D2 stereo amp; one channel each for woofer and tweeter, crossover in software (designed in the build guide)
- **Extras:** two WS2815 strips (VU halo and ambient glow), KY-040 knob, TTP223 touch pad,
  LD2410C presence radar, BH1750 light sensor, AHT20 + BMP280, INMP441 mic

Wiring for each is in the guides; the ESPHome YAML header also lists the test-rig pinout.

## Firmware setup

```bash
cd esphome
cp secrets.example.yaml secrets.yaml   # Wi-Fi, API key, OTA password
esphome run digiamp-player.yaml
```

Needs ESPHome 2026.9 or newer (for the Sendspin media source). Home Assistant discovers the device;
add it, then pick it as a player in Music Assistant.

## Printing the case

The STLs in `case/stl/` are rendered from `case/smart-speaker.scad`. To change a dimension and
re-export one part:

```bash
openscad -D 'part="body"' -o body.stl case/smart-speaker.scad
```

Parts: `base`, `body`, `gasket`, `bay`, `light_ring` (translucent filament), `top_cap`, `rear_plate`,
`tray`, `knob`, plus fit-test rings for both drivers.

## License

[MIT](LICENSE), covering the firmware, sketches, case design and guides.
