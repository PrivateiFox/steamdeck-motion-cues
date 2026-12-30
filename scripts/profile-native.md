# Native overlay power test (Legion Go S)

Use SteamOS Gaming Mode with Gamescope 3.17.2+ and the same static game scene,
brightness, refresh rate, FPS cap, TDP limit and MangoHud level throughout.
Unplug the device and allow temperatures/clocks to settle. Do not change the
running game or GPU settings between trials.

1. Save a baseline with Motion Cue Dots disabled.
2. Enable the overlay, disable simulation and idle saving, leave the handheld
   stationary. This measures the additional surface with no dot updates.
3. Turn on simulation (24-second repeats). Test 15, 30, and 60 FPS caps for
   three whole cycles each; leave other settings unchanged.
4. Turn simulation off and enable idle saving; move once, wait until dots
   disappear, verify power returns to the baseline. Watch for startup spikes.
5. Repeat baseline and best rate once. Check MangoHud remains visible and game
   input still works while dots are present.
6. Record live wattage and frame times from MangoHud, and optionally the
   read-only script below over SSH (reported GPU and battery power are separate
   metrics, not the configured TDP limit).

Run on device (copy script to Downloads first):
```sh
python3 profile_native.py --label off --seconds 72 > off.csv
python3 profile_native.py --label native15 --seconds 72 > native15.csv
```

No system settings, privileges, game, or plugin files are changed by this
script. It records process CPU as percent of one core, GPU busy %, available
GPU hwmon power readings, and battery discharge if exposed by the hardware.
Use identical duration per setting and compare median readings after warmup.
The compositor still receives a full-screen overlay layer even at low update
rates; a lower frame cap may not reduce the underlying composition cost. Do
not claim hardware-plane use or a wattage improvement without device data.
