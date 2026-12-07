# ESP32-Planetarium

An immersive, motion-controlled pocket planetarium for the M5StickC Plus.

<p align="center">
  <img src="docs/images/demo.gif" alt="Full-screen planetarium following simulated gyroscope movement across real constellations" width="270">
</p>

![ESP32](https://img.shields.io/badge/platform-ESP32-blue)
![M5StickC Plus](https://img.shields.io/badge/device-M5StickC%20Plus-orange)
![Arduino](https://img.shields.io/badge/framework-Arduino-00979D)
![License](https://img.shields.io/badge/sketch-Apache--2.0-green)

Explore the starry sky by turning the device in your hands. Thousands of real stars,
tinted by their temperature, sit over a dithered violet and blue nebula, and glowing
neon constellation figures connect them. A few unobtrusive constellation names help
you find your way.

The IMU reference is rotated **180 degrees around X**. Hold the screen in a
comfortable downward-looking pose, keep still briefly, and start exploring.
Press A whenever you want that pose to become the center again.

## Features

- Full-screen stereographic sky projection, including the screen corners.
- An embedded catalog of 5,044 stars, with J2000 positions, magnitudes, and color indices.
- Six star colors from the B-V index, with soft additive halos and a cross sparkle on the brightest stars.
- Anti-aliased glowing constellation lines and highlighted figure stars.
- A dithered nebula background with a Milky Way band, attached to the sky, plus faint decorative star dust.
- 743 line segments depicting the 88 constellations; Serpens has two source entries.
- Gyroscope navigation with accelerometer correction and startup gyro bias calibration.
- Wide and detail views, with no permanent title, button legend, or instrument panel.
- Offline operation with no external hardware or network connection.
- A desktop simulator that compiles the actual sketch, IMU filter, and renderer.

## Controls

| Input | Action |
| --- | --- |
| Turn or tilt the device | Move your viewpoint through the star atlas |
| A, front button | Recenter the current pose on the home view around Orion |
| B, side button | Toggle wide view (110 degrees vertically) and detail (65 degrees) |

At startup, hold still for about one second while `HOLD STILL...` is visible.
Calibration waits for 80 stationary IMU samples. The message disappears when ready.

The view uses **relative orientation**. The six-axis IMU does not provide an absolute
north reference, so heading can drift; A restores a comfortable reference. This is
an interactive star atlas, without geographic location, date/time calculation,
planet ephemerides, or automatic alignment with the actual sky above the observer.

## How it works

The catalog stores star positions as compact unit vectors. A home camera points
near Orion. A quaternion combines measured angular velocity with gravity-based
roll/pitch correction. Both gyroscope and accelerometer data receive the same proper
180-degree mounting rotation: `(x, y, z)` becomes `(x, -y, -z)`.

Recentering captures the current attitude. The camera then follows changes relative
to that attitude, so exploration works from a comfortable holding position.
Quaternions allow continuous movement without an Euler-angle pole singularity.
Samples delayed by more than 100 ms are discarded to avoid integrating an invented jump.

A rectangular stereographic projection maps the visible stars onto the whole display.
Constellation segments are subdivided along their spherical arcs before clipping.

### Rendering

Each frame is painted straight into the RGB565 sprite buffer in four passes:

1. **Nebula.** The background is sampled only every 8 pixels (about 600 samples):
   a Milky Way band around the galactic plane plus 28 soft colored clouds, mostly
   along that plane. Clouds that cannot reach the screen are skipped. The samples are
   interpolated bilinearly with integer steps and ordered (Bayer) dithering, which
   hides the banding of 16-bit color in dark gradients.
2. **Constellations.** Lines use an anti-aliased algorithm that spreads each step over
   four pixels with a glow profile. All drawing is additive, so overlapping glows
   brighten naturally.
3. **Stars.** One rotation matrix per frame projects every star; stars behind the
   viewer are rejected after three products. Faint stars are single pixels, brighter
   ones get a precomputed halo kernel whose size grows with magnitude, and the core is
   capped so bright stars keep their color.
4. **Labels.** Up to three nearby constellation names are placed with overlap rejection.

The nebula, the Milky Way band and the 3,600 dust stars are a stylized decoration,
not photometric data. They are generated from a fixed seed, so the sky looks the same
on every boot. On the desktop the renderer is about 2.5 times faster than the first
prototype, which drew a plain background with per-block `fillRect` calls.

<p align="center">
  <img src="docs/images/sky.png" alt="Wide full-screen star atlas centered around Orion" width="270">
  <img src="docs/images/detail.png" alt="Closer full-screen view of Orion" width="270">
</p>

These are screen exports generated from the real code by the desktop simulator.

## Hardware

| Device | Verification |
| --- | --- |
| M5StickC Plus, 135 x 240, built-in six-axis IMU | Compiles; not tested on hardware |

The renderer uses the detected display dimensions. Other M5Unified devices and their
IMU axis mappings have not been verified. A missing IMU produces a `NO IMU` message.
The target frame interval is 33 ms; actual performance needs measuring on hardware.

## Getting started

1. Install the Arduino IDE.
2. Add `https://espressif.github.io/arduino-esp32/package_esp32_index.json` in
   **File -> Preferences -> Additional boards manager URLs**.
3. Install **esp32 by Espressif Systems** in Boards Manager. Local verification uses
   core **4.0.0**, verified on December 7, 2026.
4. Install **M5Unified 0.3.1** and **M5GFX 0.3.1** in Library Manager. These are the
   versions used locally; older versions have not been checked.
5. Select **Tools -> Board -> esp32 -> M5StickCPlus**, then choose the USB port.
6. Open [`Planetarium/Planetarium.ino`](Planetarium/Planetarium.ino) and upload it.
7. Hold the device comfortably, let startup calibration finish, then move it to explore.

The Arduino CLI command, from the repository root, is:

```sh
arduino-cli compile -b esp32:esp32:m5stack_stickc_plus Planetarium
```

## Configuration

Edit [`Planetarium/Config.h`](Planetarium/Config.h) before building.

| Setting | Default | Purpose |
| --- | --- | --- |
| `IMU_ROTATE_180_X` | `true` | Rotate both sensor vectors 180 degrees around X |
| `GRAVITY_CORRECTION` | `1.8f` | Accelerometer correction gain |
| `CALIBRATION_SAMPLES` | `80` | Consecutive stationary samples for gyro bias |
| `IMU_SAMPLE_MS` | `10` | Minimum time between IMU updates |
| `FRAME_MS` | `33` | Minimum time between rendered frames |
| `BRIGHTNESS` | `160` | Display backlight, from 0 to 255 |
| `HOME_RA_DEGREES` | `83.8f` | Right ascension of the recentered home view |
| `HOME_DEC_DEGREES` | `2.0f` | Declination of the recentered home view |
| `WIDE_FOV_DEGREES` | `110.0f` | Vertical field of view in wide mode |
| `DETAIL_FOV_DEGREES` | `65.0f` | Vertical field of view in detail mode |
| `LIMITING_MAGNITUDE` | `6.0f` | Faintest displayed stars within the embedded catalog |
| `DUST_STARS` | `3600` | Faint decorative background stars, denser along the Milky Way |
| `NEBULA_CLOUDS` | `28` | Soft colored clouds painted under the stars |
| `REPORT_FRAME_TIME` | `false` | Print the average render and transfer time to Serial |

The catalog includes stars down to magnitude 6, all shown by default. Larger fields
of view and more visible stars increase rendering work. Set `REPORT_FRAME_TIME` to
`true` to measure the frame time on your device at 115200 baud. The dust stars use
3,600 x 8 bytes of RAM. Keep both
fields of view below 150 degrees. The 135 x 240 RGB565 canvas requires 64,800 bytes.
If allocation fails, the sketch displays a memory error.

## Simulator

Requires CMake and a C++17 compiler. Windows verification uses Visual Studio 2022
with its C++ desktop workload. ImageMagick (`magick`) builds and compresses the GIF.

From PowerShell at the repository root:

```powershell
.\tools\simulator\make_images.ps1
```

Manual build and checks:

```sh
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
```

```powershell
.\tools\simulator\build\Release\planetarium_sim.exe docs/images
.\tools\simulator\build\Release\planetarium_sim.exe --check
```

The simulator supplies consistent acceleration and angular velocity for a scripted
hand movement. It checks inverted mounting, gyro direction, tilt fusion, recentring,
stationary behavior, rectangular projection, zoom, buttons, clock rollover, and
missing-IMU handling. It exports an eight-second animation and two snapshots.
`planetarium_sim.exe --bench` prints the average render time on the PC, useful to compare
renderer changes.
It does not emulate ESP32 execution speed or physical sensor noise.
See [`tools/simulator/README.md`](tools/simulator/README.md).

## Catalog and attribution

Star positions and constellation data come from
[d3-celestial by Olaf Frohn](https://github.com/ofrohn/d3-celestial), pinned to revision
`7e720a3de062059d4c5400a379146a601d9010e0`. Its star source is the XHIP compilation
by Anderson and Francis (2012); its constellation figures and labels derive from
IAU material with modifications by Olaf Frohn. Coordinates use the J2000 epoch.

The original GeoJSON inputs, source license, and an offline generator are included
in [`tools/catalog`](tools/catalog/README.md). Regenerate the embedded data with:

```sh
python tools/catalog/generate.py
```

## Project structure

```text
Planetarium/            Arduino sketch, IMU fusion, sky renderer and embedded catalog
tools/catalog/          Pinned source data and offline catalog generator
tools/simulator/        Desktop adapters, navigation checks and image exporters
docs/images/            Generated GIF and PNG previews
```

## License

Original sketch code is licensed under [Apache-2.0](LICENSE). Catalog data retains
its [BSD-3-Clause license](Planetarium/Catalog-LICENSE.txt). Desktop simulator support code
adapted from ESP32-BrickBreaker is distributed under
[AGPL-3.0](tools/simulator/LICENSE); its Adafruit font retains its BSD notice.
See [NOTICE](NOTICE).

Made by [Luis Llamas](https://www.luisllamas.es).
