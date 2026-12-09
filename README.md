# Waveshare ESP32-P4-WIFI6-7inc-Touch-LCD Voice Assistant.

This is a set of files to set up the [Waveshare ESP32-P4-WIFI6-7inch-Touch-LCD(B)](https://www.waveshare.com/esp32-p4-wifi6-touch-lcd-7b.htm) as a Voice Assistant in [Home Assistant](https://www.home-assistant.io/).  

This is a personal project, set up for the way I work and it may not work for you, but may give you ideas about how to create your own Voice Assistant.  The device is set up with 3 pages: a clock, a weather page and a page that displays and allows you to control an associated Lyrion Music Player (I've used a piCorePlayer).  The Waveshare device has a few limitations, such as sharing the same bus for the mic and speaker, which means it can't play music AND listen for your commands (which is why I used the associated player approach).

## Requirements and setup

- **ESPHome 2026.7.0 or newer** (tested with 2026.10.2). Earlier versions do not support the `image:` platform format used here.
- The UI is built on [esphome-modular-lvgl-buttons](https://github.com/agillis/esphome-modular-lvgl-buttons), included as a git submodule. Clone with submodules:

```
git clone --recurse-submodules https://github.com/ggalt/waveshare-esp32-p4-7b.git
cd waveshare-esp32-p4-7b
./setup.sh          # creates ~/esphome-venv, installs ESPHome, enables the pre-commit check
source ~/esphome-venv/bin/activate
esphome run waveshare-esp32-p4-wifi6-touch-lcd-7b.yaml
```

The few library files that needed device-specific changes (display rotation, touch mirroring, theme handling, boot screen) are kept as copies in `local/` rather than modified inside the submodule, so the submodule stays identical to upstream.

`setup.sh` also turns on a pre-commit check (`scripts/check-secrets.sh`, via `git config core.hooksPath .githooks`) that refuses commits containing API keys, tokens, private IP addresses or `secrets.yaml`. Keep those in `secrets.yaml` and use `!secret`. To check the whole tree: `scripts/check-secrets.sh --all`.

The device also exposes **Day Colors Start / Night Colors Start** (Sunrise, Sunset, or Scheduled Time) and **Day/Night Colors Time** as configuration entities in Home Assistant, to control when the display switches between its day and night color schemes.

WiFi is provided by an ESP32-C6 co-processor running its own firmware. Waveshare ships it with an old version that causes WiFi connection errors, so the device exposes a **WiFi Co-processor Firmware** update entity (in the device's Configuration section in Home Assistant). Install it once, with stable power; afterwards the boot log should show `Coprocessor version: 2.12.13` instead of "unknown".

## Configuration

The player requires a 'secrets.yaml' file in the main directory in the form of:

```
# WiFi info
wifi_ssid: "[wifi_ssid]"
wifi_password: "[wifi_password]"

# Lat and Long for weather and determining sunset and sunrise
latitude: XX.XXXX      
longitude: XX.XXXX

# Clock display size: "small", "medium", or "large"
clock_size: "large"

# LMS Player ID (MAC address)
player_id: "[XX:XX:XX:XX:XX:XX]"        # existing MAC address of associated piCorePlayer
player_entity: "[media_player.picoreplayer]"   # entity name for associated player from Home Assistant

# Lyrion Music Server URL (e.g., http://192.168.XXX.XXX:9000)
lms_server: "[http://192.168.XXX.XXX:9000]"
```

The Home Assistant voice commands I use with this device (music, Pandora, radio, lists, timers) and the helpers they need are in a separate repo: [ggalt/HAConfigs](https://github.com/ggalt/HAConfigs). You may not wish to use them as they are, but they should give you a starting point for similar commands.


The STL files will allow you to print a stand for the screen and place the accompanying speaker somewhere that it can provide feedback.  The faceplace uses two M3 threaded inserts, and the speaker holder uses four M2.5 threaded inserts.  I also used a 90° USB-C adapter to turn the USB-C power outlet of the board so that it is pointing backward.  [This USB-C adapter](https://www.amazon.com/dp/B0BDY2ZBRP) is the one I used, but others might work.

[Here is a link to a video of the device in action.](https://youtu.be/p0bto6TRb30)

## License

MIT; see [LICENSE](LICENSE). That covers this repo's own files. These keep their own terms:

- `esphome-modular-lvgl-buttons/` is a git submodule, [agillis/esphome-modular-lvgl-buttons](https://github.com/agillis/esphome-modular-lvgl-buttons), under its own MIT license.
- The moon phase images are generated (`pages/images/Moon/generate_phases.py`) from NASA's [PIA00405](https://photojournal.jpl.nasa.gov/catalog/PIA00405), which is public domain.
- `sounds/freesound_community-ding-47489.mp3` is from Pixabay (freesound_community), under the [Pixabay Content License](https://pixabay.com/service/license-summary/).
- `sounds/timer_alarm.mp3` is a third-party sound and keeps its original license.
