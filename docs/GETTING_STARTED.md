# Getting Started

The quickest way to try the dashboard is the desktop simulator on a Linux
machine. You'll need an MQTT broker, but not a physical display. The dashboard
is tailored to my Home Assistant setup, so expect to adjust topics and
automations for your own sensors.

## Getting started

### MQTT

If you already use Home Assistant, its
[Mosquitto broker app](https://www.home-assistant.io/integrations/mqtt/#setting-up-a-broker)
is a convenient option:

1. In Home Assistant, go to **Settings > Apps**, install and start **Mosquitto
   broker**. Depending on your Home Assistant version, this may be called an
   add-on.
2. Set up the MQTT integration under **Settings > Devices & services**.
3. Create a dedicated Home Assistant user for the display, or configure a
   separate login in the Mosquitto app. Use that username and password below.

An existing Mosquitto broker works too; Home Assistant is optional for an
initial test. The app connects to port 1883 without TLS, so keep the broker
accessible only on a trusted network.

In [`src/include/mqtt.h`](../src/include/mqtt.h), set `MQTT_HOST` to the
broker's IP address or hostname. Then create `src/secrets.cpp`:

```cpp
char mqtt_username[] = "your-mqtt-username";
char mqtt_password[] = "your-mqtt-password";
```

Replace the placeholders with your broker login. This file is ignored by Git;
don't commit it. The credentials are compiled into the executable, so don't
share the resulting binary. Rebuild after changing either the credentials or
the broker address.

### Build and run the simulator

On Debian or Raspberry Pi OS, install a C++20 compiler and the common
dependencies:

```sh
sudo apt update
sudo apt install build-essential git libmosquitto-dev \
  libgraphicsmagick1-dev libgraphicsmagick++1-dev libpng-dev libpng++-dev
```

For the desktop simulator, also install wxWidgets:

```sh
sudo apt install libwxgtk3.2-dev
```

Package names can vary between Debian releases. I've used libpng 1.6.59 from
Homebrew; I don't recall whether the Debian package (1.6.43 on my system) was
sufficient. Try the distribution package first; a newer version may or may
not be needed.

The BDF fonts aren't included in this repository. From the project root, copy
them from the upstream matrix library checkout:

```sh
git clone https://github.com/hzeller/rpi-rgb-led-matrix.git "$HOME/rpi-rgb-led-matrix"
mkdir -p fonts
cp -n "$HOME/rpi-rgb-led-matrix/fonts/6x12.bdf" \
  "$HOME/rpi-rgb-led-matrix/fonts/6x9.bdf" \
  "$HOME/rpi-rgb-led-matrix/fonts/7x13.bdf" fonts/
```

Skip the clone if you already have that checkout. Then build and run from the
project root in a graphical desktop session:

```sh
make build TARGET=sim
./smartgirder
```

To check the connection, use Home Assistant's MQTT integration to publish
`rainy` to `weather/current/state`; the weather icon should update. You can
also publish to the other topics listed in
[`src/include/mqtt.h`](../src/include/mqtt.h). Home Assistant automations are
needed to keep those values updated automatically.

## Hardware

For a physical display you'll need:

- A Raspberry Pi; the Pi 4B and Zero 2 W have been tested.
- An Adafruit [RGB Matrix Bonnet](https://www.adafruit.com/product/3211).
- At least one compatible [HUB75 RGB LED panel](https://www.adafruit.com/category/327), with suitable power and data
  wiring and a power supply sized for the panel(s).

My display uses four 64x32 panels as a 128x64 display. The built-in panel
settings are specific to my hardware; a different panel or layout will require
changes in [`setupPhysicalDisplay`](../src/display.cpp#L56). Follow the
Bonnet and panel documentation for power and wiring.

On the Pi, use the common packages above, build the upstream matrix library,
and then build the hardware target. This example runs configuration `1`,
which is for my four-panel display:

```sh
make -C "$HOME/rpi-rgb-led-matrix/lib"
make build TARGET=rpi
./smartgirder 1
```

The final argument selects a hard-coded panel configuration. See
[development](DEVELOPMENT.md) for the available configurations, GPIO
permissions and further build details.
