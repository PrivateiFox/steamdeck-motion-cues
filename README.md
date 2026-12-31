


# Steam Deck Motion Cue Dots
https://github.com/user-attachments/assets/168230e9-617b-44dc-973d-01c738e015c8

A small Decky plugin that draws accelerometer-driven cue dots over games.

> This experimental fork branch adds Legion Go S support, native transparent dots that coexist with MangoHud, idle-power saving and an optional IMU-only vehicle-motion heuristic. Build this branch from source for those features; the upstream release linked below does not include them.

## Install

This fork requires Gamescope 3.17.2 or newer (SteamOS 3.10 Beta at the time of writing). Check using `pacman -Q gamescope`. No shader fallback is included; reinstall the older ZIP if necessary.

You need [Decky Loader](https://github.com/SteamDeckHomebrew/decky-loader) installed on your Steam Deck.

1. Build this experimental fork and use its `SteamDeckMotionCues-<version>.zip`. Do not use the upstream release or GitHub source archive for this build.
2. Put the ZIP on your Deck. Either download it with the browser in Desktop Mode, which saves it to `~/Downloads`, or copy it from another computer over SSH:

   ```sh
   scp SteamDeckMotionCues-*.zip deck@steamdeck.local:Downloads/
   ```

3. In Gaming Mode, open the Quick Access menu (the `...` button), go to the Decky tab and select the gear icon. On the General page, turn on **Developer mode**.
4. Open the **Developer** page, choose **Install Plugin from ZIP File**, browse to the ZIP and confirm the install.
5. Launch a game, open **Motion Cue Dots** from the Decky tab and turn on **Enable**. The toggle stays unavailable until a game is running, including when testing with **Simulate Motion**.

To update, disable Motion Cue Dots first, then install a newer ZIP the same way. Your settings are kept. This avoids replacing a running renderer executable. To remove the plugin, open Decky's settings, go to **Plugins** and choose **Uninstall** from the plugin's menu.

The plugin runs as the `deck` user and does not ask for root. Native Steam Deck input remains supported by the original HID reader. The Legion Go S prototype reads the InputPlumber virtual controller's HID reports without writing to the controller or changing SteamOS. The legacy InputPlumber 0.78.0 scaling was tested on a Go S; other variants and newer versions need additional validation. The release ships one native executable with GLFW 3.4 linked statically. SteamOS provides libc, libstdc++, OpenGL and X11, so no extra packages are needed.

### Troubleshooting

If the dots do not appear, the plugin panel shows a "Renderer problem" line when the overlay fails to start. To see the full log, SSH into the Deck and run this while you toggle **Enable**:

```sh
journalctl -u plugin_loader -f
```

## Controls

- **Enable** toggles the cue overlay for the current game.
- A power warning is shown if the plugin detects SteamOS's built-in Performance Overlay (MangoHud) is enabled. In one Legion Go S static-scene test, the motion cues alone added about 0.2 W, but added about 3.8 W with MangoHud visible. Effects vary with hardware and workload. The plugin does not change MangoHud or Gamescope settings. Detection is best effort and does not cover separately injected MangoHud instances.
- **Simulate Motion** uses a looping car-like motion pattern for testing.
- **Idle Power Saving** (optional) destroys the native Gamescope overlay after motion and dot drift settle, and wakes on movement. It keeps sampling the IMU at a reduced 30 Hz while idle.
- **Auto Vehicle Motion (Experimental)** (optional) activates cues on sustained moderate horizontal acceleration with limited rotation/vertical impact and holds the inference through short stops. This is a local IMU-only heuristic, not validated vehicle recognition; it may misclassify handheld motion or miss smooth travel. Both options default to off.
- **Wave Motion** makes checkerboard dots pulse in size as the field drifts.
- **Overlay Frame Rate** offers 15/30/60 FPS caps, independent of game FPS. Slow motion uses at most 15 FPS; unchanged frames are not presented. Only an X11 external overlay is used; no ReShade effect or compositor settings are changed.
- **Dot Color** offers presets and a custom color picker.
- **Dot Amount** controls the density of the dots.
- **Dot Size** adjusts the size of each dot.
- **Transparency** adjusts the opacity of the dots.
- **Motion Response** scales how strongly acceleration moves the dots.

The experimental Go S tilt filter uses a brief, gated gravity correction after pitch/roll (not ordinary yaw) and applies bias/quantization filtering to both observed virtual controller scales. It is independently tuned against local handheld IMU captures. It has not been validated during real transit; native Deck filtering is unchanged.

## Build

Install frontend dependencies and build the Decky bundle.

```sh
pnpm install --frozen-lockfile
pnpm run test
pnpm run build
```

Build the Linux x86-64 renderer with Docker on Linux or macOS. The Ubuntu 22.04 build fetches the pinned GLFW 3.4 source archive, verifies its SHA-256 and compiles its X11 backend into the renderer.

```sh
pnpm run build:backend:docker
```

To build directly on Linux x86-64, install CMake 3.14 or newer, C and C++17 compilers, Make, GNU binutils, CA certificates, and pkg-config, the GLVND and X11 development headers (Xlib, Xext, Xcursor, Xi, Xinerama and Xrandr).

```sh
pnpm run build:backend
```

Both builds check the executable's direct shared-library dependencies and reject GLIBC versions above 2.35 or GLIBCXX versions above 3.4.30. Only `bin/SteamDeckMotionCues` is exported. The release includes the renderer and frontend license notices in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

After building the frontend and renderer, create the installable ZIP and its SHA-256 checksum.

```sh
pnpm run package
```

The files are written to `release/SteamDeckMotionCues-<version>.zip` and a matching `.sha256` file, where the version comes from `package.json`. Packaging checks that the renderer is a 64-bit x86 ELF executable.


## Activation tests

The idle and vehicle heuristics can be tested independently of the compositor:

```sh
c++ -std=c++17 -O2 backend/tests/motion_activation_test.cpp -o /tmp/motion_activation_test
/tmp/motion_activation_test
```

A finite simulated test can be run in Gamescope using the renderer arguments `--simulate-motion 1 --simulate-seconds 3 --idle-power 1 --auto-vehicle 1`. A motion burst should show the overlay, then remove it after the glide and quiet hold. The experimental heuristic has not been validated on a real passenger trip.

## Attribution
- Huge shoutout to TheLogicMaster on github and their [Overlaid repo](https://github.com/TheLogicMaster/OverLaid), from which I learned how to build an overlay and integrate it into a Decky plugin.
- Another huge shoutout to kmicki for https://github.com/kmicki/SteamDeckGyroDSU for their reverse engineering efforts to sniff the steamdeck's imu data

- Legion Go S virtual-controller report format and legacy unit conversion informed by [InputPlumber](https://github.com/ShadowBlip/InputPlumber).

## Power profiling

See [the test checklist](scripts/profile-native.md) for comparing native
presentation caps against the disabled baseline. Gamescope 3.17.2 implements
[multiple external overlays](https://github.com/ValveSoftware/gamescope/commit/8b8c92ebad6d8a9b399c117508fb0e60c60a6251)
using its unscaled external-overlay path, so a smaller surface is not a drop-in
replacement for full-screen dot coverage. The extra layer may still require
GPU composition; lower update rates do not guarantee hardware scanout.
