# NuLevel v1.0.0

Vocal gain rider by NuWorld Inc ("NuLevel by Nu Legacy"). Working name —
pending Evelyn's clearance, internal use only.

Listens to the vocal and rides its level toward TARGET LEVEL — quiet lines
come up, loud lines settle — with the ride drawn live in the GAIN TRACE
window (silver waveform, dashed gold TARGET line, glowing gold ride curve,
self-moving gold fader + RIDE readout tracking the live gain edge).

## Parameters

| ID | Name | Range | Default |
|---|---|---|---|
| target | Target Level | −40 … −6 dB | −18.0 dB |
| range | Range | 0 … 12 dB (±) | 6 dB |
| rangeMin | Range Min | −12 … 0 dB | −6.0 dB |
| rangeMax | Range Max | 0 … 12 dB | +6.0 dB |
| speed | Ride Speed | Slow / Medium / Fast | Medium |
| output | Output | −12 … +12 dB | 0.0 dB |
| rideOn | Ride On | on/off | on |
| bypass | Bypass | on/off | off |

Effective ride limits = RANGE window ∩ [MIN, MAX]. Ride-speed time
constants: Slow 1000 ms, Medium 250 ms, Fast 50 ms (gain smoothing, dB
domain, per-sample — no zipper noise). Detector: ~30 ms RMS envelope;
below −55 dBFS the ride freezes (silence is not ridden up). Latency:
0 samples (no lookahead). Bypass is bit-exact.

## Build

JUCE 8.0.4, VST3 + Standalone, company "NuWorld Inc".

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
```

## Harnesses (Tests/)

- `NuLevelTest` — Duke's bench (bypass bit-exact, pull-down, lift + caps,
  range/min/max limits, speed step responses, smoothness, output trim,
  latency, soak).
- `NuLevelShot <outDir>` — editor screenshots (live.png / bypassed.png)
  from the real built editor.
- `NuLevelRender <in.wav> <outPrefix>` — raw vs ridden A/B renders.
