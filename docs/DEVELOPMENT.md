# SmartGirder

SmartGirder displays an MQTT-driven dashboard on either a Raspberry Pi GPIO
HUB75 LED matrix or a wxWidgets desktop simulator. Select the interface at build
time with `TARGET=rpi` or `TARGET=sim`. Without `TARGET`, the compiler's target
architecture selects `sim` for x86 and `rpi` for ARM/aarch64. Other architectures
require an explicit `TARGET`.

## Desktop Simulator

On an x86 Linux PC, install a C++20 compiler, Make, the Mosquitto development
library, GraphicsMagick++ development libraries, libpng development libraries,
and wxWidgets development libraries (`wx-config` must be available).

From the repository root:

```sh
make
./smartgirder
```

The simulator uses the bundled, simulator-adapted graphics headers and font
implementation. It does not link the GPIO matrix library or initialize HUB75
hardware. The wx application and timers live in the simulator source file;
`_SIMULATE` is defined by the build, not by a shared application header.

### Bitmap Cache

The simulator caches its enlarged LED raster and a native wx bitmap. Changed
cells are compared with the last cached frame, so clearing and restoring the
same pixels before a render does not request another repaint. Only the bounding
rectangle of changed cells is uploaded and invalidated, without background
erasure or a second full-window paint buffer. Exposure events redraw the cache.

Small native-rendered color tiles are reused to preserve wx's LED borders,
corner antialiasing, gaps, and colors. The tile palette is bounded to 4096
entries. Pixel offsets, simulation timers, and animation timing are unchanged
by the cache; Raspberry Pi GPIO rendering does not use it.

The [raster tests](../tests/matrixcache_test.cpp) run without a display:

```sh
make test-matrix-cache TARGET=sim
```

For a pixel-for-pixel comparison of the cached bitmap with the legacy rectangle
renderer, use a session with a working `DISPLAY`:

```sh
make test-matrix-cache-native TARGET=sim
```

VS Code provides **Test simulator bitmap cache** and **Test native simulator
bitmap** tasks. The headless tests include leak detection; the native wx test
uses address/undefined-behavior checks with leak detection disabled. These tests
verify output and dirty-region calculations, not Xorg CPU consumption. Compare
CPU usage under the same animation and timer settings after restarting the
rebuilt simulator.

## Raspberry Pi

Build on the Raspberry Pi with a C++20 compiler and the same common development
libraries listed above. wxWidgets is not required: this target does not invoke
`wx-config`, compile the simulator sources, or link wx libraries.

Use a full upstream `hzeller/rpi-rgb-led-matrix` checkout, including its built
library. By default, SmartGirder looks in `$HOME/rpi-rgb-led-matrix`:

```sh
make -C "$HOME/rpi-rgb-led-matrix/lib"
make build TARGET=rpi
./smartgirder 1
```

Run with the GPIO permissions required by your matrix configuration. The final
argument selects a panel configuration hard-coded in
[`setupPhysicalDisplay`](../src/display.cpp#L56):

- `1`: composite 128x64 display made from four 64x32 panels with a U-mapper.
- `2`: single 128x64 panel.
- `3`: the composite display on a Raspberry Pi Zero, with different GPIO slowdown.

Adjust the settings in that function for other hardware. Hardware display
initialization only runs in this target.

To use a different upstream checkout:

```sh
make build TARGET=rpi RGB_MATRIX_DIR=/path/to/rpi-rgb-led-matrix
```

The Pi build uses both headers and library from that checkout, not the bundled
simulator-adapted headers. The library must be built for the target device.
`TARGET` explicitly overrides interface detection; it does not install or select
a cross compiler.
Cross builds must also supply `CXX`, matching target dependencies and library
paths, and target-compatible `OBJDUMP` and `NM` tools.

## Build Workflow

Objects, dependency files, intermediate executables, and symbol/disassembly
output are kept separately under `build/sim` and `build/rpi`. Switching interfaces
does not require cleaning. Every build publishes the selected executable to
`smartgirder` in the repository root, not under `src`. Run `./smartgirder` from
the repository root so relative font and icon paths resolve correctly.

`make build TARGET=...` builds and publishes the selected executable without
stopping running processes. The VS Code tasks **Build simulator** and
**Build Raspberry Pi** use this workflow. The default task, **Build (auto-detect
target)**, runs bare `make`.

For compatibility with the existing launch scripts, bare `make`, `make sim`,
`make rpi`, and `make TARGET=...` stop a running `smartgirder` process when
publishing a changed executable, as in the original build workflow.
`make nokill TARGET=...` is an alias for `make build TARGET=...`.

To compile-check the hardware code path on a PC without linking or accessing
GPIO, use **Check Raspberry Pi sources** in VS Code, or:

```sh
make check TARGET=rpi RGB_MATRIX_DIR=../rpi-rgb-led-matrix
```

This syntax check uses the bundled headers and is not a substitute for building
against the upstream library and testing on a Raspberry Pi. `make check
TARGET=sim` similarly checks simulator sources. `make clean` removes both
targets' build directories and legacy source-directory objects/executable.