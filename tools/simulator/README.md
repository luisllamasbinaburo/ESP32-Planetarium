# Desktop planetarium simulator

Compiles the actual `Planetarium.ino`, `Orientation.cpp`, and `Sky.cpp` against a minimal
Arduino/M5Unified adapter. A scripted physical rotation generates matching gravity
and gyro vectors; those pass through the same mounted IMU filter as on the ESP32.

## Build and export

From the repository root, with CMake, a C++17 compiler, and ImageMagick (`magick`):

```powershell
.\tools\simulator\make_images.ps1
```

Manual Windows build with Visual Studio 2022:

```sh
cmake -S tools/simulator -B tools/simulator/build -G "Visual Studio 17 2022" -A x64
cmake --build tools/simulator/build --config Release
```

```powershell
.\tools\simulator\build\Release\planetarium_sim.exe docs/images
```

Unix-style generators use `tools/simulator/build/planetarium_sim`.
`make_images.sh` provides equivalent steps. Linux/macOS have not been checked locally.

## Outputs

| File in `docs/images` | Content |
| --- | --- |
| `demo.gif` | Eight-second sweep through the star atlas using simulated IMU input |
| `sky.png` | Wide view centered around Orion |
| `detail.png` | Detail view after recentering and pressing B |

Exports contain only the full display, at 2x nearest-neighbor scaling (270 x 480).
There is no circular mask, border, or illustrated device enclosure.
The GIF contains 100 frames at 12.5 fps. The dithered nebula has thousands of colors,
so the simulator writes the frames as PNG and ImageMagick quantizes them to 128 colors.
`make_images` also compresses the PNG exports. The optional output directory is created automatically.

## Checks

```powershell
.\tools\simulator\build\Release\planetarium_sim.exe --check
```

Checks run before every export and return a nonzero exit code on failure. They cover
the 180-degree mounting transform, gyro sign and angular scale, matching physical
tilt, recentering, a stationary sky, full-screen corner visibility, back-hemisphere
clipping, zoom, held buttons, time rollover, invalid samples, and missing IMU.

`planetarium_sim.exe --bench` renders 600 frames and prints the average render time on the PC.

The simulator does not predict physical sensor noise, display transfer time,
ESP32 frame rate, available device RAM, or real button debounce.

## Attribution

The fake Arduino/M5Unified adapters, shell wrapper, and PNG export
helpers derive from Luis Llamas's ESP32-BrickBreaker simulator. The combined simulator
is distributed under [AGPL-3.0](LICENSE). `fake/glcdfont.h` preserves the Adafruit
BSD font notice. The independently usable original sketch code is Apache-2.0;
embedded catalog data remains BSD-3-Clause. See the repository NOTICE.
