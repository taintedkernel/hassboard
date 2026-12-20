# hassboard

A Raspberry Pi and Home Assistant-based RGB LED matrix display

![Front image](./images/front-display.jpg)

My old weather station had finally died, and I wanted a replacement that
could bring together the sensors and other information I already had in Home
Assistant. The goal was a display I could read from across the room while being flexible to future needs.

## Hardware

This is my take on a smart display, inspired by and initially based on
[smartbutnot's project](https://github.com/smartbutnot/smartgirder). It uses
a Raspberry Pi Zero 2 and Adafruit's
[RGB Matrix Bonnet](https://www.adafruit.com/product/3211) to drive four 64x32
LED panels as a single 128x64 display. I switched to the Pi after my initial
attempts with the Matrix Portal didn't give me the image quality I wanted.
The panels sit in a custom 3D-printed enclosure, with a diffuser and window
tint film to improve their appearance and contrast.

## Dashboard

Most of the screen is devoted to the current weather, forecast, and indoor
conditions. It also shows rainfall, wind, outdoor air quality, the next
calendar event and any weather alerts. Home Assistant automations publish the
data over MQTT, so the topics and sensors currently reflect my own setup and
would need some adjustment for another installation.

## Software

The software is a C++ Linux application rather than Arduino firmware. It uses
[rpi-rgb-led-matrix](https://github.com/hzeller/rpi-rgb-led-matrix) to drive
the display, with a desktop simulator for development. I also added
variable-width font rendering to make better use of the limited resolution.
Weather icons use simple procedural animations for things like rain, snow and
lightning, rather than a separate image for every frame.

## More

For more on the decisions behind the project, see the [story](docs/STORY.md).
Start with the [getting started guide](docs/GETTING_STARTED.md); further build
and simulator details are in [development](docs/DEVELOPMENT.md).
